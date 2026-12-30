#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pz_canvas.h"
#include "pz_io.h"
#include "pz_ui.h"
#include "sk_gfx.h"
#include "sk_platform.h"
#include "sk_quick.h"

#ifndef APP_VERSION
#define APP_VERSION "1.1.0"
#endif

extern const unsigned char sk_embedded_font[];
extern const size_t sk_embedded_font_size;

static bool parse_dims(const char *s, int *w, int *h) {
    int pw = 0, ph = 0;
    if (sscanf(s, "%dx%d", &pw, &ph) == 2 && pw >= 320 && ph >= 320) {
        if (pw > ph) { int tmp = pw; pw = ph; ph = tmp; }
        *w = pw;
        *h = ph;
        return true;
    }
    return false;
}

static bool pt_in_rect(int x, int y, SK_Rect r) {
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

static SK_RefreshMode ui_refresh_mode(const PZ_Settings *st) {
    if (st->refresh_mode == 1) return SK_REFRESH_DU;
    if (st->refresh_mode == 2) return SK_REFRESH_GL16;
    return SK_REFRESH_GL16;
}

static SK_RefreshMode drag_refresh_mode(const PZ_Settings *st) {
    if (st->refresh_mode == 2) return SK_REFRESH_GL16;
    return SK_REFRESH_DU;
}

static void sync_canvas_prev_rect(SK_Canvas *c, SK_Rect r) {
    r = pz_rect_clip(r, c->w, c->h);
    if (r.w <= 0 || r.h <= 0) return;
    for (int y = r.y; y < r.y + r.h; y++) {
        memcpy(c->prev + (size_t)y * (size_t)c->w + r.x,
               c->curr + (size_t)y * (size_t)c->w + r.x,
               (size_t)r.w);
    }
}

static void present_pad_dirty(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc,
                              const PZ_ShapePreview *pv, SK_Rect local_dirty,
                              SK_RefreshMode mode) {
    local_dirty = pz_rect_clip(local_dirty, pc->w, pc->h);
    if (local_dirty.w <= 0 || local_dirty.h <= 0) return;

    SK_Rect cr = ui->layout.canvas_rect;
    pz_canvas_composite_rect(pc, pv, c->curr, c->w, c->h, c->w, cr.x, cr.y, local_dirty);

    SK_Rect screen_rect = pz_rect_clip(
        (SK_Rect){ cr.x + local_dirty.x, cr.y + local_dirty.y, local_dirty.w, local_dirty.h },
        c->w, c->h);
    if (screen_rect.w <= 0 || screen_rect.h <= 0) return;

    sync_canvas_prev_rect(c, screen_rect);
    sk_fb_blit_gray(c->curr, c->w, c->h, c->w,
                    screen_rect.x, screen_rect.y, screen_rect.w, screen_rect.h);
    sk_fb_refresh(&screen_rect, 1, mode, false);
}

static void present_full(SK_Canvas *c, const PZ_Settings *st, bool force_clear) {
    if (force_clear) {
        sk_canvas_invalidate(c);
        SK_Rect full[1];
        sk_canvas_diff(c, full, 1);
        sk_fb_full_refresh(c->curr, c->w, c->h, c->w, SK_REFRESH_CLEAR);
        return;
    }
    SK_Rect rects[SK_MAX_DIRTY_RECTS];
    int n = sk_canvas_diff(c, rects, SK_MAX_DIRTY_RECTS);
    if (n <= 0) return;
    for (int i = 0; i < n; i++) {
        sk_fb_blit_gray(c->curr, c->w, c->h, c->w,
                        rects[i].x, rects[i].y, rects[i].w, rects[i].h);
    }
    sk_fb_refresh(rects, n, ui_refresh_mode(st), false);
}

static void refresh_header_with_handle(SK_Canvas *c, const PZ_UI *ui,
                                       const PZ_Canvas *pc, const PZ_Settings *st) {
    pz_ui_render_topbar(c, ui, pc);
    sk_quick_draw_handle(c, c->w, c->h);
    pz_ui_render_status(c, ui, pc, st);
    present_full(c, st, false);
}

static void save_doc_if_needed(const PZ_UI *ui, const PZ_Canvas *pc,
                               PZ_Settings *st, const char *settings_path,
                               bool *doc_dirty, bool *doc_exists_on_disk,
                               bool force_save_doc) {
    bool should_save = force_save_doc ||
                       (*doc_dirty && (!pz_canvas_is_empty(pc) || *doc_exists_on_disk));
    if (should_save && ui->current_doc[0]) {
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", ui->docs_dir, ui->current_doc);
        if (pz_io_save_pzr(pc, path)) {
            *doc_dirty = false;
            *doc_exists_on_disk = true;
            snprintf(st->last_doc, sizeof(st->last_doc), "%s", ui->current_doc);
        }
    }
    if (settings_path && settings_path[0]) {
        pz_settings_save(st, settings_path);
    }
}

static void create_new_doc(PZ_UI *ui, PZ_Canvas *pc, PZ_Settings *st) {
    char candidate[PZ_DOC_NAME_MAX];
    char full[512];
    for (int tries = 0; tries < 999; tries++) {
        pz_io_make_doc_name(st->next_doc_seq++, candidate, sizeof(candidate));
        snprintf(full, sizeof(full), "%s/%s", ui->docs_dir, candidate);
        FILE *probe = fopen(full, "rb");
        if (!probe) break;
        fclose(probe);
    }
    snprintf(ui->current_doc, sizeof(ui->current_doc), "%s", candidate);
    snprintf(st->last_doc, sizeof(st->last_doc), "%s", candidate);
    pz_canvas_reset_blank(pc);
    pc->bg = (PZ_BgTemplate)st->default_bg;
    pz_ui_set_status(ui, "Nuevo lienzo listo");
}

static void draw_demo_sketch(PZ_Canvas *pc) {
    int w = pc->w;
    int h = pc->h;
    int r = pz_brush_radius(pc, 2);

    /* Thought cloud with diagonal hatch fill */
    pz_canvas_begin_op(pc);
    pz_canvas_draw_shape(pc, PZ_SHAPE_CLOUD, PZ_LINE_SOLID, PZ_FILL_HATCH,
                         (w * 10) / 100, (h * 8) / 100,
                         (w * 52) / 100, (h * 30) / 100, r, pz_tone_value(1));
    pz_canvas_commit_op(pc, NULL);

    /* Dashed arrow pointing to a solid-filled diamond decision node */
    pz_canvas_begin_op(pc);
    pz_canvas_draw_shape(pc, PZ_SHAPE_ARROW, PZ_LINE_DASHED, PZ_FILL_NONE,
                         (w * 50) / 100, (h * 21) / 100,
                         (w * 64) / 100, (h * 21) / 100, r, pz_tone_value(0));
    pz_canvas_draw_shape(pc, PZ_SHAPE_DIAMOND, PZ_LINE_SOLID, PZ_FILL_SOLID,
                         (w * 64) / 100, (h * 11) / 100,
                         (w * 92) / 100, (h * 31) / 100, r, pz_tone_value(3));
    pz_canvas_commit_op(pc, NULL);

    /* Triangle + Star + Airbrush shading cloud */
    pz_canvas_begin_op(pc);
    pz_canvas_draw_shape(pc, PZ_SHAPE_TRIANGLE, PZ_LINE_DOTTED, PZ_FILL_NONE,
                         (w * 14) / 100, (h * 40) / 100,
                         (w * 46) / 100, (h * 64) / 100, r, pz_tone_value(0));
    pz_canvas_draw_shape(pc, PZ_SHAPE_STAR, PZ_LINE_SOLID, PZ_FILL_HATCH,
                         (w * 56) / 100, (h * 38) / 100,
                         (w * 86) / 100, (h * 64) / 100, r, pz_tone_value(0));
    pz_canvas_commit_op(pc, NULL);

    /* Airbrush shading swoosh across lower band */
    pz_canvas_begin_op(pc);
    pc->spray_rng = 0xC0FFEE42u;
    int sr = pz_spray_radius(pc, 2);
    pz_canvas_spray_at(pc, (w * 20) / 100, (h * 78) / 100, sr, pz_tone_value(0));
    pz_canvas_spray_to(pc, (w * 20) / 100, (h * 78) / 100,
                       (w * 82) / 100, (h * 74) / 100, sr, pz_tone_value(0));
    pz_canvas_spray_to(pc, (w * 22) / 100, (h * 84) / 100,
                       (w * 72) / 100, (h * 84) / 100, sr, pz_tone_value(1));
    pz_canvas_commit_op(pc, NULL);
}

static void run_headless_scene(SK_Canvas *c, PZ_UI *ui, PZ_Canvas *pc,
                               PZ_Settings *st, const char *scene) {
    if (!scene || !*scene) scene = "sketch";

    PZ_ShapePreview pv;
    memset(&pv, 0, sizeof(pv));

    if (strcmp(scene, "blank_dots") == 0) {
        pc->bg = PZ_BG_DOTS;
        pz_ui_set_status(ui, "Listo · traza con el dedo");
    } else if (strcmp(scene, "modal_shapes") == 0) {
        pc->bg = PZ_BG_DOTS;
        pc->tool = PZ_TOOL_SHAPE;
        pc->shape_kind = PZ_SHAPE_CLOUD;
        pc->line_style = PZ_LINE_DASHED;
        pc->fill_style = PZ_FILL_HATCH;
        draw_demo_sketch(pc);
        ui->modal = PZ_MODAL_SHAPES;
    } else if (strcmp(scene, "modal_brush") == 0) {
        pc->bg = PZ_BG_DOTS;
        pc->tool = PZ_TOOL_SPRAY;
        pc->brush_idx = 2;
        pc->tone_idx = 1;
        draw_demo_sketch(pc);
        ui->modal = PZ_MODAL_BRUSH;
    } else if (strcmp(scene, "modal_options") == 0) {
        pc->bg = PZ_BG_GRID;
        draw_demo_sketch(pc);
        ui->modal = PZ_MODAL_OPTIONS;
    } else if (strcmp(scene, "sketch_grid") == 0) {
        pc->bg = PZ_BG_GRID;
        pc->tool = PZ_TOOL_SHAPE;
        pc->shape_kind = PZ_SHAPE_ARROW;
        draw_demo_sketch(pc);
    } else if (strcmp(scene, "confirm_clear") == 0) {
        draw_demo_sketch(pc);
        ui->modal = PZ_MODAL_CLEAR;
    } else if (strcmp(scene, "dark_mode") == 0) {
        sk_fb_set_contrast(1);
        st->contrast_mode = 1;
        draw_demo_sketch(pc);
        pz_ui_set_status(ui, "Modo oscuro (pizarra)");
    } else if (strcmp(scene, "gallery") == 0) {
        snprintf(ui->docs_dir, sizeof(ui->docs_dir), "build/headless_gal");
#ifdef _WIN32
        system("if not exist build\\headless_gal mkdir build\\headless_gal");
#else
        system("mkdir -p build/headless_gal");
#endif
        const PZ_BgTemplate bgs[4] = { PZ_BG_DOTS, PZ_BG_GRID, PZ_BG_LINES, PZ_BG_BLANK };
        for (int i = 0; i < 4; i++) {
            pz_canvas_reset_blank(pc);
            pc->bg = bgs[i];
            draw_demo_sketch(pc);
            char nm[PZ_DOC_NAME_MAX], full[512];
            pz_io_make_doc_name((uint32_t)(i + 1), nm, sizeof(nm));
            snprintf(full, sizeof(full), "%s/%s", ui->docs_dir, nm);
            pz_io_save_pzr(pc, full);
        }
        snprintf(ui->current_doc, sizeof(ui->current_doc), "boceto_004.pzr");
        ui->screen = PZ_SCREEN_GALLERY;
        pz_ui_refresh_gallery(ui);
    } else if (strcmp(scene, "quick_settings") == 0) {
        SK_QuickUI q;
        sk_quick_init(&q, 1);
        sk_quick_open(&q);
        draw_demo_sketch(pc);
        pz_ui_render(c, ui, pc, st, &pv);
        sk_quick_draw_handle(c, c->w, c->h);
        sk_quick_render(c, &q, c->w, c->h);
        sk_platform_dump_frame("preview", c->curr, c->w, c->h, c->w);
        return;
    } else {
        pc->bg = PZ_BG_DOTS;
        pc->tool = PZ_TOOL_SHAPE;
        pc->shape_kind = PZ_SHAPE_CLOUD;
        draw_demo_sketch(pc);
    }

    pz_ui_render(c, ui, pc, st, &pv);
    sk_quick_draw_handle(c, c->w, c->h);
    sk_platform_dump_frame("preview", c->curr, c->w, c->h, c->w);
}

int main(int argc, char **argv) {
    SK_PlatformConfig pcfg;
    memset(&pcfg, 0, sizeof(pcfg));
    pcfg.headless_w = 1072;
    pcfg.headless_h = 1448;
    bool headless_mode = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--headless") == 0 && i + 1 < argc) {
            headless_mode = true;
            parse_dims(argv[++i], &pcfg.headless_w, &pcfg.headless_h);
        } else if (strcmp(argv[i], "--script") == 0 && i + 1 < argc) {
            pcfg.script_name = argv[++i];
        } else if (strcmp(argv[i], "--dump-dir") == 0 && i + 1 < argc) {
            pcfg.dump_dir = argv[++i];
        } else if (strcmp(argv[i], "--rotate") == 0) {
            pcfg.flip_180 = true;
        } else if (strcmp(argv[i], "--no-grab") == 0) {
            pcfg.no_grab = true;
        } else if (strcmp(argv[i], "--probe") == 0) {
            pcfg.probe_only = true;
        }
    }

    SK_DisplayInfo dinfo;
    if (!sk_platform_init(&pcfg, &dinfo)) {
        fprintf(stderr, "[PZ] Platform init failed\n");
        return 1;
    }
    if (pcfg.probe_only) {
        sk_platform_shutdown();
        return 0;
    }

    if (!sk_font_init(sk_embedded_font, (int)sk_embedded_font_size)) {
        fprintf(stderr, "[PZ] Embedded font init failed\n");
        sk_platform_shutdown();
        return 1;
    }

    SK_Canvas canvas;
    if (!sk_canvas_init(&canvas, dinfo.screen_w, dinfo.screen_h)) {
        fprintf(stderr, "[PZ] Canvas init failed\n");
        sk_font_shutdown();
        sk_platform_shutdown();
        return 1;
    }

    char docs_dir[256];
    pz_io_get_dir(docs_dir, (int)sizeof(docs_dir));

    PZ_UI ui;
    if (!pz_ui_init(&ui, dinfo.screen_w, dinfo.screen_h, docs_dir)) {
        fprintf(stderr, "[PZ] UI init failed\n");
        sk_canvas_free(&canvas);
        sk_font_shutdown();
        sk_platform_shutdown();
        return 1;
    }

    PZ_Canvas pad;
    if (!pz_canvas_init(&pad, ui.layout.canvas_rect.w, ui.layout.canvas_rect.h)) {
        fprintf(stderr, "[PZ] Pad init failed\n");
        pz_ui_free(&ui);
        sk_canvas_free(&canvas);
        sk_font_shutdown();
        sk_platform_shutdown();
        return 1;
    }

    PZ_Settings st;
    pz_settings_defaults(&st);
    char settings_path[512];
    settings_path[0] = '\0';
    bool doc_exists_on_disk = false;

    if (!headless_mode) {
        sk_storage_file(".kindle_pizarra_save", settings_path, (int)sizeof(settings_path));
        pz_settings_load(&st, settings_path);
        if (st.flip_180 && !dinfo.flip_180) {
            sk_platform_toggle_flip_180(&dinfo);
        }
        pad.bg = (PZ_BgTemplate)st.default_bg;
        pad.brush_idx = st.brush_idx;
        pad.tone_idx = st.tone_idx;
        pad.shape_kind = (PZ_ShapeKind)st.shape_kind;
        pad.line_style = (PZ_LineStyle)st.line_style;
        pad.fill_style = (PZ_FillStyle)st.fill_style;
        snprintf(ui.current_doc, sizeof(ui.current_doc), "%s", st.last_doc);

        char last_full[512];
        snprintf(last_full, sizeof(last_full), "%s/%s", ui.docs_dir, ui.current_doc);
        if (pz_io_load_pzr(&pad, last_full)) {
            doc_exists_on_disk = true;
            pz_ui_set_status(&ui, "Boceto restaurado");
        } else {
            pz_ui_set_status(&ui, "Listo · desliza para dibujar");
        }
    }
    sk_fb_set_contrast(st.contrast_mode);

    if (headless_mode) {
        run_headless_scene(&canvas, &ui, &pad, &st, pcfg.script_name);
        pz_canvas_free(&pad);
        pz_ui_free(&ui);
        sk_canvas_free(&canvas);
        sk_font_shutdown();
        sk_platform_shutdown();
        return 0;
    }

    SK_QuickUI quick;
    sk_quick_init(&quick, st.contrast_mode);

    PZ_ShapePreview preview;
    memset(&preview, 0, sizeof(preview));

    pz_ui_render(&canvas, &ui, &pad, &st, &preview);
    sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
    present_full(&canvas, &st, true);

    bool running = true;
    bool doc_dirty = false;
    int strokes_since_autosave = 0;

    bool drawing = false;
    int  draw_slot = -1;
    int  last_px = 0, last_py = 0;
    SK_Rect drag_dirty = { 0, 0, 0, 0 };

    while (running) {
        sk_input_wait(-1);

        SK_InputState in;
        memset(&in, 0, sizeof(in));
        sk_input_poll(&in);

        if (in.quit_requested || (in.keys_pressed & SK_KEY_QUIT)) {
            break;
        }

        if (quick.open) {
            SK_QuickAction qa = sk_quick_handle_input(&quick, &in, canvas.w, canvas.h);
            bool need_redraw = false;
            bool force_clear = false;
            if (qa == SK_QA_CLOSE || qa == SK_QA_HW_CHANGED) {
                need_redraw = true;
            } else if (qa == SK_QA_CONTRAST) {
                st.contrast_mode = quick.contrast_mode;
                sk_fb_set_contrast(st.contrast_mode);
                pz_settings_save(&st, settings_path);
                need_redraw = true;
                force_clear = true;
            } else if (qa == SK_QA_FORCE_CLEAR) {
                sk_quick_close(&quick);
                need_redraw = true;
                force_clear = true;
            }
            if (need_redraw) {
                pz_ui_render(&canvas, &ui, &pad, &st, &preview);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                if (quick.open) sk_quick_render(&canvas, &quick, canvas.w, canvas.h);
                present_full(&canvas, &st, force_clear);
            }
            continue;
        }

        if (!drawing) {
            SK_InputState top_in = in;
            for (int i = 0; i < SK_MAX_TOUCHES; i++) {
                if (top_in.touches[i].down_y >= ui.layout.hdr_h) {
                    top_in.touches[i].just_released = false;
                }
            }
            if (sk_quick_detect_swipe(&top_in, canvas.w, canvas.h)) {
                save_doc_if_needed(&ui, &pad, &st, settings_path, &doc_dirty, &doc_exists_on_disk, false);
                sk_quick_open(&quick);
                pz_ui_render(&canvas, &ui, &pad, &st, &preview);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                sk_quick_render(&canvas, &quick, canvas.w, canvas.h);
                present_full(&canvas, &st, false);
                continue;
            }
        }

        /* Real-time canvas drawing path (draw screen without any modal open) */
        if (ui.screen == PZ_SCREEN_DRAW && ui.modal == PZ_MODAL_NONE) {
            SK_Rect cr = ui.layout.canvas_rect;

            int active_fingers = 0;
            for (int i = 0; i < SK_MAX_TOUCHES; i++) {
                if (in.touches[i].active) active_fingers++;
            }
            if (drawing && active_fingers >= 2) {
                SK_RefreshMode cancel_mode = (st.refresh_mode == 1) ? SK_REFRESH_DU : SK_REFRESH_GL16;
                if (preview.active) {
                    SK_Rect pvb = pz_rect_union(drag_dirty, pz_shape_preview_bounds(&pad, &preview));
                    preview.active = false;
                    present_pad_dirty(&canvas, &ui, &pad, &preview, pvb, cancel_mode);
                } else if (pad.op_active) {
                    pz_canvas_cancel_op(&pad);
                    present_pad_dirty(&canvas, &ui, &pad, &preview, drag_dirty, cancel_mode);
                }
                drag_dirty = (SK_Rect){ 0, 0, 0, 0 };
                drawing = false;
                draw_slot = -1;
                continue;
            }

            bool handled_canvas = false;

            if (!drawing) {
                for (int i = 0; i < SK_MAX_TOUCHES; i++) {
                    const SK_TouchPoint *t = &in.touches[i];
                    if (pad.tool == PZ_TOOL_FILL) {
                        if (t->just_released && pt_in_rect(t->x, t->y, cr) &&
                            pt_in_rect(t->down_x, t->down_y, cr)) {
                            int lx = t->x - cr.x;
                            int ly = t->y - cr.y;
                            pz_canvas_begin_op(&pad);
                            SK_Rect fr = { 0, 0, 0, 0 };
                            if (pz_canvas_fill(&pad, lx, ly, pz_tone_value(pad.tone_idx), &fr)) {
                                SK_Rect dr;
                                pz_canvas_commit_op(&pad, &dr);
                                doc_dirty = true;
                                strokes_since_autosave++;
                                present_pad_dirty(&canvas, &ui, &pad, &preview, dr,
                                                  (st.refresh_mode == 1) ? SK_REFRESH_DU : SK_REFRESH_GL16);
                                refresh_header_with_handle(&canvas, &ui, &pad, &st);
                            } else {
                                pz_canvas_cancel_op(&pad);
                            }
                            handled_canvas = true;
                            break;
                        }
                        continue;
                    }

                    if (t->just_pressed && active_fingers == 1 && pt_in_rect(t->x, t->y, cr)) {
                        drawing = true;
                        draw_slot = i;
                        int lx = t->x - cr.x;
                        int ly = t->y - cr.y;
                        last_px = lx;
                        last_py = ly;
                        drag_dirty = (SK_Rect){ 0, 0, 0, 0 };

                        if (pad.tool == PZ_TOOL_PEN || pad.tool == PZ_TOOL_ERASER) {
                            pz_canvas_begin_op(&pad);
                            uint8_t col = (pad.tool == PZ_TOOL_ERASER)
                                          ? PZ_INK_EMPTY : pz_tone_value(pad.tone_idx);
                            int r = (pad.tool == PZ_TOOL_ERASER)
                                    ? pz_eraser_radius(&pad, pad.brush_idx)
                                    : pz_brush_radius(&pad, pad.brush_idx);
                            SK_Rect dr = pz_canvas_stamp_disk(&pad, lx, ly, r, col);
                            drag_dirty = pz_rect_union(drag_dirty, dr);
                            present_pad_dirty(&canvas, &ui, &pad, &preview, dr, drag_refresh_mode(&st));
                        } else if (pad.tool == PZ_TOOL_SPRAY) {
                            pz_canvas_begin_op(&pad);
                            int sr = pz_spray_radius(&pad, pad.brush_idx);
                            SK_Rect dr = pz_canvas_spray_at(&pad, lx, ly, sr, pz_tone_value(pad.tone_idx));
                            drag_dirty = pz_rect_union(drag_dirty, dr);
                            present_pad_dirty(&canvas, &ui, &pad, &preview, dr, drag_refresh_mode(&st));
                        } else {
                            preview.active = true;
                            preview.shape = pad.shape_kind;
                            preview.line_style = pad.line_style;
                            preview.fill_style = pad.fill_style;
                            preview.x0 = lx;
                            preview.y0 = ly;
                            preview.x1 = lx;
                            preview.y1 = ly;
                            preview.radius = pz_brush_radius(&pad, pad.brush_idx);
                            preview.tone = pz_tone_value(pad.tone_idx);
                            SK_Rect pvb = pz_shape_preview_bounds(&pad, &preview);
                            drag_dirty = pz_rect_union(drag_dirty, pvb);
                            present_pad_dirty(&canvas, &ui, &pad, &preview, pvb, drag_refresh_mode(&st));
                        }
                        handled_canvas = true;
                        break;
                    }
                }
            } else if (draw_slot >= 0 && draw_slot < SK_MAX_TOUCHES) {
                const SK_TouchPoint *t = &in.touches[draw_slot];
                int lx = t->x - cr.x;
                int ly = t->y - cr.y;
                if (lx < 0) lx = 0; else if (lx >= pad.w) lx = pad.w - 1;
                if (ly < 0) ly = 0; else if (ly >= pad.h) ly = pad.h - 1;

                if (t->active) {
                    if (lx != last_px || ly != last_py) {
                        if (pad.tool == PZ_TOOL_PEN || pad.tool == PZ_TOOL_ERASER) {
                            uint8_t col = (pad.tool == PZ_TOOL_ERASER)
                                          ? PZ_INK_EMPTY : pz_tone_value(pad.tone_idx);
                            int r = (pad.tool == PZ_TOOL_ERASER)
                                    ? pz_eraser_radius(&pad, pad.brush_idx)
                                    : pz_brush_radius(&pad, pad.brush_idx);
                            SK_Rect dr = pz_canvas_stroke_to(&pad, last_px, last_py, lx, ly, r, col);
                            drag_dirty = pz_rect_union(drag_dirty, dr);
                            present_pad_dirty(&canvas, &ui, &pad, &preview, dr, drag_refresh_mode(&st));
                        } else if (pad.tool == PZ_TOOL_SPRAY) {
                            int sr = pz_spray_radius(&pad, pad.brush_idx);
                            SK_Rect dr = pz_canvas_spray_to(&pad, last_px, last_py, lx, ly, sr,
                                                            pz_tone_value(pad.tone_idx));
                            drag_dirty = pz_rect_union(drag_dirty, dr);
                            present_pad_dirty(&canvas, &ui, &pad, &preview, dr, drag_refresh_mode(&st));
                        } else if (preview.active) {
                            SK_Rect old_b = pz_shape_preview_bounds(&pad, &preview);
                            preview.x1 = lx;
                            preview.y1 = ly;
                            SK_Rect new_b = pz_shape_preview_bounds(&pad, &preview);
                            SK_Rect comb = pz_rect_union(old_b, new_b);
                            drag_dirty = pz_rect_union(drag_dirty, comb);
                            present_pad_dirty(&canvas, &ui, &pad, &preview, comb, drag_refresh_mode(&st));
                        }
                        last_px = lx;
                        last_py = ly;
                    }
                    handled_canvas = true;
                } else if (t->just_released) {
                    SK_Rect refresh_rect = { 0, 0, 0, 0 };
                    bool changed = false;

                    if (pad.tool == PZ_TOOL_PEN || pad.tool == PZ_TOOL_ERASER) {
                        if (lx != last_px || ly != last_py) {
                            uint8_t col = (pad.tool == PZ_TOOL_ERASER)
                                          ? PZ_INK_EMPTY : pz_tone_value(pad.tone_idx);
                            int r = (pad.tool == PZ_TOOL_ERASER)
                                    ? pz_eraser_radius(&pad, pad.brush_idx)
                                    : pz_brush_radius(&pad, pad.brush_idx);
                            SK_Rect dr = pz_canvas_stroke_to(&pad, last_px, last_py, lx, ly, r, col);
                            drag_dirty = pz_rect_union(drag_dirty, dr);
                        }
                        changed = pz_canvas_commit_op(&pad, &refresh_rect);
                        SK_Rect polish = pz_rect_union(drag_dirty, refresh_rect);
                        if (st.refresh_mode == 0 &&
                            (pad.bg != PZ_BG_BLANK || pad.tone_idx > 0 || pad.tool == PZ_TOOL_ERASER)) {
                            present_pad_dirty(&canvas, &ui, &pad, &preview, polish, SK_REFRESH_GL16);
                        }
                    } else if (pad.tool == PZ_TOOL_SPRAY) {
                        if (lx != last_px || ly != last_py) {
                            int sr = pz_spray_radius(&pad, pad.brush_idx);
                            SK_Rect dr = pz_canvas_spray_to(&pad, last_px, last_py, lx, ly, sr,
                                                            pz_tone_value(pad.tone_idx));
                            drag_dirty = pz_rect_union(drag_dirty, dr);
                        }
                        changed = pz_canvas_commit_op(&pad, &refresh_rect);
                        if (st.refresh_mode == 0) {
                            present_pad_dirty(&canvas, &ui, &pad, &preview,
                                              pz_rect_union(drag_dirty, refresh_rect), SK_REFRESH_GL16);
                        }
                    } else if (preview.active) {
                        SK_Rect old_b = pz_rect_union(drag_dirty, pz_shape_preview_bounds(&pad, &preview));
                        preview.active = false;
                        pz_canvas_begin_op(&pad);
                        int r = pz_brush_radius(&pad, pad.brush_idx);
                        pz_canvas_draw_shape(&pad, preview.shape, preview.line_style, preview.fill_style,
                                             preview.x0, preview.y0, lx, ly, r, pz_tone_value(pad.tone_idx));
                        changed = pz_canvas_commit_op(&pad, &refresh_rect);
                        SK_Rect comb = pz_rect_union(old_b, refresh_rect);
                        present_pad_dirty(&canvas, &ui, &pad, &preview, comb,
                                          (st.refresh_mode == 1) ? SK_REFRESH_DU : SK_REFRESH_GL16);
                    }

                    drag_dirty = (SK_Rect){ 0, 0, 0, 0 };
                    drawing = false;
                    draw_slot = -1;
                    if (changed) {
                        doc_dirty = true;
                        strokes_since_autosave++;
                        if (strokes_since_autosave >= 12) {
                            save_doc_if_needed(&ui, &pad, &st, settings_path,
                                               &doc_dirty, &doc_exists_on_disk, false);
                            strokes_since_autosave = 0;
                        }
                        refresh_header_with_handle(&canvas, &ui, &pad, &st);
                    }
                    handled_canvas = true;
                } else {
                    SK_RefreshMode mode = (st.refresh_mode == 1) ? SK_REFRESH_DU : SK_REFRESH_GL16;
                    if (preview.active) {
                        SK_Rect pvb = pz_rect_union(drag_dirty, pz_shape_preview_bounds(&pad, &preview));
                        preview.active = false;
                        present_pad_dirty(&canvas, &ui, &pad, &preview, pvb, mode);
                    } else if (pad.op_active) {
                        SK_Rect rr = { 0, 0, 0, 0 };
                        if (pz_canvas_commit_op(&pad, &rr)) {
                            doc_dirty = true;
                            present_pad_dirty(&canvas, &ui, &pad, &preview,
                                              pz_rect_union(drag_dirty, rr), mode);
                            refresh_header_with_handle(&canvas, &ui, &pad, &st);
                        }
                    }
                    drag_dirty = (SK_Rect){ 0, 0, 0, 0 };
                    drawing = false;
                    draw_slot = -1;
                }
            }

            if (handled_canvas) continue;
        }

        int doc_idx = -1;
        PZ_Action act = pz_ui_handle_chrome_input(&ui, &pad, &st, &in, &doc_idx);
        switch (act) {
            case PZ_ACT_QUIT:
                save_doc_if_needed(&ui, &pad, &st, settings_path, &doc_dirty, &doc_exists_on_disk, false);
                running = false;
                break;
            case PZ_ACT_OPEN_QUICK:
                save_doc_if_needed(&ui, &pad, &st, settings_path, &doc_dirty, &doc_exists_on_disk, false);
                sk_quick_open(&quick);
                pz_ui_render(&canvas, &ui, &pad, &st, &preview);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                sk_quick_render(&canvas, &quick, canvas.w, canvas.h);
                present_full(&canvas, &st, false);
                break;
            case PZ_ACT_FORCE_GC16:
                pz_ui_render(&canvas, &ui, &pad, &st, &preview);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                present_full(&canvas, &st, true);
                break;
            case PZ_ACT_OPEN_GALLERY:
                save_doc_if_needed(&ui, &pad, &st, settings_path, &doc_dirty, &doc_exists_on_disk, false);
                ui.screen = PZ_SCREEN_GALLERY;
                pz_ui_refresh_gallery(&ui);
                pz_ui_render(&canvas, &ui, &pad, &st, &preview);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                present_full(&canvas, &st, false);
                break;
            case PZ_ACT_CLOSE_GALLERY:
                pz_ui_render(&canvas, &ui, &pad, &st, &preview);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                present_full(&canvas, &st, false);
                break;
            case PZ_ACT_NEW_DOC:
                save_doc_if_needed(&ui, &pad, &st, settings_path, &doc_dirty, &doc_exists_on_disk, false);
                preview.active = false;
                create_new_doc(&ui, &pad, &st);
                doc_dirty = false;
                doc_exists_on_disk = false;
                strokes_since_autosave = 0;
                pz_settings_save(&st, settings_path);
                pz_ui_render(&canvas, &ui, &pad, &st, &preview);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                present_full(&canvas, &st, false);
                break;
            case PZ_ACT_OPEN_DOC:
                preview.active = false;
                if (doc_idx >= 0 && doc_idx < ui.doc_count) {
                    char full[512];
                    snprintf(full, sizeof(full), "%s/%s", ui.docs_dir, ui.docs[doc_idx].name);
                    if (pz_io_load_pzr(&pad, full)) {
                        snprintf(ui.current_doc, sizeof(ui.current_doc), "%s", ui.docs[doc_idx].name);
                        snprintf(st.last_doc, sizeof(st.last_doc), "%s", ui.current_doc);
                        doc_dirty = false;
                        doc_exists_on_disk = true;
                        strokes_since_autosave = 0;
                        pz_settings_save(&st, settings_path);
                        pz_ui_set_status(&ui, "Boceto abierto");
                    } else {
                        pz_ui_set_status(&ui, "No se pudo abrir");
                    }
                }
                pz_ui_render(&canvas, &ui, &pad, &st, &preview);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                present_full(&canvas, &st, false);
                break;
            case PZ_ACT_DELETE_DOC:
                if (doc_idx >= 0 && doc_idx < ui.doc_count) {
                    char del_name[PZ_DOC_NAME_MAX];
                    snprintf(del_name, sizeof(del_name), "%s", ui.docs[doc_idx].name);
                    pz_io_delete_doc(ui.docs_dir, del_name);
                    if (strcmp(del_name, ui.current_doc) == 0) {
                        preview.active = false;
                        create_new_doc(&ui, &pad, &st);
                        doc_dirty = false;
                        doc_exists_on_disk = false;
                        pz_settings_save(&st, settings_path);
                    }
                    pz_ui_refresh_gallery(&ui);
                }
                pz_ui_render(&canvas, &ui, &pad, &st, &preview);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                present_full(&canvas, &st, false);
                break;
            case PZ_ACT_EXPORT_PNG: {
                save_doc_if_needed(&ui, &pad, &st, settings_path, &doc_dirty, &doc_exists_on_disk, true);
                char png_name[PZ_DOC_NAME_MAX];
                char full[512];
                pz_io_doc_to_png_name(ui.current_doc, png_name, sizeof(png_name));
                snprintf(full, sizeof(full), "%s/%s", ui.docs_dir, png_name);
                if (pz_io_export_png(&pad, full)) {
                    char msg[96];
                    snprintf(msg, sizeof(msg), "Exportado %s", png_name);
                    pz_ui_set_status(&ui, msg);
                } else {
                    pz_ui_set_status(&ui, "Error al exportar PNG");
                }
                pz_ui_render(&canvas, &ui, &pad, &st, &preview);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                present_full(&canvas, &st, false);
                break;
            }
            case PZ_ACT_UNDO: {
                SK_Rect dr;
                if (pz_canvas_undo(&pad, &dr)) {
                    doc_dirty = true;
                    present_pad_dirty(&canvas, &ui, &pad, &preview, dr,
                                      (st.refresh_mode == 1) ? SK_REFRESH_DU : SK_REFRESH_GL16);
                    refresh_header_with_handle(&canvas, &ui, &pad, &st);
                }
                break;
            }
            case PZ_ACT_REDO: {
                SK_Rect dr;
                if (pz_canvas_redo(&pad, &dr)) {
                    doc_dirty = true;
                    present_pad_dirty(&canvas, &ui, &pad, &preview, dr,
                                      (st.refresh_mode == 1) ? SK_REFRESH_DU : SK_REFRESH_GL16);
                    refresh_header_with_handle(&canvas, &ui, &pad, &st);
                }
                break;
            }
            case PZ_ACT_CLEAR_CONFIRMED:
                preview.active = false;
                pz_canvas_begin_op(&pad);
                pz_canvas_clear_ink(&pad);
                pz_canvas_commit_op(&pad, NULL);
                doc_dirty = true;
                pz_ui_set_status(&ui, "Lienzo limpio · puedes Deshacer");
                pz_ui_render(&canvas, &ui, &pad, &st, &preview);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                present_full(&canvas, &st, true);
                break;
            case PZ_ACT_BG_CHANGED:
                if (doc_exists_on_disk || !pz_canvas_is_empty(&pad)) {
                    doc_dirty = true;
                }
                pz_settings_save(&st, settings_path);
                pz_ui_render(&canvas, &ui, &pad, &st, &preview);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                present_full(&canvas, &st, false);
                break;
            case PZ_ACT_STYLE_CHANGED:
                pz_settings_save(&st, settings_path);
                pz_ui_render(&canvas, &ui, &pad, &st, &preview);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                present_full(&canvas, &st, false);
                break;
            case PZ_ACT_REFRESH_CHANGED:
                pz_settings_save(&st, settings_path);
                pz_ui_render(&canvas, &ui, &pad, &st, &preview);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                present_full(&canvas, &st, false);
                break;
            case PZ_ACT_REDRAW_CHROME:
                pz_ui_render_status(&canvas, &ui, &pad, &st);
                pz_ui_render_toolbar(&canvas, &ui, &pad, &st);
                present_full(&canvas, &st, false);
                break;
            case PZ_ACT_REDRAW_FULL:
                pz_ui_render(&canvas, &ui, &pad, &st, &preview);
                sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
                present_full(&canvas, &st, false);
                break;
            default:
                break;
        }
    }

    save_doc_if_needed(&ui, &pad, &st, settings_path, &doc_dirty, &doc_exists_on_disk, false);
    pz_canvas_free(&pad);
    pz_ui_free(&ui);
    sk_canvas_free(&canvas);
    sk_font_shutdown();
    sk_platform_shutdown();
    return 0;
}
