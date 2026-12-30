#include "pz_ui.h"

#include <math.h>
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

    /* Slimmer margins and single bottom row give ~84%+ height to the drawing pad */
    int pad = clamp_i(w / 60, 8, 26);
    int hdr_h = clamp_i((h * 55) / 1000, 48, 114);
    int st_h = clamp_i((h * 20) / 1000, 18, 36);
    int tb_h = clamp_i((h * 70) / 1000, 62, 134);
    l->pad = pad;
    l->hdr_h = hdr_h;
    l->st_h = st_h;
    l->tb_h = tb_h;

    int inner = w - pad * 2;
    int btn_h = clamp_i((hdr_h * 72) / 100, 36, 84);
    int by = (hdr_h - btn_h) / 2;
    int gap = clamp_i(w / 110, 5, 14);
    int ggap = clamp_i(gap * 2, 10, 28);

    /* ---- Top Bar: [GAL.][+]  [UNDO][REDO][CLEAR]  [OPC.][GEAR][SALIR] ---- */
    int avail = inner - gap * 5 - ggap * 2;
    int w_gal   = (avail * 14) / 100;
    int w_new   = (avail * 9) / 100;
    int w_undo  = (avail * 11) / 100;
    int w_redo  = (avail * 11) / 100;
    int w_clear = (avail * 11) / 100;
    int w_opts  = (avail * 14) / 100;
    int w_gear  = clamp_i(btn_h, avail * 9 / 100, avail * 12 / 100);
    int w_exit  = avail - (w_gal + w_new + w_undo + w_redo + w_clear + w_opts + w_gear);

    int x = pad;
    l->btn_gal = (SK_Rect){ x, by, w_gal, btn_h }; x += w_gal + gap;
    l->btn_new = (SK_Rect){ x, by, w_new, btn_h }; x += w_new + ggap;
    l->btn_undo = (SK_Rect){ x, by, w_undo, btn_h }; x += w_undo + gap;
    l->btn_redo = (SK_Rect){ x, by, w_redo, btn_h }; x += w_redo + gap;
    l->btn_clear = (SK_Rect){ x, by, w_clear, btn_h }; x += w_clear + ggap;
    l->btn_opts = (SK_Rect){ x, by, w_opts, btn_h }; x += w_opts + gap;
    l->btn_gear = (SK_Rect){ x, by, w_gear, btn_h }; x += w_gear + gap;
    l->btn_exit = (SK_Rect){ x, by, w_exit, btn_h };

    /* ---- Status strip ---- */
    l->status_rect = (SK_Rect){ 0, hdr_h, w, st_h };

    /* ---- Maximum Canvas Area ---- */
    int vmargin = clamp_i(pad / 2, 5, 14);
    int cy = hdr_h + st_h + vmargin;
    int tb_y = h - tb_h;
    int ch = (tb_y - vmargin) - cy;
    int cw = w - pad * 2;
    if (cw < 100) cw = 100;
    if (ch < 100) ch = 100;
    l->canvas_rect = (SK_Rect){ pad, cy, cw, ch };

    /* ---- Single-Row Bottom Toolbar (6 clean non-redundant controls) ---- */
    l->tb_rect = (SK_Rect){ 0, tb_y, w, tb_h };
    int tb_vpad = clamp_i(tb_h / 10, 6, 16);
    int row_h = tb_h - tb_vpad * 2;
    int r_y = tb_y + tb_vpad;
    int tgap = clamp_i(w / 110, 5, 14);
    int avail_tb = inner - tgap * 5;

    int bw_pen    = (avail_tb * 15) / 100;
    int bw_spray  = (avail_tb * 15) / 100;
    int bw_eraser = (avail_tb * 15) / 100;
    int bw_fill   = (avail_tb * 14) / 100;
    int bw_shapes = (avail_tb * 21) / 100;
    int bw_brush  = avail_tb - (bw_pen + bw_spray + bw_eraser + bw_fill + bw_shapes);

    int bx = pad;
    l->btn_pen    = (SK_Rect){ bx, r_y, bw_pen, row_h };    bx += bw_pen + tgap;
    l->btn_spray  = (SK_Rect){ bx, r_y, bw_spray, row_h };  bx += bw_spray + tgap;
    l->btn_eraser = (SK_Rect){ bx, r_y, bw_eraser, row_h }; bx += bw_eraser + tgap;
    l->btn_fill   = (SK_Rect){ bx, r_y, bw_fill, row_h };   bx += bw_fill + tgap;
    l->btn_shapes = (SK_Rect){ bx, r_y, bw_shapes, row_h }; bx += bw_shapes + tgap;
    l->btn_brush  = (SK_Rect){ bx, r_y, bw_brush, row_h };

    /* ---- Gallery Screen ---- */
    int gw_back = (inner * 19) / 100;
    int gw_new = (inner * 17) / 100;
    l->gal_back_btn = (SK_Rect){ pad, by, gw_back, btn_h };
    l->gal_exit_btn = l->btn_exit;
    l->gal_gear_btn = l->btn_gear;
    l->gal_new_btn = (SK_Rect){ l->gal_gear_btn.x - gap - gw_new, by, gw_new, btn_h };

    int pg_h = clamp_i((h * 64) / 1000, 52, 120);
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

        int ip = clamp_i(card_w / 24, 8, 22);
        int ab_h = clamp_i((card_h * 16) / 100, 32, 64);
        int ab_y = cby + card_h - ip - ab_h;
        int ab_gap = clamp_i(ip, 8, 18);
        int ab_w = (card_w - ip * 2 - ab_gap) * 62 / 100;
        l->gal_open_btns[i] = (SK_Rect){ cx + ip, ab_y, ab_w, ab_h };
        l->gal_del_btns[i] = (SK_Rect){ cx + ip + ab_w + ab_gap, ab_y,
                                        card_w - ip * 2 - ab_w - ab_gap, ab_h };
    }

    int pg_by = h - pg_h + clamp_i((pg_h - btn_h) / 2, 4, 24);
    int pg_bh = clamp_i(btn_h, 36, pg_h - 10);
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
    int mb_h = clamp_i((mh * 28) / 100, 44, 102);
    int mb_w = (mw - mb_pad * 2 - mb_gap) / 2;
    int mb_y = my + mh - mb_pad - mb_h;
    l->modal_cancel = (SK_Rect){ mx + mb_pad, mb_y, mb_w, mb_h };
    l->modal_confirm = (SK_Rect){ mx + mb_pad + mb_w + mb_gap, mb_y, mb_w, mb_h };

    /* ---- Shapes Picker Modal (4x2 shapes + Line Style + Fill Style) ---- */
    int sw = clamp_i((w * 90) / 100, 460, 1180);
    int sh = clamp_i((h * 46) / 100, 360, 880);
    int sx = (w - sw) / 2;
    int sy = tb_y - sh - clamp_i(h / 55, 10, 26);
    if (sy < hdr_h + 12) sy = (h - sh) / 2;
    l->sh_card = (SK_Rect){ sx, sy, sw, sh };

    int mpad = clamp_i(sw / 28, 14, 34);
    int mgap = clamp_i(sw / 64, 8, 18);
    int mhdr_h = clamp_i((sh * 13) / 100, 46, 98);
    int done_w = clamp_i((sw * 21) / 100, 96, 210);
    int done_h = clamp_i((mhdr_h * 76) / 100, 36, 72);
    l->sh_done = (SK_Rect){ sx + sw - mpad - done_w, sy + (mhdr_h - done_h) / 2 + 2,
                            done_w, done_h };

    int s_in_w = sw - mpad * 2;
    int ycur = sy + mhdr_h + mgap;
    int grid_h = (sh * 44) / 100;
    int tile_h = (grid_h - mgap) / 2;
    int tile_w = (s_in_w - mgap * 3) / 4;
    for (int i = 0; i < PZ_SHAPE_COUNT; i++) {
        int col = i % 4;
        int row = i / 4;
        int tx = sx + mpad + col * (tile_w + mgap);
        int tw = (col == 3) ? (sx + sw - mpad - tx) : tile_w;
        int ty = ycur + row * (tile_h + mgap);
        l->sh_items[i] = (SK_Rect){ tx, ty, tw, tile_h };
    }
    ycur += tile_h * 2 + mgap + clamp_i(sh / 30, 12, 26);

    int sec_lbl_h = clamp_i((sh * 6) / 100, 22, 44);
    int pill_h = (sy + sh - mpad - ycur - sec_lbl_h * 2 - mgap * 2) / 2;
    if (pill_h < 34) pill_h = 34;

    /* Line style row */
    ycur += sec_lbl_h;
    int lw = (s_in_w - mgap * (PZ_LINE_COUNT - 1)) / PZ_LINE_COUNT;
    for (int i = 0; i < PZ_LINE_COUNT; i++) {
        int tx = sx + mpad + i * (lw + mgap);
        int tw = (i == PZ_LINE_COUNT - 1) ? (sx + sw - mpad - tx) : lw;
        l->sh_lines[i] = (SK_Rect){ tx, ycur, tw, pill_h };
    }
    ycur += pill_h + mgap + sec_lbl_h;

    /* Fill style row */
    int fw = (s_in_w - mgap * (PZ_FILL_COUNT - 1)) / PZ_FILL_COUNT;
    for (int i = 0; i < PZ_FILL_COUNT; i++) {
        int tx = sx + mpad + i * (fw + mgap);
        int tw = (i == PZ_FILL_COUNT - 1) ? (sx + sw - mpad - tx) : fw;
        l->sh_fills[i] = (SK_Rect){ tx, ycur, tw, pill_h };
    }

    /* ---- Brush & Tone Floating Popover (anchored above bottom bar) ---- */
    int pw = clamp_i((w * 84) / 100, 420, 1020);
    int ph = clamp_i((h * 34) / 100, 270, 620);
    int px = w - pad - pw;
    int py = tb_y - ph - clamp_i(h / 55, 10, 26);
    if (py < hdr_h + 12) py = (h - ph) / 2;
    l->br_card = (SK_Rect){ px, py, pw, ph };

    int bpad = clamp_i(pw / 24, 14, 34);
    int bgap = clamp_i(pw / 54, 8, 18);
    int bhdr_h = clamp_i((ph * 17) / 100, 44, 92);
    int bdone_w = clamp_i((pw * 22) / 100, 92, 196);
    int bdone_h = clamp_i((bhdr_h * 74) / 100, 34, 68);
    l->br_done = (SK_Rect){ px + pw - bpad - bdone_w, py + (bhdr_h - bdone_h) / 2 + 2,
                            bdone_w, bdone_h };

    int b_in_w = pw - bpad * 2;
    int blbl_h = clamp_i((ph * 7) / 100, 20, 40);
    int brow_h = (py + ph - bpad - (py + bhdr_h) - blbl_h * 3 - bgap * 3) / 3;
    if (brow_h < 36) brow_h = 36;

    int by2 = py + bhdr_h + bgap / 2 + blbl_h;
    int sz_w = (b_in_w - bgap * 3) / 4;
    for (int i = 0; i < 4; i++) {
        int tx = px + bpad + i * (sz_w + bgap);
        int tw = (i == 3) ? (px + pw - bpad - tx) : sz_w;
        l->br_sizes[i] = (SK_Rect){ tx, by2, tw, brow_h };
    }
    by2 += brow_h + bgap + blbl_h;

    int tn_w = (b_in_w - bgap * 3) / 4;
    for (int i = 0; i < 4; i++) {
        int tx = px + bpad + i * (tn_w + bgap);
        int tw = (i == 3) ? (px + pw - bpad - tx) : tn_w;
        l->br_tones[i] = (SK_Rect){ tx, by2, tw, brow_h };
    }
    by2 += brow_h + bgap + blbl_h;

    int bl_w = (b_in_w - bgap * (PZ_LINE_COUNT - 1)) / PZ_LINE_COUNT;
    for (int i = 0; i < PZ_LINE_COUNT; i++) {
        int tx = px + bpad + i * (bl_w + bgap);
        int tw = (i == PZ_LINE_COUNT - 1) ? (px + pw - bpad - tx) : bl_w;
        l->br_lines[i] = (SK_Rect){ tx, by2, tw, brow_h };
    }

    /* ---- Options Modal (Templates, Refresh mode, Export PNG, GC16, sk_quick) ---- */
    int ow = clamp_i((w * 88) / 100, 440, 1120);
    int oh = clamp_i((h * 45) / 100, 360, 820);
    int ox = (w - ow) / 2;
    int oy = (h - oh) / 2;
    l->op_card = (SK_Rect){ ox, oy, ow, oh };

    int opad = clamp_i(ow / 26, 16, 36);
    int ogap = clamp_i(ow / 56, 8, 18);
    int ohdr_h = clamp_i((oh * 14) / 100, 46, 98);
    int odone_w = clamp_i((ow * 22) / 100, 96, 210);
    int odone_h = clamp_i((ohdr_h * 74) / 100, 36, 70);
    l->op_done = (SK_Rect){ ox + ow - opad - odone_w, oy + (ohdr_h - odone_h) / 2 + 2,
                            odone_w, odone_h };

    int o_in_w = ow - opad * 2;
    int olbl_h = clamp_i((oh * 6) / 100, 22, 42);
    int oy2 = oy + ohdr_h + ogap / 2 + olbl_h;
    int bg_h = clamp_i((oh * 20) / 100, 62, 138);
    int bg_w = (o_in_w - ogap * (PZ_BG_COUNT - 1)) / PZ_BG_COUNT;
    for (int i = 0; i < PZ_BG_COUNT; i++) {
        int tx = ox + opad + i * (bg_w + ogap);
        int tw = (i == PZ_BG_COUNT - 1) ? (ox + ow - opad - tx) : bg_w;
        l->op_bgs[i] = (SK_Rect){ tx, oy2, tw, bg_h };
    }
    oy2 += bg_h + ogap + olbl_h;

    int rf_h = clamp_i((oh * 16) / 100, 52, 112);
    int rf_w = (o_in_w - ogap * 2) / 3;
    for (int i = 0; i < 3; i++) {
        int tx = ox + opad + i * (rf_w + ogap);
        int tw = (i == 2) ? (ox + ow - opad - tx) : rf_w;
        l->op_refrs[i] = (SK_Rect){ tx, oy2, tw, rf_h };
    }
    oy2 += rf_h + ogap + clamp_i(oh / 30, 12, 24);

    int act_h = oy + oh - opad - oy2;
    int act_row_h = (act_h - ogap) / 2;
    if (act_row_h < 38) act_row_h = 38;
    if (act_row_h > 92) act_row_h = 92;
    int half_w = (o_in_w - ogap) / 2;
    l->op_export_png = (SK_Rect){ ox + opad, oy2, half_w, act_row_h };
    l->op_clean_gc16 = (SK_Rect){ ox + opad + half_w + ogap, oy2, o_in_w - half_w - ogap, act_row_h };
    l->op_quick = (SK_Rect){ ox + opad, oy2 + act_row_h + ogap, o_in_w, act_row_h };
}

/* ---- Crisp Vector Icons ---- */

static void draw_pen_icon(SK_Canvas *c, int x, int y, int sz, uint8_t col, uint8_t bg) {
    float t = (float)sz * 0.09f;
    if (t < 1.8f) t = 1.8f;
    float x0 = (float)x + sz * 0.18f;
    float y0 = (float)y + sz * 0.80f;
    float x1 = (float)x + sz * 0.78f;
    float y1 = (float)y + sz * 0.20f;
    sk_line_aa(c, x0, y0, x1, y1, t * 2.1f, col);
    sk_line_aa(c, x0 + sz * 0.08f, y0 - sz * 0.08f, x1 - sz * 0.08f, y1 + sz * 0.08f, t * 0.9f, bg);
    sk_fill_triangle(c, (int)x0 - 1, (int)y0 + 1,
                     (int)(x0 + sz * 0.18f), (int)(y0 - sz * 0.02f),
                     (int)(x0 + sz * 0.02f), (int)(y0 - sz * 0.18f), col);
}

static void draw_spray_icon(SK_Canvas *c, int x, int y, int sz, uint8_t col) {
    int dr = clamp_i(sz / 14, 1, 3);
    /* Crisp nozzle tip + cone of spray droplets */
    sk_fill_round_rect(c, x + (sz * 16) / 100, y + (sz * 44) / 100,
                       (sz * 24) / 100, (sz * 40) / 100, 3, col);
    sk_fill_rect(c, x + (sz * 22) / 100, y + (sz * 34) / 100, (sz * 12) / 100, (sz * 10) / 100, col);
    static const int pts[9][2] = {
        { 48, 36 }, { 60, 26 }, { 60, 42 },
        { 72, 18 }, { 74, 34 }, { 72, 50 },
        { 84, 24 }, { 86, 40 }, { 84, 58 }
    };
    for (int i = 0; i < 9; i++) {
        sk_fill_circle(c, x + (sz * pts[i][0]) / 100, y + (sz * pts[i][1]) / 100, dr, col);
    }
}

static void draw_eraser_icon(SK_Canvas *c, int x, int y, int sz, uint8_t col, uint8_t bg) {
    float t = (float)sz * 0.085f;
    if (t < 1.8f) t = 1.8f;
    int rw = (sz * 64) / 100;
    int rh = (sz * 44) / 100;
    int rx = x + (sz - rw) / 2;
    int ry = y + (sz - rh) / 2;
    sk_fill_round_rect(c, rx, ry, rw, rh, 4, bg);
    sk_round_rect_outline(c, rx, ry, rw, rh, 4, (int)t, col);
    sk_fill_rect(c, rx + rw / 2, ry, rw - rw / 2, rh, col);
    sk_line_aa(c, (float)x + sz * 0.14f, (float)y + sz * 0.82f,
               (float)x + sz * 0.86f, (float)y + sz * 0.82f, t, col);
}

static void draw_fill_icon(SK_Canvas *c, int x, int y, int sz, uint8_t col, uint8_t bg) {
    int cx = x + sz / 2;
    int tip_y = y + (sz * 14) / 100;
    int body_cy = y + (sz * 60) / 100;
    int br = (sz * 26) / 100;
    sk_fill_circle(c, cx, body_cy, br, col);
    sk_fill_triangle(c, cx, tip_y, cx - br + 1, body_cy - 1, cx + br - 1, body_cy - 1, col);
    sk_fill_circle(c, cx - br / 3, body_cy + br / 6, clamp_i(br / 4, 2, 5), bg);
}

static void draw_shape_icon(SK_Canvas *c, PZ_ShapeKind shape, int x, int y, int sz,
                            uint8_t col, uint8_t bg) {
    float cx = (float)x + sz * 0.5f;
    float cy = (float)y + sz * 0.5f;
    float t = (float)sz * 0.085f;
    if (t < 1.8f) t = 1.8f;
    int pad = (sz * 15) / 100;

    switch (shape) {
        case PZ_SHAPE_LINE:
            sk_line_aa(c, (float)x + pad, (float)y + sz - pad,
                       (float)x + sz - pad, (float)y + pad, t * 1.15f, col);
            break;
        case PZ_SHAPE_ARROW: {
            float x0 = (float)x + pad;
            float y0 = (float)y + sz - pad;
            float x1 = (float)x + sz - pad;
            float y1 = (float)y + pad;
            sk_line_aa(c, x0, y0, x1, y1, t * 1.1f, col);
            sk_line_aa(c, x1, y1, x1 - sz * 0.28f, y1 + sz * 0.03f, t * 1.05f, col);
            sk_line_aa(c, x1, y1, x1 - sz * 0.03f, y1 + sz * 0.28f, t * 1.05f, col);
            break;
        }
        case PZ_SHAPE_RECT:
            sk_round_rect_outline(c, x + pad, y + pad + sz / 12,
                                  sz - pad * 2, sz - pad * 2 - sz / 6, 2, clamp_i((int)t, 2, 5), col);
            break;
        case PZ_SHAPE_CIRCLE:
            sk_circle_outline(c, (int)cx, (int)cy, (sz * 34) / 100, clamp_i((int)t, 2, 5), col);
            break;
        case PZ_SHAPE_TRIANGLE: {
            float tx = cx, ty = (float)y + pad;
            float lx = (float)x + pad, ly = (float)y + sz - pad;
            float rx = (float)x + sz - pad, ry = ly;
            sk_line_aa(c, tx, ty, rx, ry, t, col);
            sk_line_aa(c, rx, ry, lx, ly, t, col);
            sk_line_aa(c, lx, ly, tx, ty, t, col);
            break;
        }
        case PZ_SHAPE_DIAMOND: {
            float top = (float)y + pad, bot = (float)y + sz - pad;
            float lef = (float)x + pad, rig = (float)x + sz - pad;
            sk_line_aa(c, cx, top, rig, cy, t, col);
            sk_line_aa(c, rig, cy, cx, bot, t, col);
            sk_line_aa(c, cx, bot, lef, cy, t, col);
            sk_line_aa(c, lef, cy, cx, top, t, col);
            break;
        }
        case PZ_SHAPE_CLOUD: {
            /* Clean outline cloud: union of outer disks minus inner disks (zero crossing arcs!) */
            int r1 = (sz * 17) / 100;
            int r2 = (sz * 22) / 100;
            int r3 = (sz * 17) / 100;
            int c1x = (int)(cx - sz * 0.21f), c1y = (int)(cy + sz * 0.08f);
            int c2x = (int)cx,                c2y = (int)(cy - sz * 0.07f);
            int c3x = (int)(cx + sz * 0.21f), c3y = (int)(cy + sz * 0.08f);
            int iw = clamp_i((int)t, 2, 4);
            sk_fill_circle(c, c1x, c1y, r1, col);
            sk_fill_circle(c, c2x, c2y, r2, col);
            sk_fill_circle(c, c3x, c3y, r3, col);
            sk_fill_rect(c, c1x, c1y, c3x - c1x, r1, col);
            sk_fill_circle(c, c1x, c1y, r1 - iw, bg);
            sk_fill_circle(c, c2x, c2y, r2 - iw, bg);
            sk_fill_circle(c, c3x, c3y, r3 - iw, bg);
            sk_fill_rect(c, c1x, c1y, c3x - c1x, r1 - iw, bg);
            break;
        }
        case PZ_SHAPE_STAR: {
            float rad = sz * 0.36f;
            float ir = rad * 0.42f;
            float px[10], py[10];
            for (int i = 0; i < 10; i++) {
                float a = -1.5707963f + (float)i * 0.62831853f;
                float rr = (i % 2 == 0) ? rad : ir;
                px[i] = cx + cosf(a) * rr;
                py[i] = cy + sinf(a) * rr;
            }
            for (int i = 0; i < 10; i++) {
                int j = (i + 1) % 10;
                sk_line_aa(c, px[i], py[i], px[j], py[j], t * 0.9f, col);
            }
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
    sk_round_rect_outline(c, x, y, sz, sz, 4, 2, col);
    if (bg == PZ_BG_GRID) {
        for (int g = 1; g <= 2; g++) {
            sk_fill_rect(c, x + (sz * g) / 3, y + 2, 1, sz - 4, col);
            sk_fill_rect(c, x + 2, y + (sz * g) / 3, sz - 4, 1, col);
        }
    } else if (bg == PZ_BG_DOTS) {
        int r = clamp_i(sz / 16, 1, 2);
        for (int gy = 1; gy <= 3; gy++) {
            for (int gx = 1; gx <= 3; gx++) {
                sk_fill_circle(c, x + (sz * gx) / 4, y + (sz * gy) / 4, r, col);
            }
        }
    } else if (bg == PZ_BG_LINES) {
        for (int gy = 1; gy <= 3; gy++) {
            sk_fill_rect(c, x + 4, y + (sz * gy) / 4, sz - 8, 1, col);
        }
    }
}

static void draw_chevron_down(SK_Canvas *c, int cx, int cy, int sz, uint8_t col) {
    int hw = sz / 2;
    int hh = sz / 3;
    sk_fill_triangle(c, cx - hw, cy - hh / 2, cx + hw, cy - hh / 2, cx, cy + hh, col);
}

static void draw_line_sample(SK_Canvas *c, PZ_LineStyle ls, int x0, int x1, int cy, int r, uint8_t col) {
    if (ls == PZ_LINE_SOLID) {
        sk_line_aa(c, (float)x0, (float)cy, (float)x1, (float)cy, (float)r, col);
    } else if (ls == PZ_LINE_DASHED) {
        int step = r * 5 + 8;
        int dash = r * 3 + 4;
        for (int x = x0; x < x1; x += step) {
            int xe = x + dash;
            if (xe > x1) xe = x1;
            sk_line_aa(c, (float)x, (float)cy, (float)xe, (float)cy, (float)r, col);
        }
    } else {
        int step = r * 3 + 4;
        for (int x = x0 + r; x <= x1 - r; x += step) {
            sk_fill_circle(c, x, cy, clamp_i(r / 2 + 1, 2, 4), col);
        }
    }
}

static void draw_fill_sample(SK_Canvas *c, PZ_FillStyle fs, int x, int y, int sz, uint8_t col) {
    sk_round_rect_outline(c, x, y, sz, sz, 3, 2, col);
    if (fs == PZ_FILL_SOLID) {
        sk_fill_rect(c, x + 3, y + 3, sz - 6, sz - 6, col);
    } else if (fs == PZ_FILL_HATCH) {
        sk_fill_hatch(c, x + 3, y + 3, sz - 6, sz - 6, clamp_i(sz / 4, 5, 8), col);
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
    snprintf(ui->status, sizeof(ui->status), "%s", msg ? msg : "");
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

/* ---- Rendering ---- */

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
    int font_px = clamp_i((l->btn_gal.h * 35) / 100, 13, 28);
    int icon_sz = clamp_i((l->btn_gal.h * 54) / 100, 18, 44);

    sk_fill_rect(c, 0, 0, l->w, l->hdr_h, 0xF2);
    sk_fill_rect(c, 0, l->hdr_h - 2, l->w, 2, 0x1A);

    draw_btn(c, l->btn_gal, false, true, rad);
    sk_text_draw_aligned(c, l->btn_gal.x, l->btn_gal.y, l->btn_gal.w, l->btn_gal.h,
                         "GAL.", font_px, true, 0x11, SK_ALIGN_CENTER);

    draw_btn(c, l->btn_new, false, true, rad);
    sk_draw_icon(c, SK_ICON_PLUS,
                 l->btn_new.x + (l->btn_new.w - icon_sz) / 2,
                 l->btn_new.y + (l->btn_new.h - icon_sz) / 2,
                 icon_sz, 0x11);

    bool can_u = pz_canvas_can_undo(pc);
    draw_btn(c, l->btn_undo, false, can_u, rad);
    draw_undo_redo_arrow(c, false,
                         l->btn_undo.x + (l->btn_undo.w - icon_sz) / 2,
                         l->btn_undo.y + (l->btn_undo.h - icon_sz) / 2,
                         icon_sz, can_u ? 0x11 : 0xB4);

    bool can_r = pz_canvas_can_redo(pc);
    draw_btn(c, l->btn_redo, false, can_r, rad);
    draw_undo_redo_arrow(c, true,
                         l->btn_redo.x + (l->btn_redo.w - icon_sz) / 2,
                         l->btn_redo.y + (l->btn_redo.h - icon_sz) / 2,
                         icon_sz, can_r ? 0x11 : 0xB4);

    draw_btn(c, l->btn_clear, false, true, rad);
    draw_trash_icon(c,
                    l->btn_clear.x + (l->btn_clear.w - icon_sz) / 2,
                    l->btn_clear.y + (l->btn_clear.h - icon_sz) / 2,
                    icon_sz, 0x11);

    draw_btn(c, l->btn_opts, ui->modal == PZ_MODAL_OPTIONS, true, rad);
    sk_text_draw_aligned(c, l->btn_opts.x, l->btn_opts.y, l->btn_opts.w, l->btn_opts.h,
                         "OPC.", font_px, true,
                         (ui->modal == PZ_MODAL_OPTIONS) ? 0xFF : 0x11, SK_ALIGN_CENTER);

    draw_btn(c, l->btn_gear, false, true, rad);
    sk_draw_icon(c, SK_ICON_GEAR,
                 l->btn_gear.x + (l->btn_gear.w - icon_sz) / 2,
                 l->btn_gear.y + (l->btn_gear.h - icon_sz) / 2,
                 icon_sz, 0x11);

    draw_btn(c, l->btn_exit, true, true, rad);
    sk_text_draw_aligned(c, l->btn_exit.x, l->btn_exit.y, l->btn_exit.w, l->btn_exit.h,
                         "SALIR", font_px, true, 0xFF, SK_ALIGN_CENTER);
}

void pz_ui_render_status(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc,
                         const PZ_Settings *st) {
    const PZ_Layout *l = &ui->layout;
    SK_Rect sr = l->status_rect;
    int px = clamp_i((sr.h * 56) / 100, 11, 22);
    sk_fill_rect(c, sr.x, sr.y, sr.w, sr.h, 0xFA);

    char label[40];
    pz_io_doc_label(ui->current_doc, label, sizeof(label));
    char left[160];
    if (ui->status[0]) {
        snprintf(left, sizeof(left), "%s · %s", label, ui->status);
    } else if (pc->tool == PZ_TOOL_SHAPE) {
        snprintf(left, sizeof(left), "%s · %s · %s · %s",
                 label, pz_shape_name(pc->shape_kind),
                 pz_line_style_name(pc->line_style),
                 pz_shape_is_closed(pc->shape_kind) ? pz_fill_style_name(pc->fill_style) : "Trazo");
    } else {
        snprintf(left, sizeof(left), "%s · %s · %s",
                 label, pz_tool_name(pc->tool), pz_tone_name(pc->tone_idx));
    }
    sk_text_draw_aligned(c, l->pad, sr.y, (sr.w * 72) / 100, sr.h,
                         left, px, false, 0x44, SK_ALIGN_LEFT);

    char right[64];
    snprintf(right, sizeof(right), "%s · %s", pz_bg_name(pc->bg), refresh_short_label(st->refresh_mode));
    sk_text_draw_aligned(c, sr.x, sr.y, sr.w - l->pad, sr.h,
                         right, px, false, 0x66, SK_ALIGN_RIGHT);
}

static void render_simple_tool_btn(SK_Canvas *c, SK_Rect r, bool active, int rad,
                                   int icon_sz, int lbl_px, const char *lbl,
                                   int kind, const PZ_Canvas *pc) {
    uint8_t bg = active ? 0x1A : 0xFF;
    uint8_t fg = active ? 0xFF : 0x11;
    sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, bg);
    if (!active) sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, 2, 0x1A);

    int ix = r.x + (r.w - icon_sz) / 2;
    int iy = r.y + clamp_i((r.h * 9) / 100, 3, 10);
    if (kind == 0) draw_pen_icon(c, ix, iy, icon_sz, fg, bg);
    else if (kind == 1) draw_spray_icon(c, ix, iy, icon_sz, fg);
    else if (kind == 2) draw_eraser_icon(c, ix, iy, icon_sz, fg, bg);
    else if (kind == 3) draw_fill_icon(c, ix, iy, icon_sz, fg, bg);
    else draw_shape_icon(c, pc->shape_kind, ix, iy, icon_sz, fg, bg);

    int ty = iy + icon_sz;
    sk_text_draw_aligned(c, r.x, ty, r.w, (r.y + r.h) - ty,
                         lbl, lbl_px, active, fg, SK_ALIGN_CENTER);
}

void pz_ui_render_toolbar(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc,
                          const PZ_Settings *st) {
    (void)st;
    const PZ_Layout *l = &ui->layout;
    SK_Rect tb = l->tb_rect;
    sk_fill_rect(c, tb.x, tb.y, tb.w, tb.h, 0xF2);
    sk_fill_rect(c, tb.x, tb.y, tb.w, 2, 0x1A);

    int rad = clamp_i(l->btn_pen.h / 6, 8, 16);
    int icon_sz = clamp_i((l->btn_pen.h * 46) / 100, 20, 48);
    int lbl_px = clamp_i((l->btn_pen.h * 25) / 100, 11, 24);
    int chev = clamp_i((l->btn_shapes.h * 18) / 100, 8, 18);

    render_simple_tool_btn(c, l->btn_pen,    pc->tool == PZ_TOOL_PEN,    rad, icon_sz, lbl_px, "Pluma",  0, pc);
    render_simple_tool_btn(c, l->btn_spray,  pc->tool == PZ_TOOL_SPRAY,  rad, icon_sz, lbl_px, "Aeróg.", 1, pc);
    render_simple_tool_btn(c, l->btn_eraser, pc->tool == PZ_TOOL_ERASER, rad, icon_sz, lbl_px, "Borr.",  2, pc);
    render_simple_tool_btn(c, l->btn_fill,   pc->tool == PZ_TOOL_FILL,   rad, icon_sz, lbl_px, "Rell.",  3, pc);

    /* Shapes Picker Button: shows current shape icon + label + dropdown chevron */
    bool sh_act = (pc->tool == PZ_TOOL_SHAPE || ui->modal == PZ_MODAL_SHAPES);
    SK_Rect sr = l->btn_shapes;
    uint8_t sbg = sh_act ? 0x1A : 0xFF;
    uint8_t sfg = sh_act ? 0xFF : 0x11;
    sk_fill_round_rect(c, sr.x, sr.y, sr.w, sr.h, rad, sbg);
    if (!sh_act) sk_round_rect_outline(c, sr.x, sr.y, sr.w, sr.h, rad, 2, 0x1A);

    int six = sr.x + clamp_i(sr.w / 10, 8, 22);
    int siy = sr.y + (sr.h - icon_sz) / 2;
    draw_shape_icon(c, pc->shape_kind, six, siy, icon_sz, sfg, sbg);
    int stx = six + icon_sz + 4;
    int stw = (sr.x + sr.w) - stx - chev - clamp_i(sr.w / 12, 8, 18);
    sk_text_draw_aligned(c, stx, sr.y, stw, sr.h,
                         pz_shape_name(pc->shape_kind), clamp_i(lbl_px + 2, 12, 24),
                         sh_act, sfg, SK_ALIGN_CENTER);
    draw_chevron_down(c, sr.x + sr.w - chev / 2 - clamp_i(sr.w / 14, 8, 16),
                      sr.y + sr.h / 2, chev, sfg);

    /* Combined Brush/Tone Picker Button: thickness dot/ring + tone swatch + chevron */
    bool br_act = (ui->modal == PZ_MODAL_BRUSH);
    SK_Rect br = l->btn_brush;
    uint8_t bbg = br_act ? 0x1A : 0xFF;
    uint8_t bfg = br_act ? 0xFF : 0x11;
    sk_fill_round_rect(c, br.x, br.y, br.w, br.h, rad, bbg);
    if (!br_act) sk_round_rect_outline(c, br.x, br.y, br.w, br.h, rad, 2, 0x1A);

    /* Left half: thickness preview dot or hollow eraser ring */
    int max_dr = clamp_i((br.h * 24) / 100, 6, 20);
    int dot_r = clamp_i((max_dr * (pc->brush_idx + 1)) / 4, 2, max_dr);
    int dcx = br.x + (br.w * 24) / 100;
    int dcy = br.y + br.h / 2;
    if (pc->tool == PZ_TOOL_ERASER) {
        sk_circle_outline(c, dcx, dcy, clamp_i(dot_r + 2, 4, max_dr), 2, bfg);
    } else {
        sk_fill_circle(c, dcx, dcy, dot_r, bfg);
    }
    /* Middle: tone swatch rounded square */
    int sw_sz = clamp_i((br.h * 44) / 100, 18, 42);
    int sw_x = br.x + (br.w * 54) / 100 - sw_sz / 2;
    int sw_y = br.y + (br.h - sw_sz) / 2;
    uint8_t tv = pz_tone_value(pc->tone_idx);
    sk_fill_round_rect(c, sw_x, sw_y, sw_sz, sw_sz, 5, tv);
    sk_round_rect_outline(c, sw_x, sw_y, sw_sz, sw_sz, 5, 2, br_act ? 0xFF : 0x44);

    draw_chevron_down(c, br.x + br.w - chev / 2 - clamp_i(br.w / 14, 8, 16),
                      br.y + br.h / 2, chev, bfg);
}

static void render_draw_screen(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc,
                               const PZ_Settings *st, const PZ_ShapePreview *pv) {
    const PZ_Layout *l = &ui->layout;
    sk_clear(c, 0xFA);

    pz_ui_render_topbar(c, ui, pc);
    pz_ui_render_status(c, ui, pc, st);

    SK_Rect cr = l->canvas_rect;
    pz_canvas_composite_rect(pc, pv, c->curr, c->w, c->h, c->w,
                             cr.x, cr.y, (SK_Rect){ 0, 0, pc->w, pc->h });
    sk_rect_outline(c, cr.x - 2, cr.y - 2, cr.w + 4, cr.h + 4, 2, 0x1A);

    pz_ui_render_toolbar(c, ui, pc, st);
}

static void render_gallery_screen(SK_Canvas *c, const PZ_UI *ui) {
    const PZ_Layout *l = &ui->layout;
    int rad = clamp_i(l->gal_back_btn.h / 5, 6, 14);
    int font_px = clamp_i((l->gal_back_btn.h * 34) / 100, 13, 28);
    int icon_sz = clamp_i((l->gal_gear_btn.h * 52) / 100, 18, 44);

    sk_clear(c, 0xF5);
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
                         gtitle, clamp_i((l->hdr_h * 36) / 100, 16, 36), true, 0x11, SK_ALIGN_CENTER);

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

            sk_fill_rect(c, tx, ty, tw, th, 0xEC);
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

            int cap_y = ty + th + clamp_i(ip / 2, 4, 10);
            int cap_h = l->gal_open_btns[i].y - cap_y - 4;
            char cap[80];
            snprintf(cap, sizeof(cap), "%s%s · %s",
                     d->label, is_cur ? " *" : "", pz_bg_name(d->bg));
            sk_text_draw_aligned(c, tx, cap_y, tw, cap_h,
                                 cap, clamp_i(sc(21, 1072, l->w), 12, 26),
                                 is_cur, 0x11, SK_ALIGN_LEFT);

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

static void draw_modal_frame(SK_Canvas *c, SK_Rect m, const char *title, SK_Rect done_btn,
                             const char *done_lbl, int sw) {
    sk_fill_round_rect(c, m.x + 6, m.y + 8, m.w, m.h, 20, 0x66);
    sk_fill_round_rect(c, m.x, m.y, m.w, m.h, 20, 0xFF);
    sk_round_rect_outline(c, m.x, m.y, m.w, m.h, 20, 3, 0x11);

    int mpad = clamp_i(sw / 28, 14, 34);
    int hdr_h = (done_btn.y - m.y) * 2 + done_btn.h;
    sk_fill_rect(c, m.x + 12, m.y + hdr_h, m.w - 24, 1, 0xCC);
    sk_text_draw_aligned(c, m.x + mpad, m.y, done_btn.x - m.x - mpad - 8, hdr_h,
                         title, clamp_i(sc(30, 1072, sw), 16, 42), true, 0x11, SK_ALIGN_LEFT);

    int rad = clamp_i(done_btn.h / 5, 6, 14);
    draw_btn(c, done_btn, true, true, rad);
    sk_text_draw_aligned(c, done_btn.x, done_btn.y, done_btn.w, done_btn.h,
                         done_lbl, clamp_i((done_btn.h * 38) / 100, 12, 24),
                         true, 0xFF, SK_ALIGN_CENTER);
}

static void render_shapes_modal(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc) {
    const PZ_Layout *l = &ui->layout;
    sk_fill_dots(c, 0, 0, l->w, l->h, 6, 2, 0x88);
    draw_modal_frame(c, l->sh_card, "Formas y estilo", l->sh_done, "LISTO", l->w);

    int mpad = clamp_i(l->sh_card.w / 28, 14, 34);
    int rad = clamp_i(l->sh_items[0].h / 7, 8, 14);
    int isz = clamp_i((l->sh_items[0].h * 52) / 100, 24, 62);
    int lpx = clamp_i((l->sh_items[0].h * 21) / 100, 11, 22);

    /* 4 x 2 shapes grid */
    for (int i = 0; i < PZ_SHAPE_COUNT; i++) {
        SK_Rect r = l->sh_items[i];
        bool act = (pc->shape_kind == (PZ_ShapeKind)i);
        uint8_t bg = act ? 0x1A : 0xF8;
        uint8_t fg = act ? 0xFF : 0x11;
        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, bg);
        sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, act ? 3 : 2, act ? 0x11 : 0x77);
        draw_shape_icon(c, (PZ_ShapeKind)i, r.x + (r.w - isz) / 2,
                        r.y + clamp_i(r.h / 10, 4, 14), isz, fg, bg);
        int ty = r.y + clamp_i(r.h / 10, 4, 14) + isz;
        sk_text_draw_aligned(c, r.x, ty, r.w, (r.y + r.h) - ty,
                             pz_shape_name((PZ_ShapeKind)i), lpx, act, fg, SK_ALIGN_CENTER);
    }

    int sec_px = clamp_i(sc(21, 1072, l->w), 12, 26);
    int pr_rad = clamp_i(l->sh_lines[0].h / 6, 6, 12);
    int p_px = clamp_i((l->sh_lines[0].h * 34) / 100, 12, 24);

    /* Line style section */
    int sec1_y = l->sh_lines[0].y - clamp_i((l->sh_card.h * 6) / 100, 22, 44);
    sk_text_draw_aligned(c, l->sh_card.x + mpad, sec1_y, l->sh_card.w - mpad * 2,
                         l->sh_lines[0].y - sec1_y, "Tipo de línea", sec_px, true, 0x33, SK_ALIGN_LEFT);
    for (int i = 0; i < PZ_LINE_COUNT; i++) {
        SK_Rect r = l->sh_lines[i];
        bool act = (pc->line_style == (PZ_LineStyle)i);
        uint8_t bg = act ? 0x1A : 0xFF;
        uint8_t fg = act ? 0xFF : 0x11;
        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, pr_rad, bg);
        if (!act) sk_round_rect_outline(c, r.x, r.y, r.w, r.h, pr_rad, 2, 0x55);
        int lx0 = r.x + clamp_i(r.w / 10, 8, 22);
        int lx1 = lx0 + clamp_i((r.w * 28) / 100, 28, 72);
        draw_line_sample(c, (PZ_LineStyle)i, lx0, lx1, r.y + r.h / 2, clamp_i(r.h / 14, 2, 4), fg);
        sk_text_draw_aligned(c, lx1 + 6, r.y, (r.x + r.w) - (lx1 + 10), r.h,
                             pz_line_style_name((PZ_LineStyle)i), p_px, act, fg, SK_ALIGN_CENTER);
    }

    /* Fill style section */
    int sec2_y = l->sh_fills[0].y - clamp_i((l->sh_card.h * 6) / 100, 22, 44);
    bool closed = pz_shape_is_closed(pc->shape_kind);
    sk_text_draw_aligned(c, l->sh_card.x + mpad, sec2_y, l->sh_card.w - mpad * 2,
                         l->sh_fills[0].y - sec2_y,
                         closed ? "Tipo de relleno" : "Tipo de relleno (solo formas cerradas)",
                         sec_px, true, closed ? 0x33 : 0x88, SK_ALIGN_LEFT);
    for (int i = 0; i < PZ_FILL_COUNT; i++) {
        SK_Rect r = l->sh_fills[i];
        bool act = (pc->fill_style == (PZ_FillStyle)i);
        uint8_t bg = act ? (closed ? 0x1A : 0x88) : 0xFF;
        uint8_t fg = act ? 0xFF : (closed ? 0x11 : 0x99);
        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, pr_rad, bg);
        if (!act) sk_round_rect_outline(c, r.x, r.y, r.w, r.h, pr_rad, 2, closed ? 0x55 : 0xBB);
        int fs_sz = clamp_i((r.h * 50) / 100, 18, 42);
        int fx = r.x + clamp_i(r.w / 10, 8, 22);
        draw_fill_sample(c, (PZ_FillStyle)i, fx, r.y + (r.h - fs_sz) / 2, fs_sz, fg);
        sk_text_draw_aligned(c, fx + fs_sz + 4, r.y, (r.x + r.w) - (fx + fs_sz + 8), r.h,
                             pz_fill_style_name((PZ_FillStyle)i), p_px, act, fg, SK_ALIGN_CENTER);
    }
}

static void render_brush_modal(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc) {
    const PZ_Layout *l = &ui->layout;
    sk_fill_dots(c, 0, 0, l->w, l->h, 6, 2, 0x88);
    const char *title = (pc->tool == PZ_TOOL_ERASER) ? "Tamaño de borrador"
                      : (pc->tool == PZ_TOOL_SPRAY)  ? "Aerógrafo y tono"
                                                     : "Trazo y tono";
    draw_modal_frame(c, l->br_card, title, l->br_done, "LISTO", l->w);

    int bpad = clamp_i(l->br_card.w / 24, 14, 34);
    int sec_px = clamp_i(sc(21, 1072, l->w), 12, 26);
    int rad = clamp_i(l->br_sizes[0].h / 6, 6, 12);
    int p_px = clamp_i((l->br_sizes[0].h * 26) / 100, 11, 22);

    /* Brush size row */
    int s1y = l->br_sizes[0].y - clamp_i((l->br_card.h * 7) / 100, 20, 40);
    sk_text_draw_aligned(c, l->br_card.x + bpad, s1y, l->br_card.w - bpad * 2,
                         l->br_sizes[0].y - s1y, "Grosor", sec_px, true, 0x33, SK_ALIGN_LEFT);
    bool is_eraser = (pc->tool == PZ_TOOL_ERASER);
    for (int i = 0; i < 4; i++) {
        SK_Rect r = l->br_sizes[i];
        bool act = (pc->brush_idx == (uint8_t)i);
        uint8_t bg = act ? 0x1A : 0xFF;
        uint8_t fg = act ? 0xFF : 0x11;
        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, bg);
        if (!act) sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, 2, 0x55);

        int max_dr = clamp_i((r.h * 24) / 100, 5, 18);
        int dot_r = clamp_i((max_dr * (i + 1)) / 4, 2, max_dr);
        int cy = r.y + (r.h * 38) / 100;
        if (is_eraser) {
            sk_circle_outline(c, r.x + r.w / 2, cy, clamp_i(dot_r + 2, 4, max_dr), 2, fg);
        } else {
            sk_fill_circle(c, r.x + r.w / 2, cy, dot_r, fg);
        }
        sk_text_draw_aligned(c, r.x, r.y + (r.h * 58) / 100, r.w, (r.h * 38) / 100,
                             pz_brush_name((uint8_t)i), p_px, act, fg, SK_ALIGN_CENTER);
    }

    /* Tone row */
    int s2y = l->br_tones[0].y - clamp_i((l->br_card.h * 7) / 100, 20, 40);
    sk_text_draw_aligned(c, l->br_card.x + bpad, s2y, l->br_card.w - bpad * 2,
                         l->br_tones[0].y - s2y, "Tono de tinta", sec_px, true, 0x33, SK_ALIGN_LEFT);
    for (int i = 0; i < 4; i++) {
        SK_Rect r = l->br_tones[i];
        bool act = (pc->tone_idx == (uint8_t)i);
        uint8_t tv = pz_tone_value((uint8_t)i);
        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, 0xFF);
        sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, act ? 4 : 2, act ? 0x11 : 0x77);
        int sw_h = (r.h * 46) / 100;
        int sp = clamp_i(r.w / 14, 6, 14);
        sk_fill_round_rect(c, r.x + sp, r.y + 6, r.w - sp * 2, sw_h, 5, tv);
        if (tv >= 0x80) {
            sk_round_rect_outline(c, r.x + sp, r.y + 6, r.w - sp * 2, sw_h, 5, 1, 0x55);
        }
        if (act) {
            sk_fill_circle(c, r.x + r.w / 2, r.y + 6 + sw_h / 2,
                           clamp_i(sw_h / 5, 3, 7), (tv <= 0x60) ? 0xFF : 0x11);
        }
        sk_text_draw_aligned(c, r.x, r.y + 6 + sw_h, r.w, r.h - (6 + sw_h),
                             pz_tone_name((uint8_t)i), p_px, act, 0x11, SK_ALIGN_CENTER);
    }

    /* Quick line style selector */
    int s3y = l->br_lines[0].y - clamp_i((l->br_card.h * 7) / 100, 20, 40);
    sk_text_draw_aligned(c, l->br_card.x + bpad, s3y, l->br_card.w - bpad * 2,
                         l->br_lines[0].y - s3y, "Tipo de línea (formas)", sec_px, true, 0x33, SK_ALIGN_LEFT);
    for (int i = 0; i < PZ_LINE_COUNT; i++) {
        SK_Rect r = l->br_lines[i];
        bool act = (pc->line_style == (PZ_LineStyle)i);
        uint8_t bg = act ? 0x1A : 0xFF;
        uint8_t fg = act ? 0xFF : 0x11;
        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, bg);
        if (!act) sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, 2, 0x55);
        int lx0 = r.x + clamp_i(r.w / 10, 8, 22);
        int lx1 = lx0 + clamp_i((r.w * 28) / 100, 28, 70);
        draw_line_sample(c, (PZ_LineStyle)i, lx0, lx1, r.y + r.h / 2, clamp_i(r.h / 16, 2, 4), fg);
        sk_text_draw_aligned(c, lx1 + 6, r.y, (r.x + r.w) - (lx1 + 10), r.h,
                             pz_line_style_name((PZ_LineStyle)i),
                             clamp_i((r.h * 32) / 100, 11, 22), act, fg, SK_ALIGN_CENTER);
    }
}

static void render_options_modal(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc,
                                 const PZ_Settings *st) {
    const PZ_Layout *l = &ui->layout;
    sk_fill_dots(c, 0, 0, l->w, l->h, 6, 2, 0x88);
    draw_modal_frame(c, l->op_card, "Opciones de pizarra", l->op_done, "CERRAR", l->w);

    int opad = clamp_i(l->op_card.w / 26, 16, 36);
    int sec_px = clamp_i(sc(21, 1072, l->w), 12, 26);
    int rad = clamp_i(l->op_refrs[0].h / 6, 8, 14);
    int p_px = clamp_i(sc(21, 1072, l->w), 11, 24);

    /* Background templates */
    int s1y = l->op_bgs[0].y - clamp_i((l->op_card.h * 6) / 100, 22, 42);
    sk_text_draw_aligned(c, l->op_card.x + opad, s1y, l->op_card.w - opad * 2,
                         l->op_bgs[0].y - s1y, "Plantilla de fondo (no destructiva)",
                         sec_px, true, 0x33, SK_ALIGN_LEFT);
    for (int i = 0; i < PZ_BG_COUNT; i++) {
        SK_Rect r = l->op_bgs[i];
        bool act = (pc->bg == (PZ_BgTemplate)i);
        uint8_t bg = act ? 0x1A : 0xFF;
        uint8_t fg = act ? 0xFF : 0x11;
        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, bg);
        sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, act ? 3 : 2, act ? 0x11 : 0x66);
        int mi = clamp_i((r.h * 46) / 100, 22, 54);
        draw_bg_mini_icon(c, (PZ_BgTemplate)i, r.x + (r.w - mi) / 2,
                          r.y + clamp_i(r.h / 10, 6, 14), mi, fg);
        int ty = r.y + clamp_i(r.h / 10, 6, 14) + mi;
        sk_text_draw_aligned(c, r.x, ty, r.w, (r.y + r.h) - ty,
                             pz_bg_name((PZ_BgTemplate)i), p_px, act, fg, SK_ALIGN_CENTER);
    }

    /* Refresh modes */
    int s2y = l->op_refrs[0].y - clamp_i((l->op_card.h * 6) / 100, 22, 42);
    sk_text_draw_aligned(c, l->op_card.x + opad, s2y, l->op_card.w - opad * 2,
                         l->op_refrs[0].y - s2y, "Estilo de refresco e-ink",
                         sec_px, true, 0x33, SK_ALIGN_LEFT);
    static const char *const rf_titles[3] = { "Híbrido", "DU (B/N)", "GL16" };
    static const char *const rf_subs[3] = { "Rápido + pulido", "Máxima velocidad", "16 grises papel" };
    for (int i = 0; i < 3; i++) {
        SK_Rect r = l->op_refrs[i];
        bool act = (st->refresh_mode == (uint8_t)i);
        uint8_t bg = act ? 0x1A : 0xFF;
        uint8_t fg = act ? 0xFF : 0x11;
        sk_fill_round_rect(c, r.x, r.y, r.w, r.h, rad, bg);
        if (!act) sk_round_rect_outline(c, r.x, r.y, r.w, r.h, rad, 2, 0x55);
        sk_text_draw_aligned(c, r.x, r.y + (r.h * 14) / 100, r.w, (r.h * 40) / 100,
                             rf_titles[i], clamp_i(sc(22, 1072, l->w), 12, 26), true, fg, SK_ALIGN_CENTER);
        sk_text_draw_aligned(c, r.x, r.y + (r.h * 52) / 100, r.w, (r.h * 34) / 100,
                             rf_subs[i], clamp_i(sc(16, 1072, l->w), 10, 20), false,
                             act ? 0xDD : 0x66, SK_ALIGN_CENTER);
    }

    /* Utility actions */
    int ab_px = clamp_i((l->op_export_png.h * 34) / 100, 12, 24);
    int ab_rad = clamp_i(l->op_export_png.h / 5, 6, 14);
    draw_btn(c, l->op_export_png, true, true, ab_rad);
    sk_text_draw_aligned(c, l->op_export_png.x, l->op_export_png.y,
                         l->op_export_png.w, l->op_export_png.h,
                         "EXPORTAR PNG", ab_px, true, 0xFF, SK_ALIGN_CENTER);

    draw_btn(c, l->op_clean_gc16, false, true, ab_rad);
    sk_text_draw_aligned(c, l->op_clean_gc16.x, l->op_clean_gc16.y,
                         l->op_clean_gc16.w, l->op_clean_gc16.h,
                         "LIMPIAR GC16", ab_px, true, 0x11, SK_ALIGN_CENTER);

    draw_btn(c, l->op_quick, false, true, ab_rad);
    sk_text_draw_aligned(c, l->op_quick.x, l->op_quick.y,
                         l->op_quick.w, l->op_quick.h,
                         "CONFIG. RÁPIDA KINDLE (LUZ · MODO OSCURO · AVIÓN)",
                         clamp_i(ab_px - 2, 11, 22), true, 0x11, SK_ALIGN_CENTER);
}

static void render_confirm_modal(SK_Canvas *c, const PZ_UI *ui) {
    const PZ_Layout *l = &ui->layout;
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

    if (ui->modal == PZ_MODAL_CLEAR || ui->modal == PZ_MODAL_DELETE) {
        render_confirm_modal(c, ui);
    } else if (ui->modal == PZ_MODAL_SHAPES) {
        render_shapes_modal(c, ui, pc);
    } else if (ui->modal == PZ_MODAL_BRUSH) {
        render_brush_modal(c, ui, pc);
    } else if (ui->modal == PZ_MODAL_OPTIONS) {
        render_options_modal(c, ui, pc, st);
    }
}

/* ---- Input Handling ---- */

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

        /* Confirm Modals */
        if (ui->modal == PZ_MODAL_CLEAR || ui->modal == PZ_MODAL_DELETE) {
            if (tap_in(t, l->modal_cancel) || !pt_in(t->x, t->y, l->modal_card)) {
                ui->modal = PZ_MODAL_NONE;
                return PZ_ACT_REDRAW_FULL;
            }
            if (tap_in(t, l->modal_confirm)) {
                if (ui->modal == PZ_MODAL_CLEAR) {
                    ui->modal = PZ_MODAL_NONE;
                    return PZ_ACT_CLEAR_CONFIRMED;
                }
                int idx = ui->pending_del_idx;
                ui->modal = PZ_MODAL_NONE;
                ui->pending_del_idx = -1;
                if (out_doc_idx) *out_doc_idx = idx;
                return PZ_ACT_DELETE_DOC;
            }
            return PZ_ACT_NONE;
        }

        /* Shapes Picker Modal */
        if (ui->modal == PZ_MODAL_SHAPES) {
            if (tap_in(t, l->sh_done) || !pt_in(t->x, t->y, l->sh_card)) {
                ui->modal = PZ_MODAL_NONE;
                return PZ_ACT_REDRAW_FULL;
            }
            for (int k = 0; k < PZ_SHAPE_COUNT; k++) {
                if (tap_in(t, l->sh_items[k])) {
                    pc->shape_kind = (PZ_ShapeKind)k;
                    pc->tool = PZ_TOOL_SHAPE;
                    st->shape_kind = (uint8_t)k;
                    pz_ui_set_status(ui, "");
                    return PZ_ACT_STYLE_CHANGED;
                }
            }
            for (int k = 0; k < PZ_LINE_COUNT; k++) {
                if (tap_in(t, l->sh_lines[k])) {
                    pc->line_style = (PZ_LineStyle)k;
                    pc->tool = PZ_TOOL_SHAPE;
                    st->line_style = (uint8_t)k;
                    return PZ_ACT_STYLE_CHANGED;
                }
            }
            for (int k = 0; k < PZ_FILL_COUNT; k++) {
                if (tap_in(t, l->sh_fills[k])) {
                    pc->fill_style = (PZ_FillStyle)k;
                    pc->tool = PZ_TOOL_SHAPE;
                    st->fill_style = (uint8_t)k;
                    return PZ_ACT_STYLE_CHANGED;
                }
            }
            return PZ_ACT_NONE;
        }

        /* Brush / Tone Popover */
        if (ui->modal == PZ_MODAL_BRUSH) {
            if (tap_in(t, l->br_done) || !pt_in(t->x, t->y, l->br_card)) {
                ui->modal = PZ_MODAL_NONE;
                return PZ_ACT_REDRAW_FULL;
            }
            for (int k = 0; k < 4; k++) {
                if (tap_in(t, l->br_sizes[k])) {
                    pc->brush_idx = (uint8_t)k;
                    st->brush_idx = (uint8_t)k;
                    return PZ_ACT_STYLE_CHANGED;
                }
            }
            for (int k = 0; k < 4; k++) {
                if (tap_in(t, l->br_tones[k])) {
                    pc->tone_idx = (uint8_t)k;
                    st->tone_idx = (uint8_t)k;
                    return PZ_ACT_STYLE_CHANGED;
                }
            }
            for (int k = 0; k < PZ_LINE_COUNT; k++) {
                if (tap_in(t, l->br_lines[k])) {
                    pc->line_style = (PZ_LineStyle)k;
                    st->line_style = (uint8_t)k;
                    return PZ_ACT_STYLE_CHANGED;
                }
            }
            return PZ_ACT_NONE;
        }

        /* Options Modal */
        if (ui->modal == PZ_MODAL_OPTIONS) {
            if (tap_in(t, l->op_done) || !pt_in(t->x, t->y, l->op_card)) {
                ui->modal = PZ_MODAL_NONE;
                return PZ_ACT_REDRAW_FULL;
            }
            for (int k = 0; k < PZ_BG_COUNT; k++) {
                if (tap_in(t, l->op_bgs[k])) {
                    pc->bg = (PZ_BgTemplate)k;
                    st->default_bg = (uint8_t)k;
                    char msg[64];
                    snprintf(msg, sizeof(msg), "Plantilla: %s", pz_bg_name(pc->bg));
                    pz_ui_set_status(ui, msg);
                    return PZ_ACT_BG_CHANGED;
                }
            }
            for (int k = 0; k < 3; k++) {
                if (tap_in(t, l->op_refrs[k])) {
                    st->refresh_mode = (uint8_t)k;
                    char msg[64];
                    snprintf(msg, sizeof(msg), "Refresco: %s", refresh_short_label(st->refresh_mode));
                    pz_ui_set_status(ui, msg);
                    return PZ_ACT_REFRESH_CHANGED;
                }
            }
            if (tap_in(t, l->op_export_png)) {
                ui->modal = PZ_MODAL_NONE;
                return PZ_ACT_EXPORT_PNG;
            }
            if (tap_in(t, l->op_clean_gc16)) {
                ui->modal = PZ_MODAL_NONE;
                return PZ_ACT_FORCE_GC16;
            }
            if (tap_in(t, l->op_quick)) {
                ui->modal = PZ_MODAL_NONE;
                return PZ_ACT_OPEN_QUICK;
            }
            return PZ_ACT_NONE;
        }

        /* Gallery Screen */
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
        if (tap_in(t, l->btn_gal))   return PZ_ACT_OPEN_GALLERY;
        if (tap_in(t, l->btn_new))   return PZ_ACT_NEW_DOC;
        if (tap_in(t, l->btn_undo))  return PZ_ACT_UNDO;
        if (tap_in(t, l->btn_redo))  return PZ_ACT_REDO;
        if (tap_in(t, l->btn_clear)) {
            if (!pz_canvas_is_empty(pc)) {
                ui->modal = PZ_MODAL_CLEAR;
                return PZ_ACT_REDRAW_FULL;
            }
            pz_ui_set_status(ui, "El lienzo ya está vacío");
            return PZ_ACT_REDRAW_CHROME;
        }
        if (tap_in(t, l->btn_opts)) {
            ui->modal = PZ_MODAL_OPTIONS;
            return PZ_ACT_REDRAW_FULL;
        }
        if (tap_in(t, l->btn_gear)) return PZ_ACT_OPEN_QUICK;
        if (tap_in(t, l->btn_exit)) return PZ_ACT_QUIT;

        /* Single-Row Bottom Toolbar */
        if (tap_in(t, l->btn_pen)) {
            pc->tool = PZ_TOOL_PEN;
            pz_ui_set_status(ui, "");
            return PZ_ACT_REDRAW_CHROME;
        }
        if (tap_in(t, l->btn_spray)) {
            pc->tool = PZ_TOOL_SPRAY;
            pz_ui_set_status(ui, "");
            return PZ_ACT_REDRAW_CHROME;
        }
        if (tap_in(t, l->btn_eraser)) {
            pc->tool = PZ_TOOL_ERASER;
            pz_ui_set_status(ui, "");
            return PZ_ACT_REDRAW_CHROME;
        }
        if (tap_in(t, l->btn_fill)) {
            pc->tool = PZ_TOOL_FILL;
            pz_ui_set_status(ui, "");
            return PZ_ACT_REDRAW_CHROME;
        }
        if (tap_in(t, l->btn_shapes)) {
            pc->tool = PZ_TOOL_SHAPE;
            ui->modal = PZ_MODAL_SHAPES;
            return PZ_ACT_REDRAW_FULL;
        }
        if (tap_in(t, l->btn_brush)) {
            ui->modal = PZ_MODAL_BRUSH;
            return PZ_ACT_REDRAW_FULL;
        }
    }
    return PZ_ACT_NONE;
}
