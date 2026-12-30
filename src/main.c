#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sk_gfx.h"
#include "sk_platform.h"
#include "sk_quick.h"

#ifndef APP_VERSION
#define APP_VERSION "0.1.0"
#endif

extern const unsigned char sk_embedded_font[];
extern const size_t sk_embedded_font_size;

typedef struct {
    int w;
    int h;
    int hdr_h;
    SK_Rect gear_btn;
    SK_Rect exit_btn;
    SK_Rect pad_rect;
} PZ_Layout;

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

static void compute_layout(int w, int h, PZ_Layout *ly) {
    int pad = w / 28;
    if (pad < 16) pad = 16;
    int hdr_h = h / 14;
    if (hdr_h < 68) hdr_h = 68;
    if (hdr_h > 140) hdr_h = 140;

    int btn_h = (hdr_h * 64) / 100;
    int btn_y = (hdr_h - btn_h) / 2;
    int exit_w = (w * 17) / 100;
    if (exit_w < 110) exit_w = 110;
    if (exit_w > 280) exit_w = 280;
    int gear_w = btn_h;
    int gap = pad / 2;

    ly->w = w;
    ly->h = h;
    ly->hdr_h = hdr_h;
    ly->exit_btn = (SK_Rect){ w - pad - exit_w, btn_y, exit_w, btn_h };
    ly->gear_btn = (SK_Rect){ ly->exit_btn.x - gap - gear_w, btn_y, gear_w, btn_h };
    ly->pad_rect = (SK_Rect){ pad, hdr_h + pad, w - pad * 2, h - hdr_h - pad * 2 };
}

static void render_home(SK_Canvas *c, const PZ_Layout *ly) {
    int w = ly->w;
    int h = ly->h;
    int pad = w / 28;
    if (pad < 16) pad = 16;

    int title_px = (ly->hdr_h * 40) / 100;
    int btn_px = (ly->exit_btn.h * 34) / 100;
    int big_px = (w * 72) / 1000;
    int body_px = (w * 28) / 1000;
    if (body_px < 18) body_px = 18;
    int small_px = (w * 22) / 1000;
    if (small_px < 15) small_px = 15;

    sk_clear(c, 0xFA);

    /* Header bar */
    sk_fill_rect(c, 0, 0, w, ly->hdr_h, 0xF0);
    sk_fill_rect(c, 0, ly->hdr_h - 2, w, 2, 0x1A);
    sk_text_draw_aligned(c, pad, 0, ly->gear_btn.x - pad * 2, ly->hdr_h,
                         "Pizarra", title_px, true, 0x11, SK_ALIGN_LEFT);

    /* Quick Settings Gear Button */
    sk_fill_round_rect(c, ly->gear_btn.x, ly->gear_btn.y, ly->gear_btn.w, ly->gear_btn.h, 12, 0xFF);
    sk_round_rect_outline(c, ly->gear_btn.x, ly->gear_btn.y, ly->gear_btn.w, ly->gear_btn.h, 12, 2, 0x1A);
    int icon_sz = (ly->gear_btn.h * 56) / 100;
    sk_draw_icon(c, SK_ICON_GEAR,
                 ly->gear_btn.x + (ly->gear_btn.w - icon_sz) / 2,
                 ly->gear_btn.y + (ly->gear_btn.h - icon_sz) / 2,
                 icon_sz, 0x11);

    /* Exit Button */
    sk_fill_round_rect(c, ly->exit_btn.x, ly->exit_btn.y, ly->exit_btn.w, ly->exit_btn.h, 12, 0x1A);
    sk_text_draw_aligned(c, ly->exit_btn.x, ly->exit_btn.y, ly->exit_btn.w, ly->exit_btn.h,
                         "SALIR", btn_px, true, 0xFF, SK_ALIGN_CENTER);

    /* Dot-grid sketchpad preview surface */
    SK_Rect pr = ly->pad_rect;
    int dot_step = w / 24;
    if (dot_step < 24) dot_step = 24;
    sk_fill_round_rect(c, pr.x, pr.y, pr.w, pr.h, 18, 0xFF);
    sk_fill_dots(c, pr.x + dot_step / 2, pr.y + dot_step / 2,
                 pr.w - dot_step, pr.h - dot_step, dot_step, 3, 0xCC);
    sk_round_rect_outline(c, pr.x, pr.y, pr.w, pr.h, 18, 3, 0x1A);

    /* Center status card */
    int card_w = (pr.w * 78) / 100;
    int card_h = (pr.h * 34) / 100;
    if (card_h < 200) card_h = 200;
    int card_x = pr.x + (pr.w - card_w) / 2;
    int card_y = pr.y + (pr.h - card_h) / 2;
    sk_fill_round_rect(c, card_x, card_y, card_w, card_h, 18, 0xF8);
    sk_round_rect_outline(c, card_x, card_y, card_w, card_h, 18, 2, 0x1A);

    char ver_line[64];
    snprintf(ver_line, sizeof(ver_line), "Repositorio inicial · v%s", APP_VERSION);

    sk_text_draw_aligned(c, card_x, card_y + card_h / 6, card_w, big_px + 12,
                         "Kindle Pizarra", big_px, true, 0x11, SK_ALIGN_CENTER);
    sk_text_draw_aligned(c, card_x, card_y + (card_h * 46) / 100, card_w, body_px + 10,
                         ver_line, body_px, true, 0x33, SK_ALIGN_CENTER);
    sk_text_draw_aligned(c, card_x + 16, card_y + (card_h * 64) / 100, card_w - 32, small_px + 10,
                         "Base e-ink lista para el motor de dibujo", small_px, false, 0x55, SK_ALIGN_CENTER);
    sk_text_draw_aligned(c, card_x + 16, card_y + (card_h * 76) / 100, card_w - 32, small_px + 10,
                         "Toca el engranaje o desliza arriba para ajustes", small_px, false, 0x66, SK_ALIGN_CENTER);

    (void)h;
}

static void present_canvas(SK_Canvas *c, bool force_clear) {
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
        sk_fb_blit_gray(c->curr, c->w, c->h, c->w, rects[i].x, rects[i].y, rects[i].w, rects[i].h);
    }
    sk_fb_refresh(rects, n, SK_REFRESH_GL16, false);
}

static void run_headless_scene(SK_Canvas *c, const PZ_Layout *ly, const char *scene) {
    if (!scene || !*scene) scene = "home";

    if (strcmp(scene, "dark_mode") == 0) {
        sk_fb_set_contrast(1);
    }
    render_home(c, ly);
    sk_quick_draw_handle(c, c->w, c->h);
    if (strcmp(scene, "quick_settings") == 0) {
        SK_QuickUI q;
        sk_quick_init(&q, 1);
        sk_quick_open(&q);
        sk_quick_render(c, &q, c->w, c->h);
    }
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

    PZ_Layout layout;
    compute_layout(canvas.w, canvas.h, &layout);

    if (headless_mode) {
        run_headless_scene(&canvas, &layout, pcfg.script_name);
        sk_canvas_free(&canvas);
        sk_font_shutdown();
        sk_platform_shutdown();
        return 0;
    }

    SK_QuickUI quick;
    sk_quick_init(&quick, 0);

    render_home(&canvas, &layout);
    sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
    present_canvas(&canvas, true);

    bool running = true;
    while (running) {
        sk_input_wait(-1);

        SK_InputState in;
        memset(&in, 0, sizeof(in));
        sk_input_poll(&in);

        if (in.quit_requested || (in.keys_pressed & SK_KEY_QUIT)) {
            break;
        }

        bool need_redraw = false;
        bool force_clear = false;

        if (quick.open) {
            SK_QuickAction qa = sk_quick_handle_input(&quick, &in, canvas.w, canvas.h);
            if (qa == SK_QA_CLOSE || qa == SK_QA_HW_CHANGED) {
                need_redraw = true;
            } else if (qa == SK_QA_CONTRAST) {
                sk_fb_set_contrast(quick.contrast_mode);
                need_redraw = true;
                force_clear = true;
            } else if (qa == SK_QA_FORCE_CLEAR) {
                sk_quick_close(&quick);
                need_redraw = true;
                force_clear = true;
            }
        } else if (sk_quick_detect_swipe(&in, canvas.w, canvas.h)) {
            sk_quick_open(&quick);
            need_redraw = true;
        } else {
            for (int i = 0; i < SK_MAX_TOUCHES; i++) {
                if (!in.touches[i].just_released) continue;
                int x = in.touches[i].x;
                int y = in.touches[i].y;
                int dx = in.touches[i].down_x;
                int dy = in.touches[i].down_y;
                if (pt_in_rect(x, y, layout.gear_btn) && pt_in_rect(dx, dy, layout.gear_btn)) {
                    sk_quick_open(&quick);
                    need_redraw = true;
                    break;
                }
                if (pt_in_rect(x, y, layout.exit_btn) && pt_in_rect(dx, dy, layout.exit_btn)) {
                    running = false;
                    break;
                }
            }
        }

        if (!running) break;

        if (need_redraw) {
            render_home(&canvas, &layout);
            sk_quick_draw_handle(&canvas, canvas.w, canvas.h);
            if (quick.open) {
                sk_quick_render(&canvas, &quick, canvas.w, canvas.h);
            }
            present_canvas(&canvas, force_clear);
        }
    }

    sk_canvas_free(&canvas);
    sk_font_shutdown();
    sk_platform_shutdown();
    return 0;
}
