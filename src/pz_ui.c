#include "pz_ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int sc(int val, int base, int cur) {
    return (int)(((long long)val * (long long)cur + base / 2) / base);
}

static int clamp_i(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static bool pt_in(int x, int y, SK_Rect r) {
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

static const char *refresh_short_label(uint8_t mode) {
    if (mode == 1) return "DU";
    if (mode == 2) return "GL16";
    return "Híb.";
}

static void compute_layout(PZ_Layout *l, int w, int h) {
    memset(l, 0, sizeof(*l));
    l->w = w;
    l->h = h;

    int pad = clamp_i(w / 52, 10, 30);
    int hdr_h = clamp_i((h * 64) / 1000, 58, 132);
    int st_h = clamp_i((h * 27) / 1000, 22, 48);
    int tb_h = clamp_i((h * 124) / 1000, 104, 240);
    l->pad = pad;
    l->hdr_h = hdr_h;
    l->st_h = st_h;
    l->tb_h = tb_h;

    /* ---- Top Bar (proportional fractional widths so 600px Basic never clips) ---- */
    int inner = w - pad * 2;
    int btn_h = clamp_i((hdr_h * 70) / 100, 40, 92);
    int by = (hdr_h - btn_h) / 2;
    int gap = clamp_i(w / 105, 5, 16);
    int ggap = clamp_i(gap * 2, 10, 32);

    /* Allocate 8 buttons cleanly: [GAL][+]  [DESH][REH][LIMP][PNG]  [GEAR][SALIR] */
    int avail = inner - gap * 5 - ggap * 2;
    int w_gal   = (avail * 14) / 100;
    int w_new   = (avail * 9) / 100;
    int w_undo  = (avail * 11) / 100;
    int w_redo  = (avail * 11) / 100;
    int w_clear = (avail * 11) / 100;
    int w_png   = (avail * 13) / 100;
    int w_gear  = clamp_i(btn_h, avail * 9 / 100, avail * 13 / 100);
    int w_exit  = avail - (w_gal + w_new + w_undo + w_redo + w_clear + w_png + w_gear);

    int x = pad;
    l->btn_gal = (SK_Rect){ x, by, w_gal, btn_h }; x += w_gal + gap;
    l->btn_new = (SK_Rect){ x, by, w_new, btn_h }; x += w_new + ggap;
    l->btn_undo = (SK_Rect){ x, by, w_undo, btn_h }; x += w_undo + gap;
    l->btn_redo = (SK_Rect){ x, by, w_redo, btn_h }; x += w_redo + gap;
    l->btn_clear = (SK_Rect){ x, by, w_clear, btn_h }; x += w_clear + gap;
    l->btn_png = (SK_Rect){ x, by, w_png, btn_h }; x += w_png + ggap;
    l->btn_gear = (SK_Rect){ x, by, w_gear, btn_h }; x += w_gear + gap;
    l->btn_exit = (SK_Rect){ x, by, w_exit, btn_h };

    /* ---- Status strip ---- */
    l->status_rect = (SK_Rect){ 0, hdr_h, w, st_h };

    /* ---- Main Canvas Area ---- */
    int cy = hdr_h + st_h + pad / 2;
    int tb_y = h - tb_h;
    int ch = (tb_y - pad / 2) - cy;
    int cw = w - pad * 2;
    if (cw < 100) cw = 100;
    if (ch < 100) ch = 100;
    l->canvas_rect = (SK_Rect){ pad, cy, cw, ch };

    /* ---- Bottom Toolbar (2 crisp finger-friendly rows) ---- */
    l->tb_rect = (SK_Rect){ 0, tb_y, w, tb_h };
    int row_gap = clamp_i(tb_h / 14, 6, 18);
    int tb_vpad = clamp_i(tb_h / 12, 6, 20);
    int row_h = (tb_h - tb_vpad * 2 - row_gap) / 2;
    int r1_y = tb_y + tb_vpad;
    int r2_y = r1_y + row_h + row_gap;

    /* Row 1: 6 tool buttons */
    int tgap = clamp_i(w / 95, 6, 16);
    int tw = (inner - tgap * (PZ_TOOL_COUNT - 1)) / PZ_TOOL_COUNT;
    for (int i = 0; i < PZ_TOOL_COUNT; i++) {
        int bx = pad + i * (tw + tgap);
        int bw = (i == PZ_TOOL_COUNT - 1) ? (w - pad - bx) : tw;
        l->tool_btns[i] = (SK_Rect){ bx, r1_y, bw, row_h };
    }

    /* Row 2: [4 sizes] | [4 tones] | [BG template] | [Refresh mode] */
    int sg = clamp_i(w / 140, 4, 10);
    int sec_gap = clamp_i(w / 54, 10, 28);
    int avail2 = inner - sec_gap * 3;
    int sizes_total = (avail2 * 30) / 100;
    int tones_total = (avail2 * 30) / 100;
    int bg_w = (avail2 * 22) / 100;
    int refr_w = avail2 - sizes_total - tones_total - bg_w;

    int x2 = pad;
    int sz_w = (sizes_total - sg * 3) / 4;
    for (int i = 0; i < 4; i++) {
        int bx = x2 + i * (sz_w + sg);
        int bw = (i == 3) ? (x2 + sizes_total - bx) : sz_w;
        l->size_btns[i] = (SK_Rect){ bx, r2_y, bw, row_h };
    }
    x2 += sizes_total + sec_gap;

    int tn_w = (tones_total - sg * 3) / 4;
    for (int i = 0; i < 4; i++) {
        int bx = x2 + i * (tn_w + sg);
        int bw = (i == 3) ? (x2 + tones_total - bx) : tn_w;
        l->tone_btns[i] = (SK_Rect){ bx, r2_y, bw, row_h };
    }
    x2 += tones_total + sec_gap;

    l->bg_btn = (SK_Rect){ x2, r2_y, bg_w, row_h };
    x2 += bg_w + sec_gap;
    l->refr_btn = (SK_Rect){ x2, r2_y, refr_w, row_h };

    /* ---- Gallery Layout ---- */
    int gw_back = (inner * 19) / 100;
    int gw_new = (inner * 17) / 100;
    l->gal_back_btn = (SK_Rect){ pad, by, gw_back, btn_h };
    l->gal_exit_btn = l->btn_exit;
    l->gal_gear_btn = l->btn_gear;
    l->gal_new_btn = (SK_Rect){ l->gal_gear_btn.x - gap - gw_new, by, gw_new, btn_h };

    int pg_h = clamp_i((h * 68) / 1000, 56, 126);
    int grid_top = hdr_h + pad;
    int grid_bot = h - pg_h - pad;
    int cgap = clamp_i(w / 44, 12, 34);
    int card_w = (w - pad * 2 - cgap) / 2;
    int card_h = (grid_bot - grid_top - cgap * 2) / 3;

    for (int i = 0; i < PZ_GALLERY_PER_PAGE; i++) {
        int col = i % 2;
        int row = i / 2;
        int cx = pad + col * (card_w + cgap);
        int cby = grid_top + row * (card_h + cgap);
        l->gal_cards[i] = (SK_Rect){ cx, cby, card_w, card_h };

        int inner_pad = clamp_i(card_w / 24, 8, 22);
        int ab_h = clamp_i((card_h * 16) / 100, 32, 64);
        int ab_y = cby + card_h - inner_pad - ab_h;
        int ab_gap = clamp_i(inner_pad, 8, 18);
        int ab_w = (card_w - inner_pad * 2 - ab_gap) * 62 / 100;
        l->gal_open_btns[i] = (SK_Rect){ cx + inner_pad, ab_y, ab_w, ab_h };
        l->gal_del_btns[i] = (SK_Rect){ cx + inner_pad + ab_w + ab_gap, ab_y,
                                        card_w - inner_pad * 2 - ab_w - ab_gap, ab_h };
    }

    int pg_by = h - pg_h + clamp_i((pg_h - btn_h) / 2, 4, 24);
    int pg_bh = clamp_i(btn_h, 38, pg_h - 12);
    int pg_bw = (inner * 24) / 100;
    l->gal_prev_btn = (SK_Rect){ pad, pg_by, pg_bw, pg_bh };
    l->gal_next_btn = (SK_Rect){ w - pad - pg_bw, pg_by, pg_bw, pg_bh };

    /* ---- Confirm Modal ---- */
    int mw = clamp_i((w * 80) / 100, 360, 960);
    int mh = clamp_i((h * 24) / 100, 200, 460);
    int mx = (w - mw) / 2;
    int my = (h - mh) / 2;
    l->modal_card = (SK_Rect){ mx, my, mw, mh };
    int mb_pad = clamp_i(mw / 16, 20, 48);
    int mb_gap = clamp_i(mw / 24, 14, 32);
    int mb_h = clamp_i((mh * 28) / 100, 48, 108);
    int mb_w = (mw - mb_pad * 2 - mb_gap) / 2;
    int mb_y = my + mh - mb_pad - mb_h;
    l->modal_cancel = (SK_Rect){ mx + mb_pad, mb_y, mb_w, mb_h };
    l->modal_confirm = (SK_Rect){ mx + mb_pad + mb_w + mb_gap, mb_y, mb_w, mb_h };
}

/* ---- Original crisp vector icons for Pizarra tools & chrome ---- */

static void draw_tool_icon(SK_Canvas *c, PZ_Tool tool, int x, int y, int sz, uint8_t col, uint8_t bg) {
    float cx = (float)x + (float)sz * 0.5f;
    float cy = (float)y + (float)sz * 0.5f;
    float t = (float)sz * 0.085f;
    if (t < 1.8f) t = 1.8f;

    switch (tool) {
        case PZ_TOOL_PEN: {
            float x0 = (float)x + (float)sz * 0.18f;
            float y0 = (float)y + (float)sz * 0.80f;
            float x1 = (float)x + (float)sz * 0.78f;
            float y1 = (float)y + (float)sz * 0.20f;
            sk_line_aa(c, x0, y0, x1, y1, t * 2.1f, col);
            sk_line_aa(c, x0 + (float)sz * 0.08f, y0 - (float)sz * 0.08f,
                       x1 - (float)sz * 0.08f, y1 + (float)sz * 0.08f, t * 0.9f, bg);
            sk_fill_triangle(c, (int)x0 - 1, (int)y0 + 1,
                             (int)(x0 + sz * 0.18f), (int)(y0 - sz * 0.02f),
                             (int)(x0 + sz * 0.02f), (int)(y0 - sz * 0.18f), col);
            break;
        }
        case PZ_TOOL_ERASER: {
            int rw = (sz * 64) / 100;
            int rh = (sz * 44) / 100;
            int rx = x + (sz - rw) / 2;
            int ry = y + (sz - rh) / 2;
            sk_fill_round_rect(c, rx, ry, rw, rh, 4, bg);
            sk_round_rect_outline(c, rx, ry, rw, rh, 4, (int)t, col);
            sk_fill_rect(c, rx + rw / 2, ry, rw - rw / 2, rh, col);
            sk_line_aa(c, (float)x + sz * 0.14f, (float)y + sz * 0.82f,
                       (float)x + sz * 0.86f, (float)y + sz * 0.82f, t, col);
            break;
        }
        case PZ_TOOL_LINE: {
            float x0 = (float)x + sz * 0.20f;
            float y0 = (float)y + sz * 0.78f;
            float x1 = (float)x + sz * 0.80f;
            float y1 = (float)y + sz * 0.22f;
            sk_line_aa(c, x0, y0, x1, y1, t * 1.1f, col);
            sk_fill_circle(c, (int)x0, (int)y0, clamp_i(sz / 10, 2, 6), col);
            sk_fill_circle(c, (int)x1, (int)y1, clamp_i(sz / 10, 2, 6), col);
            break;
        }
        case PZ_TOOL_RECT: {
            int pad = (sz * 16) / 100;
            sk_round_rect_outline(c, x + pad, y + pad + sz / 10,
                                  sz - pad * 2, sz - pad * 2 - sz / 5,
                                  2, clamp_i((int)t, 2, 5), col);
            break;
        }
        case PZ_TOOL_CIRCLE: {
            sk_circle_outline(c, (int)cx, (int)cy, (sz * 34) / 100, clamp_i((int)t, 2, 5), col);
            break;
        }
        case PZ_TOOL_FILL: {
            /* Clean water/ink drop icon */
            int tip_y = y + (sz * 14) / 100;
            int body_cy = y + (sz * 60) / 100;
            int br = (sz * 26) / 100;
            sk_fill_circle(c, (int)cx, body_cy, br, col);
            sk_fill_triangle(c, (int)cx, tip_y,
                             (int)cx - br + 1, body_cy - 1,
                             (int)cx + br - 1, body_cy - 1, col);
            sk_fill_circle(c, (int)cx - br / 3, body_cy + br / 6, clamp_i(br / 4, 2, 5), bg);
            break;
        }
        default:
            break;
    }
}

static void draw_undo_redo_arrow(SK_Canvas *c, bool is_redo, int x, int y, int sz, uint8_t col) {
    float t = (float)sz * 0.09f;
    if (t < 1.8f) t = 1.8f;
    float s = is_redo ? 1.0f : -1.0f;
    float cx = (float)x + sz * 0.50f;
    float top_y = (float)y + sz * 0.34f;
    float bot_y = (float)y + sz * 0.72f;
    float tip_x = cx + s * sz * 0.32f;
    float back_x = cx - s * sz * 0.18f;
    float far_x = cx - s * sz * 0.28f;

    /* Clean U-curve stem + arrowhead (bg-independent!) */
    sk_line_aa(c, back_x, bot_y, cx + s * sz * 0.16f, bot_y, t, col);
    sk_line_aa(c, back_x, bot_y, far_x, (top_y + bot_y) * 0.5f, t, col);
    sk_line_aa(c, far_x, (top_y + bot_y) * 0.5f, back_x, top_y, t, col);
    sk_line_aa(c, back_x, top_y, tip_x - s * sz * 0.06f, top_y, t, col);

    int aw = clamp_i((sz * 22) / 100, 4, 14);
    int ah = clamp_i((sz * 20) / 100, 4, 12);
    int ax = (int)tip_x;
    int ay = (int)top_y;
    sk_fill_triangle(c, ax, ay,
                     ax - (int)(s * aw), ay - ah,
                     ax - (int)(s * aw), ay + ah, col);
}

static void draw_trash_icon(SK_Canvas *c, int x, int y, int sz, uint8_t col) {
    float t = (float)sz * 0.085f;
    if (t < 1.8f) t = 1.8f;
    int bx = x + (sz * 24) / 100;
    int bw = (sz * 52) / 100;
    int by = y + (sz * 30) / 100;
    int bh = (sz * 56) / 100;
    sk_line_aa(c, (float)x + sz * 0.16f, (float)by, (float)x + sz * 0.84f, (float)by, t, col);
    sk_line_aa(c, (float)x + sz * 0.38f, (float)y + sz * 0.18f,
               (float)x + sz * 0.62f, (float)y + sz * 0.18f, t, col);
    sk_round_rect_outline(c, bx, by, bw, bh, 3, clamp_i((int)t, 2, 4), col);
    sk_line_aa(c, (float)bx + bw * 0.34f, (float)by + bh * 0.22f,
               (float)bx + bw * 0.34f, (float)by + bh * 0.78f, t * 0.8f, col);
    sk_line_aa(c, (float)bx + bw * 0.66f, (float)by + bh * 0.22f,
               (float)bx + bw * 0.66f, (float)by + bh * 0.78f, t * 0.8f, col);
}

static void draw_bg_mini_icon(SK_Canvas *c, PZ_BgTemplate bg, int x, int y, int sz, uint8_t col) {
    sk_round_rect_outline(c, x, y, sz, sz, 3, 2, col);
    if (bg == PZ_BG_GRID) {
        sk_fill_rect(c, x + sz / 3, y + 2, 1, sz - 4, col);
        sk_fill_rect(c, x + (sz * 2) / 3, y + 2, 1, sz - 4, col);
        sk_fill_rect(c, x + 2, y + sz / 3, sz - 4, 1, col);
        sk_fill_rect(c, x + 2, y + (sz * 2) / 3, sz - 4, 1, col);
    } else if (bg == PZ_BG_DOTS) {
        int r = clamp_i(sz / 14, 1, 2);
        for (int gy = 1; gy <= 3; gy++) {
            for (int gx = 1; gx <= 3; gx++) {
                sk_fill_circle(c, x + (sz * gx) / 4, y + (sz * gy) / 4, r, col);
            }
        }
    } else if (bg == PZ_BG_LINES) {
        for (int gy = 1; gy <= 3; gy++) {
            sk_fill_rect(c, x + 3, y + (sz * gy) / 4, sz - 6, 1, col);
        }
    }
}

/* ---- Lifecycle & Gallery Thumbnails ---- */

bool pz_ui_init(PZ_UI *ui, int w, int h, const char *docs_dir) {
    if (!ui) return false;
    memset(ui, 0, sizeof(*ui));
    compute_layout(&ui->layout, w, h);
    ui->screen = PZ_SCREEN_DRAW;
    ui->modal = PZ_MODAL_NONE;
    ui->pending_del_idx = -1;
    if (docs_dir && docs_dir[0]) {
        snprintf(ui->docs_dir, sizeof(ui->docs_dir), "%s", docs_dir);
    }
    snprintf(ui->current_doc, sizeof(ui->current_doc), "boceto_001.pzr");

    /* Size thumbnails to fit gallery card cleanly */
    const SK_Rect *card = &ui->layout.gal_cards[0];
    int ip = clamp_i(card->w / 24, 8, 22);
    int ab_h = clamp_i((card->h * 16) / 100, 32, 64);
    int tw = card->w - ip * 2;
    int th = card->h - ip * 3 - ab_h - clamp_i((card->h * 14) / 100, 26, 56);
    if (tw < 40) tw = 40;
    if (th < 40) th = 40;
    ui->thumb_w = tw;
    ui->thumb_h = th;
    for (int i = 0; i < PZ_GALLERY_PER_PAGE; i++) {
        ui->thumbs[i] = (uint8_t *)malloc((size_t)tw * (size_t)th);
        if (ui->thumbs[i]) memset(ui->thumbs[i], 0xFF, (size_t)tw * (size_t)th);
    }
    return true;
}

void pz_ui_free(PZ_UI *ui) {
    if (!ui) return;
    for (int i = 0; i < PZ_GALLERY_PER_PAGE; i++) {
        free(ui->thumbs[i]);
        ui->thumbs[i] = NULL;
    }
}

void pz_ui_set_status(PZ_UI *ui, const char *msg) {
    if (!ui) return;
    if (!msg) msg = "";
    snprintf(ui->status, sizeof(ui->status), "%s", msg);
}

void pz_ui_invalidate_thumbs(PZ_UI *ui) {
    if (!ui) return;
    for (int i = 0; i < PZ_GALLERY_PER_PAGE; i++) {
        ui->thumb_valid[i] = false;
        ui->thumb_names[i][0] = '\0';
    }
}

void pz_ui_refresh_gallery(PZ_UI *ui) {
    if (!ui) return;
    ui->doc_count = pz_io_list_docs(ui->docs_dir, ui->docs, PZ_MAX_DOCS);
    int pages = (ui->doc_count + PZ_GALLERY_PER_PAGE - 1) / PZ_GALLERY_PER_PAGE;
    if (pages < 1) pages = 1;
    if (ui->gal_page >= pages) ui->gal_page = pages - 1;
    if (ui->gal_page < 0) ui->gal_page = 0;
    pz_ui_invalidate_thumbs(ui);

    int start = ui->gal_page * PZ_GALLERY_PER_PAGE;
    for (int i = 0; i < PZ_GALLERY_PER_PAGE; i++) {
        int idx = start + i;
        if (idx >= ui->doc_count || !ui->thumbs[i]) break;
        char full[512];
        snprintf(full, sizeof(full), "%s/%s", ui->docs_dir, ui->docs[idx].name);
        if (pz_io_load_pzr_thumb(full, ui->thumbs[i], ui->thumb_w, ui->thumb_h)) {
            ui->thumb_valid[i] = true;
            snprintf(ui->thumb_names[i], sizeof(ui->thumb_names[i]), "%s", ui->docs[idx].name);
        }
    }
}

/* ---- Rendering helpers ---- */

static void draw_btn(SK_Canvas *c, SK_Rect r, bool filled_dark, bool enabled, int rad) {
    uint8_t bg = filled_dark ? (enabled ? 0x1A : 0xB8) : 0xFF;
    uint8_t brd = enabled ? 0x1A : 0xB4;
    sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, bg);
    if (!filled_dark) {
        sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, 2, brd);
    }
}

void pz_ui_render_topbar(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc) {
    const PZ_Layout *l = &ui->layout;
    int rad = clamp_i(l->btn_gal.h / 5, 6, 14);
    int font_px = clamp_i((l->btn_gal.h * 34) / 100, 13, 30);
    int icon_sz = clamp_i((l->btn_gal.h * 52) / 100, 20, 48);

    sk_fill_rect(c, 0, 0, l->w, l->hdr_h, 0xF2);
    sk_fill_rect(c, 0, l->hdr_h - 2, l->w, 2, 0x1A);

    /* GAL */
    draw_btn(c, l->btn_gal, false, true, rad);
    sk_text_draw_aligned(c, l->btn_gal.x, l->btn_gal.y, l->btn_gal.w, l->btn_gal.h,
                         "GAL.", font_px, true, 0x11, SK_ALIGN_CENTER);

    /* + (NEW) */
    draw_btn(c, l->btn_new, false, true, rad);
    sk_draw_icon(c, SK_ICON_PLUS,
                 l->btn_new.x + (l->btn_new.w - icon_sz) / 2,
                 l->btn_new.y + (l->btn_new.h - icon_sz) / 2,
                 icon_sz, 0x11);

    /* UNDO */
    bool can_u = pz_canvas_can_undo(pc);
    draw_btn(c, l->btn_undo, false, can_u, rad);
    draw_undo_redo_arrow(c, false,
                         l->btn_undo.x + (l->btn_undo.w - icon_sz) / 2,
                         l->btn_undo.y + (l->btn_undo.h - icon_sz) / 2,
                         icon_sz, can_u ? 0x11 : 0xB4);

    /* REDO */
    bool can_r = pz_canvas_can_redo(pc);
    draw_btn(c, l->btn_redo, false, can_r, rad);
    draw_undo_redo_arrow(c, true,
                         l->btn_redo.x + (l->btn_redo.w - icon_sz) / 2,
                         l->btn_redo.y + (l->btn_redo.h - icon_sz) / 2,
                         icon_sz, can_r ? 0x11 : 0xB4);

    /* CLEAR */
    draw_btn(c, l->btn_clear, false, true, rad);
    draw_trash_icon(c,
                    l->btn_clear.x + (l->btn_clear.w - icon_sz) / 2,
                    l->btn_clear.y + (l->btn_clear.h - icon_sz) / 2,
                    icon_sz, 0x11);

    /* PNG EXPORT */
    draw_btn(c, l->btn_png, false, true, rad);
    sk_text_draw_aligned(c, l->btn_png.x, l->btn_png.y, l->btn_png.w, l->btn_png.h,
                         "PNG", font_px, true, 0x11, SK_ALIGN_CENTER);

    /* QUICK SETTINGS GEAR */
    draw_btn(c, l->btn_gear, false, true, rad);
    sk_draw_icon(c, SK_ICON_GEAR,
                 l->btn_gear.x + (l->btn_gear.w - icon_sz) / 2,
                 l->btn_gear.y + (l->btn_gear.h - icon_sz) / 2,
                 icon_sz, 0x11);

    /* SALIR */
    draw_btn(c, l->btn_exit, true, true, rad);
    sk_text_draw_aligned(c, l->btn_exit.x, l->btn_exit.y, l->btn_exit.w, l->btn_exit.h,
                         "SALIR", font_px, true, 0xFF, SK_ALIGN_CENTER);
}

void pz_ui_render_status(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc,
                         const PZ_Settings *st) {
    const PZ_Layout *l = &ui->layout;
    SK_Rect sr = l->status_rect;
    int px = clamp_i((sr.h * 50) / 100, 12, 24);
    sk_fill_rect(c, sr.x, sr.y, sr.w, sr.h, 0xFA);

    char label[40];
    pz_io_doc_label(ui->current_doc, label, sizeof(label));
    char left[160];
    if (ui->status[0]) {
        snprintf(left, sizeof(left), "%s · %s", label, ui->status);
    } else {
        snprintf(left, sizeof(left), "%s · %s · %s", label, pz_tool_name(pc->tool), pz_tone_name(pc->tone_idx));
    }
    sk_text_draw_aligned(c, l->pad, sr.y, (sr.w * 72) / 100, sr.h,
                         left, px, false, 0x44, SK_ALIGN_LEFT);

    char right[64];
    snprintf(right, sizeof(right), "%dx%d · %s", pc->w, pc->h, refresh_short_label(st->refresh_mode));
    sk_text_draw_aligned(c, sr.x, sr.y, sr.w - l->pad, sr.h,
                         right, px, false, 0x66, SK_ALIGN_RIGHT);
}

void pz_ui_render_toolbar(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc,
                          const PZ_Settings *st) {
    const PZ_Layout *l = &ui->layout;
    SK_Rect tb = l->tb_rect;
    sk_fill_rect(c, tb.x, tb.y, tb.w, tb.h, 0xF2);
    sk_fill_rect(c, tb.x, tb.y, tb.w, 2, 0x1A);

    int rad = clamp_i(l->tool_btns[0].h / 6, 6, 14);
    int icon_sz = clamp_i((l->tool_btns[0].h * 46) / 100, 18, 42);
    int lbl_px = clamp_i((l->tool_btns[0].h * 26) / 100, 11, 22);

    /* Row 1: Tools */
    for (int i = 0; i < PZ_TOOL_COUNT; i++) {
        SK_Rect r = l->tool_btns[i];
        bool active = (pc->tool == (PZ_Tool)i);
        uint8_t bg = active ? 0x1A : 0xFF;
        uint8_t fg = active ? 0xFF : 0x11;
        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, bg);
        if (!active) sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, 2, 0x1A);

        int ix = r.x + (r.w - icon_sz) / 2;
        int iy = r.y + clamp_i(r.h / 10, 3, 10);
        draw_tool_icon(c, (PZ_Tool)i, ix, iy, icon_sz, fg, bg);

        int ty = iy + icon_sz;
        sk_text_draw_aligned(c, r.x, ty, r.w, (r.y + r.h) - ty,
                             pz_tool_name((PZ_Tool)i), lbl_px, active, fg, SK_ALIGN_CENTER);
    }

    /* Row 2: 4 Brush sizes (solid dot for ink/shapes, hollow ring for eraser) */
    bool is_eraser = (pc->tool == PZ_TOOL_ERASER);
    for (int i = 0; i < 4; i++) {
        SK_Rect r = l->size_btns[i];
        bool active = (pc->brush_idx == (uint8_t)i);
        uint8_t bg = active ? 0x1A : 0xFF;
        uint8_t fg = active ? 0xFF : 0x11;
        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, bg);
        if (!active) sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, 2, 0x55);

        int max_dr = clamp_i((r.h * 34) / 100, 6, 26);
        int dot_r = clamp_i((max_dr * (i + 1)) / 4, 2, max_dr);
        if (is_eraser) {
            int er = clamp_i(dot_r + 2, 4, max_dr);
            sk_circle_outline(c, r.x + r.w / 2, r.y + r.h / 2, er, clamp_i(er / 4, 2, 4), fg);
        } else {
            sk_fill_circle(c, r.x + r.w / 2, r.y + r.h / 2, dot_r, fg);
        }
    }

    /* Row 2: 4 Grayscale ink tones */
    for (int i = 0; i < 4; i++) {
        SK_Rect r = l->tone_btns[i];
        bool active = (pc->tone_idx == (uint8_t)i);
        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, 0xFF);
        sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, active ? 4 : 2, active ? 0x11 : 0x77);
        int sp = clamp_i(r.h / 6, 5, 14);
        uint8_t tv = pz_tone_value((uint8_t)i);
        sk_fill_round_rect(c, r.x + sp, r.y + sp, r.w - sp * 2, r.h - sp * 2, rad / 2, tv);
        if (tv >= 0x80) {
            sk_round_rect_outline(c, r.x + sp, r.y + sp, r.w - sp * 2, r.h - sp * 2, rad / 2, 1, 0x55);
        }
        if (active) {
            int dot = clamp_i(r.h / 10, 3, 7);
            sk_fill_circle(c, r.x + r.w / 2, r.y + r.h / 2, dot, (tv <= 0x60) ? 0xFF : 0x11);
        }
    }

    /* Row 2: Background Template selector */
    SK_Rect bgr = l->bg_btn;
    sk_fill_round_rect(c, bgr.x, bgr.y, bgr.w, bgr.h, rad, 0xFF);
    sk_round_rect_outline(c, bgr.x, bgr.y, bgr.w, bgr.h, rad, 2, 0x1A);
    int mi = clamp_i((bgr.h * 46) / 100, 16, 36);
    int bpx = clamp_i((bgr.h * 30) / 100, 11, 24);
    int bg_gap = clamp_i(bgr.w / 24, 6, 14);
    int label_w = sk_text_width(pz_bg_name(pc->bg), bpx, true);
    int total_w = mi + bg_gap + label_w;
    int gx = bgr.x + (bgr.w - total_w) / 2;
    if (gx < bgr.x + 6) gx = bgr.x + 6;
    draw_bg_mini_icon(c, pc->bg, gx, bgr.y + (bgr.h - mi) / 2, mi, 0x1A);
    sk_text_draw_aligned(c, gx + mi + bg_gap, bgr.y, label_w + 4, bgr.h,
                         pz_bg_name(pc->bg), bpx, true, 0x11, SK_ALIGN_LEFT);

    /* Row 2: Refresh mode toggle */
    SK_Rect rfr = l->refr_btn;
    sk_fill_round_rect(c, rfr.x, rfr.y, rfr.w, rfr.h, rad, 0xFF);
    sk_round_rect_outline(c, rfr.x, rfr.y, rfr.w, rfr.h, rad, 2, 0x1A);
    sk_text_draw_aligned(c, rfr.x, rfr.y, rfr.w, rfr.h,
                         refresh_short_label(st->refresh_mode), bpx, true, 0x11, SK_ALIGN_CENTER);
}

static void render_draw_screen(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc,
                               const PZ_Settings *st, const PZ_ShapePreview *pv) {
    const PZ_Layout *l = &ui->layout;
    sk_clear(c, 0xFA);

    pz_ui_render_topbar(c, ui, pc);
    pz_ui_render_status(c, ui, pc, st);

    /* Drawing pad frame + composited layered canvas */
    SK_Rect cr = l->canvas_rect;
    pz_canvas_composite_rect(pc, pv, c->curr, c->w, c->h, c->w,
                             cr.x, cr.y, (SK_Rect){ 0, 0, pc->w, pc->h });
    sk_rect_outline(c, cr.x - 2, cr.y - 2, cr.w + 4, cr.h + 4, 2, 0x1A);

    pz_ui_render_toolbar(c, ui, pc, st);
}

static void render_gallery_screen(SK_Canvas *c, const PZ_UI *ui) {
    const PZ_Layout *l = &ui->layout;
    int rad = clamp_i(l->gal_back_btn.h / 5, 6, 14);
    int font_px = clamp_i((l->gal_back_btn.h * 34) / 100, 13, 30);
    int icon_sz = clamp_i((l->gal_gear_btn.h * 52) / 100, 20, 48);

    sk_clear(c, 0xF5);

    /* Header */
    sk_fill_rect(c, 0, 0, l->w, l->hdr_h, 0xFF);
    sk_fill_rect(c, 0, l->hdr_h - 2, l->w, 2, 0x1A);

    draw_btn(c, l->gal_back_btn, false, true, rad);
    sk_text_draw_aligned(c, l->gal_back_btn.x, l->gal_back_btn.y,
                         l->gal_back_btn.w, l->gal_back_btn.h,
                         "VOLVER", font_px, true, 0x11, SK_ALIGN_CENTER);

    int title_x = l->gal_back_btn.x + l->gal_back_btn.w + 8;
    int title_w = l->gal_new_btn.x - title_x - 8;
    int pages = (ui->doc_count + PZ_GALLERY_PER_PAGE - 1) / PZ_GALLERY_PER_PAGE;
    if (pages < 1) pages = 1;
    char gtitle[64];
    snprintf(gtitle, sizeof(gtitle), "Galería (%d)", ui->doc_count);
    sk_text_draw_aligned(c, title_x, 0, title_w, l->hdr_h,
                         gtitle, clamp_i((l->hdr_h * 34) / 100, 16, 36), true, 0x11, SK_ALIGN_CENTER);

    draw_btn(c, l->gal_new_btn, true, true, rad);
    sk_text_draw_aligned(c, l->gal_new_btn.x, l->gal_new_btn.y,
                         l->gal_new_btn.w, l->gal_new_btn.h,
                         "+ NUEVO", font_px, true, 0xFF, SK_ALIGN_CENTER);

    draw_btn(c, l->gal_gear_btn, false, true, rad);
    sk_draw_icon(c, SK_ICON_GEAR,
                 l->gal_gear_btn.x + (l->gal_gear_btn.w - icon_sz) / 2,
                 l->gal_gear_btn.y + (l->gal_gear_btn.h - icon_sz) / 2,
                 icon_sz, 0x11);

    draw_btn(c, l->gal_exit_btn, true, true, rad);
    sk_text_draw_aligned(c, l->gal_exit_btn.x, l->gal_exit_btn.y,
                         l->gal_exit_btn.w, l->gal_exit_btn.h,
                         "SALIR", font_px, true, 0xFF, SK_ALIGN_CENTER);

    /* Empty state */
    if (ui->doc_count == 0) {
        int cw = (l->w * 74) / 100;
        int ch = (l->h * 22) / 100;
        int cx = (l->w - cw) / 2;
        int cy = (l->h - ch) / 2;
        sk_fill_round_rect(c, cx, cy, cw, ch, 16, 0xFF);
        sk_round_rect_outline(c, cx, cy, cw, ch, 16, 2, 0x1A);
        sk_text_draw_aligned(c, cx, cy + ch / 4, cw, ch / 4,
                             "Aún no hay bocetos guardados",
                             sc(30, 1072, l->w), true, 0x11, SK_ALIGN_CENTER);
        sk_text_draw_aligned(c, cx, cy + (ch * 55) / 100, cw, ch / 4,
                             "Toca + NUEVO para empezar a dibujar",
                             sc(22, 1072, l->w), false, 0x55, SK_ALIGN_CENTER);
    } else {
        int start = ui->gal_page * PZ_GALLERY_PER_PAGE;
        for (int i = 0; i < PZ_GALLERY_PER_PAGE; i++) {
            int idx = start + i;
            if (idx >= ui->doc_count) break;
            const PZ_DocEntry *d = &ui->docs[idx];
            SK_Rect card = l->gal_cards[i];
            bool is_cur = (strcmp(d->name, ui->current_doc) == 0);

            sk_fill_round_rect(c, card.x, card.y, card.w, card.h, 14, 0xFF);
            sk_round_rect_outline(c, card.x, card.y, card.w, card.h, 14, is_cur ? 4 : 2, 0x1A);

            int ip = clamp_i(card.w / 24, 8, 22);
            int tx = card.x + ip;
            int ty = card.y + ip;
            int tw = ui->thumb_w;
            int th = ui->thumb_h;

            /* Composite thumbnail onto canvas */
            sk_fill_rect(c, tx, ty, tw, th, 0xFF);
            if (ui->thumb_valid[i] && ui->thumbs[i]) {
                for (int py = 0; py < th; py++) {
                    int dy = ty + py;
                    if ((unsigned)dy >= (unsigned)c->h) continue;
                    const uint8_t *srow = ui->thumbs[i] + py * tw;
                    uint8_t *drow = c->curr + (size_t)dy * (size_t)c->w + tx;
                    for (int px = 0; px < tw; px++) {
                        if ((unsigned)(tx + px) >= (unsigned)c->w) continue;
                        uint8_t v = srow[px];
                        drow[px] = (v == PZ_INK_EMPTY) ? 0xFA : v;
                    }
                }
            }
            sk_rect_outline(c, tx, ty, tw, th, 1, 0x88);

            /* Card caption */
            int cap_y = ty + th + clamp_i(ip / 2, 4, 10);
            int cap_h = l->gal_open_btns[i].y - cap_y - 4;
            char cap[80];
            snprintf(cap, sizeof(cap), "%s%s · %s",
                     d->label, is_cur ? " *" : "", pz_bg_name(d->bg));
            sk_text_draw_aligned(c, tx, cap_y, tw, cap_h,
                                 cap, clamp_i(sc(21, 1072, l->w), 12, 26),
                                 is_cur, 0x11, SK_ALIGN_LEFT);

            /* Action buttons */
            int ab_rad = clamp_i(l->gal_open_btns[i].h / 5, 5, 12);
            int ab_px = clamp_i((l->gal_open_btns[i].h * 38) / 100, 11, 24);
            draw_btn(c, l->gal_open_btns[i], true, true, ab_rad);
            sk_text_draw_aligned(c, l->gal_open_btns[i].x, l->gal_open_btns[i].y,
                                 l->gal_open_btns[i].w, l->gal_open_btns[i].h,
                                 "ABRIR", ab_px, true, 0xFF, SK_ALIGN_CENTER);

            draw_btn(c, l->gal_del_btns[i], false, true, ab_rad);
            sk_text_draw_aligned(c, l->gal_del_btns[i].x, l->gal_del_btns[i].y,
                                 l->gal_del_btns[i].w, l->gal_del_btns[i].h,
                                 "BORRAR", ab_px, true, 0x11, SK_ALIGN_CENTER);
        }
    }

    /* Footer pagination */
    int pg_y = l->gal_prev_btn.y;
    int pg_h = l->gal_prev_btn.h;
    bool has_prev = ui->gal_page > 0;
    bool has_next = ui->gal_page + 1 < pages;
    draw_btn(c, l->gal_prev_btn, false, has_prev, rad);
    sk_text_draw_aligned(c, l->gal_prev_btn.x, pg_y, l->gal_prev_btn.w, pg_h,
                         "ANTERIOR", font_px, true, has_prev ? 0x11 : 0xB4, SK_ALIGN_CENTER);

    char pinfo[128];
    snprintf(pinfo, sizeof(pinfo), "Pág. %d / %d", ui->gal_page + 1, pages);
    int mid_x = l->gal_prev_btn.x + l->gal_prev_btn.w;
    int mid_w = l->gal_next_btn.x - mid_x;
    sk_text_draw_aligned(c, mid_x, pg_y, mid_w, pg_h,
                         pinfo, clamp_i(sc(22, 1072, l->w), 13, 28), false, 0x44, SK_ALIGN_CENTER);

    draw_btn(c, l->gal_next_btn, false, has_next, rad);
    sk_text_draw_aligned(c, l->gal_next_btn.x, pg_y, l->gal_next_btn.w, pg_h,
                         "SIGUIENTE", font_px, true, has_next ? 0x11 : 0xB4, SK_ALIGN_CENTER);
}

static void render_modal(SK_Canvas *c, const PZ_UI *ui) {
    const PZ_Layout *l = &ui->layout;
    /* Subtle e-ink scrim */
    sk_fill_dots(c, 0, 0, l->w, l->h, 6, 2, 0x88);

    SK_Rect m = l->modal_card;
    sk_fill_round_rect(c, m.x + 6, m.y + 8, m.w, m.h, 20, 0x55);
    sk_fill_round_rect(c, m.x, m.y, m.w, m.h, 20, 0xFF);
    sk_round_rect_outline(c, m.x, m.y, m.w, m.h, 20, 3, 0x11);

    const char *title = (ui->modal == PZ_MODAL_CLEAR) ? "¿Limpiar el lienzo?" : "¿Borrar este boceto?";
    const char *sub = (ui->modal == PZ_MODAL_CLEAR)
                      ? "Se conservará la plantilla · podrás Deshacer"
                      : "Se eliminará el archivo .pzr guardado";

    sk_text_draw_aligned(c, m.x + 24, m.y + (m.h * 16) / 100, m.w - 48, (m.h * 22) / 100,
                         title, clamp_i(sc(34, 1072, l->w), 18, 46), true, 0x11, SK_ALIGN_CENTER);
    sk_text_draw_aligned(c, m.x + 24, m.y + (m.h * 40) / 100, m.w - 48, (m.h * 18) / 100,
                         sub, clamp_i(sc(22, 1072, l->w), 13, 28), false, 0x55, SK_ALIGN_CENTER);

    int rad = clamp_i(l->modal_cancel.h / 5, 8, 16);
    int bpx = clamp_i((l->modal_cancel.h * 36) / 100, 14, 30);
    draw_btn(c, l->modal_cancel, false, true, rad);
    sk_text_draw_aligned(c, l->modal_cancel.x, l->modal_cancel.y,
                         l->modal_cancel.w, l->modal_cancel.h,
                         "CANCELAR", bpx, true, 0x11, SK_ALIGN_CENTER);

    draw_btn(c, l->modal_confirm, true, true, rad);
    sk_text_draw_aligned(c, l->modal_confirm.x, l->modal_confirm.y,
                         l->modal_confirm.w, l->modal_confirm.h,
                         (ui->modal == PZ_MODAL_CLEAR) ? "LIMPIAR" : "BORRAR",
                         bpx, true, 0xFF, SK_ALIGN_CENTER);
}

void pz_ui_render(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc,
                  const PZ_Settings *st, const PZ_ShapePreview *pv) {
    if (ui->screen == PZ_SCREEN_GALLERY) {
        render_gallery_screen(c, ui);
    } else {
        render_draw_screen(c, ui, pc, st, pv);
    }
    if (ui->modal != PZ_MODAL_NONE) {
        render_modal(c, ui);
    }
}

/* ---- Touch Handling (chrome, toolbar, gallery, modals) ---- */

static bool tap_in(const SK_TouchPoint *t, SK_Rect r) {
    return t->just_released && pt_in(t->x, t->y, r) && pt_in(t->down_x, t->down_y, r);
}

PZ_Action pz_ui_handle_chrome_input(PZ_UI *ui, PZ_Canvas *pc, PZ_Settings *st,
                                    const SK_InputState *in, int *out_doc_idx) {
    if (out_doc_idx) *out_doc_idx = -1;
    const PZ_Layout *l = &ui->layout;

    for (int i = 0; i < SK_MAX_TOUCHES; i++) {
        const SK_TouchPoint *t = &in->touches[i];
        if (!t->just_released) continue;

        /* Active confirm modal captures all taps */
        if (ui->modal != PZ_MODAL_NONE) {
            if (tap_in(t, l->modal_cancel)) {
                ui->modal = PZ_MODAL_NONE;
                return PZ_ACT_REDRAW_FULL;
            }
            if (tap_in(t, l->modal_confirm)) {
                if (ui->modal == PZ_MODAL_CLEAR) {
                    ui->modal = PZ_MODAL_NONE;
                    return PZ_ACT_CLEAR_CONFIRMED;
                }
                if (ui->modal == PZ_MODAL_DELETE) {
                    int idx = ui->pending_del_idx;
                    ui->modal = PZ_MODAL_NONE;
                    ui->pending_del_idx = -1;
                    if (out_doc_idx) *out_doc_idx = idx;
                    return PZ_ACT_DELETE_DOC;
                }
            }
            return PZ_ACT_NONE;
        }

        if (ui->screen == PZ_SCREEN_GALLERY) {
            if (tap_in(t, l->gal_back_btn)) {
                ui->screen = PZ_SCREEN_DRAW;
                return PZ_ACT_CLOSE_GALLERY;
            }
            if (tap_in(t, l->gal_new_btn)) {
                ui->screen = PZ_SCREEN_DRAW;
                return PZ_ACT_NEW_DOC;
            }
            if (tap_in(t, l->gal_gear_btn)) return PZ_ACT_OPEN_QUICK;
            if (tap_in(t, l->gal_exit_btn)) return PZ_ACT_QUIT;

            int pages = (ui->doc_count + PZ_GALLERY_PER_PAGE - 1) / PZ_GALLERY_PER_PAGE;
            if (pages < 1) pages = 1;
            if (tap_in(t, l->gal_prev_btn) && ui->gal_page > 0) {
                ui->gal_page--;
                pz_ui_refresh_gallery(ui);
                return PZ_ACT_REDRAW_FULL;
            }
            if (tap_in(t, l->gal_next_btn) && ui->gal_page + 1 < pages) {
                ui->gal_page++;
                pz_ui_refresh_gallery(ui);
                return PZ_ACT_REDRAW_FULL;
            }

            int start = ui->gal_page * PZ_GALLERY_PER_PAGE;
            for (int k = 0; k < PZ_GALLERY_PER_PAGE; k++) {
                int idx = start + k;
                if (idx >= ui->doc_count) break;
                if (tap_in(t, l->gal_del_btns[k])) {
                    ui->pending_del_idx = idx;
                    ui->modal = PZ_MODAL_DELETE;
                    return PZ_ACT_REDRAW_FULL;
                }
                if (tap_in(t, l->gal_open_btns[k]) || tap_in(t, l->gal_cards[k])) {
                    if (out_doc_idx) *out_doc_idx = idx;
                    ui->screen = PZ_SCREEN_DRAW;
                    return PZ_ACT_OPEN_DOC;
                }
            }
            return PZ_ACT_NONE;
        }

        /* Draw screen: Top Bar */
        if (tap_in(t, l->btn_gal)) {
            return PZ_ACT_OPEN_GALLERY;
        }
        if (tap_in(t, l->btn_new)) {
            return PZ_ACT_NEW_DOC;
        }
        if (tap_in(t, l->btn_undo)) {
            return PZ_ACT_UNDO;
        }
        if (tap_in(t, l->btn_redo)) {
            return PZ_ACT_REDO;
        }
        if (tap_in(t, l->btn_clear)) {
            if (!pz_canvas_is_empty(pc)) {
                ui->modal = PZ_MODAL_CLEAR;
                return PZ_ACT_REDRAW_FULL;
            }
            pz_ui_set_status(ui, "El lienzo ya está vacío");
            return PZ_ACT_REDRAW_CHROME;
        }
        if (tap_in(t, l->btn_png)) {
            return PZ_ACT_EXPORT_PNG;
        }
        if (tap_in(t, l->btn_gear)) {
            return PZ_ACT_OPEN_QUICK;
        }
        if (tap_in(t, l->btn_exit)) {
            return PZ_ACT_QUIT;
        }

        /* Bottom Toolbar: Tools */
        for (int k = 0; k < PZ_TOOL_COUNT; k++) {
            if (tap_in(t, l->tool_btns[k])) {
                pc->tool = (PZ_Tool)k;
                pz_ui_set_status(ui, "");
                return PZ_ACT_REDRAW_CHROME;
            }
        }
        /* Brush sizes */
        for (int k = 0; k < 4; k++) {
            if (tap_in(t, l->size_btns[k])) {
                pc->brush_idx = (uint8_t)k;
                st->brush_idx = (uint8_t)k;
                pz_ui_set_status(ui, "");
                return PZ_ACT_REDRAW_CHROME;
            }
        }
        /* Ink tones */
        for (int k = 0; k < 4; k++) {
            if (tap_in(t, l->tone_btns[k])) {
                pc->tone_idx = (uint8_t)k;
                st->tone_idx = (uint8_t)k;
                pz_ui_set_status(ui, "");
                return PZ_ACT_REDRAW_CHROME;
            }
        }
        /* Background template cycle */
        if (tap_in(t, l->bg_btn)) {
            pc->bg = (PZ_BgTemplate)(((int)pc->bg + 1) % PZ_BG_COUNT);
            st->default_bg = (uint8_t)pc->bg;
            char msg[64];
            snprintf(msg, sizeof(msg), "Plantilla: %s", pz_bg_name(pc->bg));
            pz_ui_set_status(ui, msg);
            return PZ_ACT_BG_CHANGED;
        }
        /* Refresh mode cycle */
        if (tap_in(t, l->refr_btn)) {
            st->refresh_mode = (uint8_t)((st->refresh_mode + 1u) % 3u);
            char msg[64];
            snprintf(msg, sizeof(msg), "Refresco: %s", refresh_short_label(st->refresh_mode));
            pz_ui_set_status(ui, msg);
            return PZ_ACT_REFRESH_CHANGED;
        }
    }
    return PZ_ACT_NONE;
}
