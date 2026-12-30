#include "pz_canvas.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static const uint8_t k_tone_vals[4] = { 0x00u, 0x48u, 0x8Cu, 0xC0u };
static const char *const k_tone_names[4] = { "Negro", "Oscuro", "Medio", "Suave" };
static const char *const k_brush_names[4] = { "Fino", "Medio", "Grueso", "Ancho" };
static const char *const k_bg_names[PZ_BG_COUNT] = { "Blanco", "Cuadr.", "Puntos", "Rengl." };
static const char *const k_tool_names[PZ_TOOL_COUNT] = {
    "Pluma", "Aeróg.", "Borr.", "Rell.", "Formas"
};
static const char *const k_shape_names[PZ_SHAPE_COUNT] = {
    "Línea", "Flecha", "Rect.", "Círculo", "Triáng.", "Rombo", "Nube", "Estrella"
};
static const char *const k_line_names[PZ_LINE_COUNT] = { "Sólida", "Rayas", "Puntos" };
static const char *const k_fill_names[PZ_FILL_COUNT] = { "Sin", "Sólido", "Trama" };

uint8_t pz_tone_value(uint8_t tone_idx) {
    if (tone_idx > 3) tone_idx = 0;
    return k_tone_vals[tone_idx];
}

const char *pz_tone_name(uint8_t tone_idx) {
    if (tone_idx > 3) tone_idx = 0;
    return k_tone_names[tone_idx];
}

const char *pz_brush_name(uint8_t brush_idx) {
    if (brush_idx > 3) brush_idx = 1;
    return k_brush_names[brush_idx];
}

int pz_brush_radius(const PZ_Canvas *pc, uint8_t brush_idx) {
    if (brush_idx > 3) brush_idx = 1;
    int base = pc ? pc->w : 1072;
    static const int permille[4] = { 1, 3, 6, 12 };
    int r = (base * permille[brush_idx] + 500) / 1000;
    static const int min_r[4] = { 1, 2, 4, 8 };
    if (r < min_r[brush_idx]) r = min_r[brush_idx];
    return r;
}

int pz_eraser_radius(const PZ_Canvas *pc, uint8_t brush_idx) {
    int r = pz_brush_radius(pc, brush_idx);
    int er = r * 2 + 4;
    if (er < 8) er = 8;
    return er;
}

int pz_spray_radius(const PZ_Canvas *pc, uint8_t brush_idx) {
    int base = pc ? pc->w : 1072;
    static const int permille[4] = { 12, 22, 36, 56 };
    int r = (base * permille[brush_idx] + 500) / 1000;
    static const int min_r[4] = { 8, 14, 24, 36 };
    if (r < min_r[brush_idx]) r = min_r[brush_idx];
    return r;
}

const char *pz_bg_name(PZ_BgTemplate bg) {
    if ((int)bg < 0 || bg >= PZ_BG_COUNT) return k_bg_names[0];
    return k_bg_names[bg];
}

const char *pz_tool_name(PZ_Tool tool) {
    if ((int)tool < 0 || tool >= PZ_TOOL_COUNT) return k_tool_names[0];
    return k_tool_names[tool];
}

const char *pz_shape_name(PZ_ShapeKind shape) {
    if ((int)shape < 0 || shape >= PZ_SHAPE_COUNT) return k_shape_names[0];
    return k_shape_names[shape];
}

bool pz_shape_is_closed(PZ_ShapeKind shape) {
    return (shape != PZ_SHAPE_LINE && shape != PZ_SHAPE_ARROW);
}

const char *pz_line_style_name(PZ_LineStyle ls) {
    if ((int)ls < 0 || ls >= PZ_LINE_COUNT) return k_line_names[0];
    return k_line_names[ls];
}

const char *pz_fill_style_name(PZ_FillStyle fs) {
    if ((int)fs < 0 || fs >= PZ_FILL_COUNT) return k_fill_names[0];
    return k_fill_names[fs];
}

SK_Rect pz_rect_clip(SK_Rect r, int w, int h) {
    if (r.w <= 0 || r.h <= 0 || w <= 0 || h <= 0) {
        return (SK_Rect){ 0, 0, 0, 0 };
    }
    int x0 = r.x;
    int y0 = r.y;
    int x1 = r.x + r.w;
    int y1 = r.y + r.h;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > w) x1 = w;
    if (y1 > h) y1 = h;
    if (x1 <= x0 || y1 <= y0) return (SK_Rect){ 0, 0, 0, 0 };
    return (SK_Rect){ x0, y0, x1 - x0, y1 - y0 };
}

SK_Rect pz_rect_union(SK_Rect a, SK_Rect b) {
    if (a.w <= 0 || a.h <= 0) return b;
    if (b.w <= 0 || b.h <= 0) return a;
    int x0 = (a.x < b.x) ? a.x : b.x;
    int y0 = (a.y < b.y) ? a.y : b.y;
    int x1 = (a.x + a.w > b.x + b.w) ? (a.x + a.w) : (b.x + b.w);
    int y1 = (a.y + a.h > b.y + b.h) ? (a.y + a.h) : (b.y + b.h);
    return (SK_Rect){ x0, y0, x1 - x0, y1 - y0 };
}

static void mark_dirty(PZ_Canvas *pc, int x0, int y0, int x1, int y1) {
    if (!pc || x1 <= x0 || y1 <= y0) return;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > pc->w) x1 = pc->w;
    if (y1 > pc->h) y1 = pc->h;
    if (x1 <= x0 || y1 <= y0) return;
    if (!pc->op_has_dirty) {
        pc->op_has_dirty = true;
        pc->op_min_x = x0;
        pc->op_min_y = y0;
        pc->op_max_x = x1;
        pc->op_max_y = y1;
    } else {
        if (x0 < pc->op_min_x) pc->op_min_x = x0;
        if (y0 < pc->op_min_y) pc->op_min_y = y0;
        if (x1 > pc->op_max_x) pc->op_max_x = x1;
        if (y1 > pc->op_max_y) pc->op_max_y = y1;
    }
}

static void free_patch(PZ_DiffPatch *p) {
    free(p->data);
    p->data = NULL;
    p->size = 0;
    p->bounds = (SK_Rect){ 0, 0, 0, 0 };
}

static void clear_stack(PZ_Canvas *pc, PZ_DiffPatch *stack, int *count) {
    for (int i = 0; i < *count; i++) {
        if (pc->history_bytes >= stack[i].size) pc->history_bytes -= stack[i].size;
        else pc->history_bytes = 0;
        free_patch(&stack[i]);
    }
    *count = 0;
}

void pz_canvas_clear_history(PZ_Canvas *pc) {
    if (!pc) return;
    clear_stack(pc, pc->undo_stack, &pc->undo_count);
    clear_stack(pc, pc->redo_stack, &pc->redo_count);
    pc->history_bytes = 0;
}

bool pz_canvas_init(PZ_Canvas *pc, int w, int h) {
    if (!pc) return false;
    memset(pc, 0, sizeof(*pc));
    if (w < 16 || h < 16 || w > PZ_MAX_DIM || h > PZ_MAX_DIM) return false;
    size_t n = (size_t)w * (size_t)h;
    pc->ink = (uint8_t *)malloc(n);
    pc->stroke_backup = (uint8_t *)malloc(n);
    if (!pc->ink || !pc->stroke_backup) {
        free(pc->ink);
        free(pc->stroke_backup);
        memset(pc, 0, sizeof(*pc));
        return false;
    }
    pc->w = w;
    pc->h = h;
    pc->bg = PZ_BG_DOTS;
    pc->tool = PZ_TOOL_PEN;
    pc->shape_kind = PZ_SHAPE_RECT;
    pc->line_style = PZ_LINE_SOLID;
    pc->fill_style = PZ_FILL_NONE;
    pc->brush_idx = 1;
    pc->tone_idx = 0;
    pc->spray_rng = 0xC0FFEE42u;
    memset(pc->ink, PZ_INK_EMPTY, n);
    memset(pc->stroke_backup, PZ_INK_EMPTY, n);
    return true;
}

void pz_canvas_free(PZ_Canvas *pc) {
    if (!pc) return;
    pz_canvas_clear_history(pc);
    free(pc->ink);
    free(pc->stroke_backup);
    memset(pc, 0, sizeof(*pc));
}

void pz_canvas_reset_blank(PZ_Canvas *pc) {
    if (!pc || !pc->ink) return;
    pz_canvas_clear_history(pc);
    pc->op_active = false;
    pc->op_has_dirty = false;
    memset(pc->ink, PZ_INK_EMPTY, (size_t)pc->w * (size_t)pc->h);
}

bool pz_canvas_is_empty(const PZ_Canvas *pc) {
    if (!pc || !pc->ink) return true;
    size_t n = (size_t)pc->w * (size_t)pc->h;
    for (size_t i = 0; i < n; i++) {
        if (pc->ink[i] != PZ_INK_EMPTY) return false;
    }
    return true;
}

/* ---- Sparse diff patch encoding/decoding (lossless, tiny for strokes) ---- */

static void write_u32_le(uint8_t *dst, uint32_t v) {
    dst[0] = (uint8_t)(v & 0xFFu);
    dst[1] = (uint8_t)((v >> 8) & 0xFFu);
    dst[2] = (uint8_t)((v >> 16) & 0xFFu);
    dst[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint32_t read_u32_le(const uint8_t *src) {
    return (uint32_t)src[0] |
           ((uint32_t)src[1] << 8) |
           ((uint32_t)src[2] << 16) |
           ((uint32_t)src[3] << 24);
}

static void write_u16_le(uint8_t *dst, uint16_t v) {
    dst[0] = (uint8_t)(v & 0xFFu);
    dst[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static uint16_t read_u16_le(const uint8_t *src) {
    return (uint16_t)((uint16_t)src[0] | ((uint16_t)src[1] << 8));
}

static bool build_diff_patch(const uint8_t *before, const uint8_t *after,
                             int w, int h, SK_Rect bounds,
                             PZ_DiffPatch *out, bool *out_any_change) {
    memset(out, 0, sizeof(*out));
    *out_any_change = false;
    bounds = pz_rect_clip(bounds, w, h);
    if (bounds.w <= 0 || bounds.h <= 0) return true;

    size_t total_bytes = 0;
    int tmin_x = w, tmin_y = h, tmax_x = 0, tmax_y = 0;

    for (int y = bounds.y; y < bounds.y + bounds.h; y++) {
        int row = y * w;
        int x = bounds.x;
        int x_end = bounds.x + bounds.w;
        while (x < x_end) {
            while (x < x_end && before[row + x] == after[row + x]) x++;
            if (x >= x_end) break;
            int run_start = x;
            while (x < x_end && before[row + x] != after[row + x] && (x - run_start) < 65535) {
                x++;
            }
            int run_len = x - run_start;
            if (run_start < tmin_x) tmin_x = run_start;
            if (x > tmax_x) tmax_x = x;
            if (y < tmin_y) tmin_y = y;
            if (y + 1 > tmax_y) tmax_y = y + 1;
            total_bytes += 6u + (size_t)run_len * 2u;
        }
    }

    if (total_bytes == 0) return true;
    *out_any_change = true;
    out->bounds = (SK_Rect){ tmin_x, tmin_y, tmax_x - tmin_x, tmax_y - tmin_y };

    if (total_bytes > PZ_MAX_UNDO_BYTES) return false;

    uint8_t *buf = (uint8_t *)malloc(total_bytes);
    if (!buf) return false;

    size_t pos = 0;
    for (int y = bounds.y; y < bounds.y + bounds.h; y++) {
        int row = y * w;
        int x = bounds.x;
        int x_end = bounds.x + bounds.w;
        while (x < x_end) {
            while (x < x_end && before[row + x] == after[row + x]) x++;
            if (x >= x_end) break;
            int run_start = x;
            while (x < x_end && before[row + x] != after[row + x] && (x - run_start) < 65535) {
                x++;
            }
            uint16_t run_len = (uint16_t)(x - run_start);
            uint32_t off = (uint32_t)(row + run_start);
            write_u32_le(buf + pos, off);
            write_u16_le(buf + pos + 4, run_len);
            pos += 6u;
            memcpy(buf + pos, before + off, run_len);
            pos += run_len;
            memcpy(buf + pos, after + off, run_len);
            pos += run_len;
        }
    }

    out->data = buf;
    out->size = pos;
    return true;
}

static void apply_diff_patch(PZ_Canvas *pc, const PZ_DiffPatch *p, bool redo) {
    if (!pc || !pc->ink || !p || !p->data || p->size == 0) return;
    size_t max_px = (size_t)pc->w * (size_t)pc->h;
    size_t pos = 0;
    while (pos + 6u <= p->size) {
        uint32_t off = read_u32_le(p->data + pos);
        uint16_t len = read_u16_le(p->data + pos + 4);
        pos += 6u;
        if (pos + (size_t)len * 2u > p->size) break;
        const uint8_t *before = p->data + pos;
        const uint8_t *after = p->data + pos + len;
        pos += (size_t)len * 2u;
        if ((size_t)off + (size_t)len <= max_px) {
            memcpy(pc->ink + off, redo ? after : before, len);
        }
    }
}

static void drop_oldest_undo(PZ_Canvas *pc) {
    if (pc->undo_count <= 0) return;
    if (pc->history_bytes >= pc->undo_stack[0].size) pc->history_bytes -= pc->undo_stack[0].size;
    else pc->history_bytes = 0;
    free_patch(&pc->undo_stack[0]);
    if (pc->undo_count > 1) {
        memmove(&pc->undo_stack[0], &pc->undo_stack[1],
                (size_t)(pc->undo_count - 1) * sizeof(PZ_DiffPatch));
    }
    pc->undo_count--;
}

bool pz_canvas_begin_op(PZ_Canvas *pc) {
    if (!pc || !pc->ink || !pc->stroke_backup) return false;
    memcpy(pc->stroke_backup, pc->ink, (size_t)pc->w * (size_t)pc->h);
    pc->op_active = true;
    pc->op_has_dirty = false;
    pc->op_min_x = pc->op_min_y = pc->op_max_x = pc->op_max_y = 0;
    return true;
}

void pz_canvas_cancel_op(PZ_Canvas *pc) {
    if (!pc || !pc->op_active) return;
    if (pc->op_has_dirty) {
        memcpy(pc->ink, pc->stroke_backup, (size_t)pc->w * (size_t)pc->h);
    }
    pc->op_active = false;
    pc->op_has_dirty = false;
}

bool pz_canvas_commit_op(PZ_Canvas *pc, SK_Rect *out_dirty) {
    if (out_dirty) *out_dirty = (SK_Rect){ 0, 0, 0, 0 };
    if (!pc || !pc->op_active) return false;

    SK_Rect bounds = { 0, 0, 0, 0 };
    if (pc->op_has_dirty) {
        bounds = (SK_Rect){
            pc->op_min_x,
            pc->op_min_y,
            pc->op_max_x - pc->op_min_x,
            pc->op_max_y - pc->op_min_y
        };
    }
    pc->op_active = false;
    pc->op_has_dirty = false;

    if (bounds.w <= 0 || bounds.h <= 0) return false;

    PZ_DiffPatch patch;
    bool any_change = false;
    bool ok = build_diff_patch(pc->stroke_backup, pc->ink, pc->w, pc->h, bounds, &patch, &any_change);
    if (!any_change) return false;

    if (out_dirty) *out_dirty = patch.bounds;
    clear_stack(pc, pc->redo_stack, &pc->redo_count);

    if (ok && patch.data) {
        while (pc->undo_count >= PZ_MAX_UNDO_STEPS ||
               (pc->undo_count > 0 && pc->history_bytes + patch.size > PZ_MAX_UNDO_BYTES)) {
            drop_oldest_undo(pc);
        }
        if (patch.size <= PZ_MAX_UNDO_BYTES) {
            pc->undo_stack[pc->undo_count++] = patch;
            pc->history_bytes += patch.size;
        } else {
            free_patch(&patch);
        }
    }
    return true;
}

bool pz_canvas_can_undo(const PZ_Canvas *pc) {
    return pc && pc->undo_count > 0;
}

bool pz_canvas_can_redo(const PZ_Canvas *pc) {
    return pc && pc->redo_count > 0;
}

bool pz_canvas_undo(PZ_Canvas *pc, SK_Rect *out_dirty) {
    if (out_dirty) *out_dirty = (SK_Rect){ 0, 0, 0, 0 };
    if (!pc || pc->undo_count <= 0) return false;
    if (pc->op_active) pz_canvas_cancel_op(pc);
    PZ_DiffPatch p = pc->undo_stack[--pc->undo_count];
    apply_diff_patch(pc, &p, false);
    if (out_dirty) *out_dirty = p.bounds;
    if (pc->redo_count < PZ_MAX_UNDO_STEPS) {
        pc->redo_stack[pc->redo_count++] = p;
    } else {
        if (pc->history_bytes >= p.size) pc->history_bytes -= p.size;
        free_patch(&p);
    }
    return true;
}

bool pz_canvas_redo(PZ_Canvas *pc, SK_Rect *out_dirty) {
    if (out_dirty) *out_dirty = (SK_Rect){ 0, 0, 0, 0 };
    if (!pc || pc->redo_count <= 0) return false;
    if (pc->op_active) pz_canvas_cancel_op(pc);
    PZ_DiffPatch p = pc->redo_stack[--pc->redo_count];
    apply_diff_patch(pc, &p, true);
    if (out_dirty) *out_dirty = p.bounds;
    if (pc->undo_count < PZ_MAX_UNDO_STEPS) {
        pc->undo_stack[pc->undo_count++] = p;
    } else {
        if (pc->history_bytes >= p.size) pc->history_bytes -= p.size;
        free_patch(&p);
    }
    return true;
}

/* ---- Deterministic PRNG for airbrush ---- */

static uint32_t xorshift32(uint32_t *state) {
    uint32_t x = *state;
    if (x == 0) x = 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

/* ---- Disk stamping, continuous strokes, and airbrush ---- */

static inline void stamp_disk_raw(uint8_t *ink, int w, int h, int cx, int cy, int r, uint8_t val) {
    if (r <= 1) {
        if ((unsigned)cx < (unsigned)w && (unsigned)cy < (unsigned)h) {
            ink[cy * w + cx] = val;
        }
        return;
    }
    int r2 = r * r;
    int y0 = cy - r; if (y0 < 0) y0 = 0;
    int y1 = cy + r; if (y1 >= h) y1 = h - 1;
    int x0_clip = cx - r; if (x0_clip < 0) x0_clip = 0;
    int x1_clip = cx + r; if (x1_clip >= w) x1_clip = w - 1;

    for (int y = y0; y <= y1; y++) {
        int dy = y - cy;
        int dx_max = (int)sqrt((double)(r2 - dy * dy));
        int lx0 = cx - dx_max; if (lx0 < x0_clip) lx0 = x0_clip;
        int lx1 = cx + dx_max; if (lx1 > x1_clip) lx1 = x1_clip;
        if (lx1 >= lx0) {
            memset(ink + y * w + lx0, val, (size_t)(lx1 - lx0 + 1));
        }
    }
}

SK_Rect pz_canvas_stamp_disk(PZ_Canvas *pc, int cx, int cy, int radius, uint8_t val) {
    if (!pc || !pc->ink) return (SK_Rect){ 0, 0, 0, 0 };
    if (radius < 1) radius = 1;
    stamp_disk_raw(pc->ink, pc->w, pc->h, cx, cy, radius, val);
    int pad = radius + 1;
    SK_Rect r = pz_rect_clip((SK_Rect){ cx - pad, cy - pad, pad * 2 + 1, pad * 2 + 1 }, pc->w, pc->h);
    if (pc->op_active) mark_dirty(pc, r.x, r.y, r.x + r.w, r.y + r.h);
    return r;
}

static void spray_burst_raw(PZ_Canvas *pc, int cx, int cy, int radius, uint8_t val) {
    if (radius < 4) radius = 4;
    int dots = radius + 8;
    if (dots > 64) dots = 64;
    int dot_r = (pc->w >= 1400) ? 2 : 1;
    static const float k_two_pi = 6.2831853f;

    for (int i = 0; i < dots; i++) {
        float u1 = (float)(xorshift32(&pc->spray_rng) & 0xFFFFu) / 65535.0f;
        float u2 = (float)(xorshift32(&pc->spray_rng) & 0xFFFFu) / 65535.0f;
        /* Soft center-weighted radial distribution mimics a real spray nozzle */
        float rr = (0.62f * u1 + 0.38f * sqrtf(u1)) * (float)radius;
        float ang = u2 * k_two_pi;
        int px = cx + (int)lrintf(cosf(ang) * rr);
        int py = cy + (int)lrintf(sinf(ang) * rr);
        if (dot_r <= 1) {
            if ((unsigned)px < (unsigned)pc->w && (unsigned)py < (unsigned)pc->h) {
                pc->ink[py * pc->w + px] = val;
            }
        } else {
            stamp_disk_raw(pc->ink, pc->w, pc->h, px, py, dot_r, val);
        }
    }
}

SK_Rect pz_canvas_spray_at(PZ_Canvas *pc, int cx, int cy, int radius, uint8_t val) {
    if (!pc || !pc->ink) return (SK_Rect){ 0, 0, 0, 0 };
    if (radius < 4) radius = 4;
    spray_burst_raw(pc, cx, cy, radius, val);
    int pad = radius + 3;
    SK_Rect r = pz_rect_clip((SK_Rect){ cx - pad, cy - pad, pad * 2 + 1, pad * 2 + 1 }, pc->w, pc->h);
    if (pc->op_active) mark_dirty(pc, r.x, r.y, r.x + r.w, r.y + r.h);
    return r;
}

SK_Rect pz_canvas_spray_to(PZ_Canvas *pc, int x0, int y0, int x1, int y1, int radius, uint8_t val) {
    if (!pc || !pc->ink) return (SK_Rect){ 0, 0, 0, 0 };
    if (radius < 4) radius = 4;
    int dx = x1 - x0;
    int dy = y1 - y0;
    float dist = sqrtf((float)(dx * dx + dy * dy));
    int step = radius / 3;
    if (step < 3) step = 3;
    int n = (int)(dist / (float)step);
    if (n < 1) n = 1;
    for (int i = 1; i <= n; i++) {
        int cx = x0 + (dx * i) / n;
        int cy = y0 + (dy * i) / n;
        spray_burst_raw(pc, cx, cy, radius, val);
    }
    int pad = radius + 3;
    int rx0 = (x0 < x1 ? x0 : x1) - pad;
    int ry0 = (y0 < y1 ? y0 : y1) - pad;
    int rx1 = (x0 > x1 ? x0 : x1) + pad + 1;
    int ry1 = (y0 > y1 ? y0 : y1) + pad + 1;
    SK_Rect r = pz_rect_clip((SK_Rect){ rx0, ry0, rx1 - rx0, ry1 - ry0 }, pc->w, pc->h);
    if (pc->op_active) mark_dirty(pc, r.x, r.y, r.x + r.w, r.y + r.h);
    return r;
}

static SK_Rect draw_segment_raw(uint8_t *ink, int w, int h, int x0, int y0, int x1, int y1,
                                int radius, uint8_t val) {
    if (radius < 1) radius = 1;
    int dx = x1 - x0;
    int dy = y1 - y0;
    int adx = dx < 0 ? -dx : dx;
    int ady = dy < 0 ? -dy : dy;
    int steps = adx > ady ? adx : ady;

    if (steps == 0) {
        stamp_disk_raw(ink, w, h, x0, y0, radius, val);
    } else if (radius <= 1) {
        int sx = x0 < x1 ? 1 : -1;
        int sy = y0 < y1 ? 1 : -1;
        int err = adx - ady;
        int cx = x0, cy = y0;
        for (;;) {
            if ((unsigned)cx < (unsigned)w && (unsigned)cy < (unsigned)h) {
                ink[cy * w + cx] = val;
            }
            if (cx == x1 && cy == y1) break;
            int e2 = err * 2;
            if (e2 > -ady) { err -= ady; cx += sx; }
            if (e2 < adx)  { err += adx; cy += sy; }
        }
    } else {
        int step_px = radius / 2;
        if (step_px < 1) step_px = 1;
        int n = (steps + step_px - 1) / step_px;
        for (int i = 0; i <= n; i++) {
            int cx = x0 + (dx * i) / n;
            int cy = y0 + (dy * i) / n;
            stamp_disk_raw(ink, w, h, cx, cy, radius, val);
        }
    }

    int pad = radius + 1;
    int rx0 = (x0 < x1 ? x0 : x1) - pad;
    int ry0 = (y0 < y1 ? y0 : y1) - pad;
    int rx1 = (x0 > x1 ? x0 : x1) + pad + 1;
    int ry1 = (y0 > y1 ? y0 : y1) + pad + 1;
    return pz_rect_clip((SK_Rect){ rx0, ry0, rx1 - rx0, ry1 - ry0 }, w, h);
}

SK_Rect pz_canvas_stroke_to(PZ_Canvas *pc, int x0, int y0, int x1, int y1, int radius, uint8_t val) {
    if (!pc || !pc->ink) return (SK_Rect){ 0, 0, 0, 0 };
    SK_Rect r = draw_segment_raw(pc->ink, pc->w, pc->h, x0, y0, x1, y1, radius, val);
    if (pc->op_active) mark_dirty(pc, r.x, r.y, r.x + r.w, r.y + r.h);
    return r;
}

/* ---- Unified Geometry: 8 Shapes + Line Style + Fill Style ---- */

typedef struct {
    float x;
    float y;
} FPt;

static bool line_pattern_on(float arc_len, int r, PZ_LineStyle ls) {
    if (ls == PZ_LINE_SOLID) return true;
    int rr = (r < 2) ? 2 : r;
    if (ls == PZ_LINE_DASHED) {
        float on_l = (float)(rr * 5 + 6);
        float off_l = (float)(rr * 3 + 5);
        float per = on_l + off_l;
        float m = fmodf(arc_len, per);
        if (m < 0.0f) m += per;
        return m < on_l;
    }
    /* PZ_LINE_DOTTED */
    float per = (float)(rr * 4 + 5);
    float m = fmodf(arc_len, per);
    if (m < 0.0f) m += per;
    return m < (float)(rr + 1);
}

static int build_poly_shape(PZ_ShapeKind shape, int x0, int y0, int x1, int y1, FPt pts[10]) {
    float lx0 = (float)(x0 < x1 ? x0 : x1);
    float ly0 = (float)(y0 < y1 ? y0 : y1);
    float lx1 = (float)(x0 > x1 ? x0 : x1);
    float ly1 = (float)(y0 > y1 ? y0 : y1);
    float mx = (lx0 + lx1) * 0.5f;
    float my = (ly0 + ly1) * 0.5f;
    float rx = (lx1 - lx0) * 0.5f;
    float ry = (ly1 - ly0) * 0.5f;

    switch (shape) {
        case PZ_SHAPE_RECT:
            pts[0] = (FPt){ lx0, ly0 };
            pts[1] = (FPt){ lx1, ly0 };
            pts[2] = (FPt){ lx1, ly1 };
            pts[3] = (FPt){ lx0, ly1 };
            return 4;
        case PZ_SHAPE_TRIANGLE:
            pts[0] = (FPt){ mx, ly0 };
            pts[1] = (FPt){ lx1, ly1 };
            pts[2] = (FPt){ lx0, ly1 };
            return 3;
        case PZ_SHAPE_DIAMOND:
            pts[0] = (FPt){ mx, ly0 };
            pts[1] = (FPt){ lx1, my };
            pts[2] = (FPt){ mx, ly1 };
            pts[3] = (FPt){ lx0, my };
            return 4;
        case PZ_SHAPE_STAR: {
            float rad = (rx < ry ? rx : ry);
            if (rad < 2.0f) rad = 2.0f;
            float inner = rad * 0.42f;
            for (int i = 0; i < 10; i++) {
                float ang = -1.5707963f + (float)i * 0.62831853f;
                float rr = (i % 2 == 0) ? rad : inner;
                pts[i] = (FPt){ mx + cosf(ang) * rr, my + sinf(ang) * rr };
            }
            return 10;
        }
        default:
            return 0;
    }
}

static void build_arrow_wings(int x0, int y0, int x1, int y1, int radius,
                              FPt *out_l, FPt *out_r) {
    float dx = (float)(x1 - x0);
    float dy = (float)(y1 - y0);
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 1.0f) {
        *out_l = (FPt){ (float)x1, (float)y1 };
        *out_r = (FPt){ (float)x1, (float)y1 };
        return;
    }
    float ux = dx / len;
    float uy = dy / len;
    float head = len * 0.26f;
    float min_h = (float)(radius * 4 + 12);
    if (head < min_h) head = min_h;
    if (head > 70.0f) head = 70.0f;
    if (head > len * 0.65f) head = len * 0.65f;
    float ang = 0.52f; /* ~30 deg */
    float ca = cosf(ang);
    float sa = sinf(ang);
    *out_l = (FPt){ (float)x1 - head * (ux * ca - uy * sa),
                    (float)y1 - head * (uy * ca + ux * sa) };
    *out_r = (FPt){ (float)x1 - head * (ux * ca + uy * sa),
                    (float)y1 - head * (uy * ca - ux * sa) };
}

/* Smooth-union SDF of 6 puffy lobes + inner core = clean cartoon/diagram cloud */
static float cloud_sdf(float px, float py, int x0, int y0, int x1, int y1) {
    float lx0 = (float)(x0 < x1 ? x0 : x1);
    float ly0 = (float)(y0 < y1 ? y0 : y1);
    float lx1 = (float)(x0 > x1 ? x0 : x1);
    float ly1 = (float)(y0 > y1 ? y0 : y1);
    float w = lx1 - lx0;
    float h = ly1 - ly0;
    if (w < 8.0f) w = 8.0f;
    if (h < 8.0f) h = 8.0f;
    float cx = (lx0 + lx1) * 0.5f;
    float cy = (ly0 + ly1) * 0.5f;

    /* Normalized lobe positions inside bounding box */
    static const float lobes[6][3] = {
        { -0.30f,  0.10f, 0.24f },
        { -0.18f, -0.14f, 0.28f },
        {  0.08f, -0.16f, 0.30f },
        {  0.30f,  0.08f, 0.24f },
        {  0.12f,  0.18f, 0.24f },
        { -0.12f,  0.18f, 0.24f },
    };
    float scale = (w < h * 1.25f) ? w : (h * 1.25f);
    float d = 1e9f;
    for (int i = 0; i < 6; i++) {
        float lx = cx + lobes[i][0] * w;
        float ly = cy + lobes[i][1] * h;
        float lr = lobes[i][2] * scale;
        float dx = px - lx;
        float dy = py - ly;
        float ld = sqrtf(dx * dx + dy * dy) - lr;
        if (ld < d) d = ld;
    }
    /* Inner rounding box eliminates pinch holes between lobes */
    float bx = fabsf(px - cx) - w * 0.24f;
    float by = fabsf(py - (cy + h * 0.04f)) - h * 0.14f;
    float ox = bx > 0.0f ? bx : 0.0f;
    float oy = by > 0.0f ? by : 0.0f;
    float inside = (bx > by ? bx : by);
    if (inside > 0.0f) inside = 0.0f;
    float bd = sqrtf(ox * ox + oy * oy) + inside;
    if (bd < d) d = bd;
    return d;
}

static bool point_in_poly(float px, float py, const FPt *pts, int n) {
    bool inside = false;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        float xi = pts[i].x, yi = pts[i].y;
        float xj = pts[j].x, yj = pts[j].y;
        if (((yi > py) != (yj > py)) &&
            (px < (xj - xi) * (py - yi) / (yj - yi) + xi)) {
            inside = !inside;
        }
    }
    return inside;
}

static float seg_dist_with_t(float px, float py, FPt a, FPt b, float *out_t) {
    float dx = b.x - a.x;
    float dy = b.y - a.y;
    float len2 = dx * dx + dy * dy;
    float t = 0.0f;
    if (len2 > 1e-4f) {
        t = ((px - a.x) * dx + (py - a.y) * dy) / len2;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
    }
    if (out_t) *out_t = t;
    float cx = a.x + t * dx;
    float cy = a.y + t * dy;
    float ex = px - cx;
    float ey = py - cy;
    return sqrtf(ex * ex + ey * ey);
}

static SK_Rect shape_bounds_raw(PZ_ShapeKind shape, int x0, int y0, int x1, int y1,
                                int radius, int w, int h) {
    int r = (radius < 1) ? 1 : radius;
    int pad = r + 3;
    if (shape == PZ_SHAPE_CIRCLE) {
        int dx = x1 - x0;
        int dy = y1 - y0;
        int cr = (int)ceil(sqrt((double)dx * (double)dx + (double)dy * (double)dy));
        int span = cr + pad;
        return pz_rect_clip((SK_Rect){ x0 - span, y0 - span, span * 2 + 1, span * 2 + 1 }, w, h);
    }
    if (shape == PZ_SHAPE_ARROW) {
        FPt wl, wr;
        build_arrow_wings(x0, y0, x1, y1, r, &wl, &wr);
        float min_x = (float)(x0 < x1 ? x0 : x1);
        float max_x = (float)(x0 > x1 ? x0 : x1);
        float min_y = (float)(y0 < y1 ? y0 : y1);
        float max_y = (float)(y0 > y1 ? y0 : y1);
        if (wl.x < min_x) min_x = wl.x; if (wl.x > max_x) max_x = wl.x;
        if (wr.x < min_x) min_x = wr.x; if (wr.x > max_x) max_x = wr.x;
        if (wl.y < min_y) min_y = wl.y; if (wl.y > max_y) max_y = wl.y;
        if (wr.y < min_y) min_y = wr.y; if (wr.y > max_y) max_y = wr.y;
        return pz_rect_clip((SK_Rect){ (int)floorf(min_x) - pad, (int)floorf(min_y) - pad,
                                       (int)ceilf(max_x - min_x) + pad * 2 + 1,
                                       (int)ceilf(max_y - min_y) + pad * 2 + 1 }, w, h);
    }
    if (shape == PZ_SHAPE_CLOUD) {
        int lx0 = x0 < x1 ? x0 : x1;
        int ly0 = y0 < y1 ? y0 : y1;
        int lx1 = x0 > x1 ? x0 : x1;
        int ly1 = y0 > y1 ? y0 : y1;
        int cw = lx1 - lx0;
        int ch = ly1 - ly0;
        /* Generous padding for scalloped cloud lobes protruding slightly from core */
        int cpad = pad + (cw > ch ? cw : ch) / 8 + 4;
        return pz_rect_clip((SK_Rect){ lx0 - cpad, ly0 - cpad,
                                       cw + cpad * 2 + 1, ch + cpad * 2 + 1 }, w, h);
    }
    int lx0 = (x0 < x1 ? x0 : x1) - pad;
    int ly0 = (y0 < y1 ? y0 : y1) - pad;
    int lx1 = (x0 > x1 ? x0 : x1) + pad + 1;
    int ly1 = (y0 > y1 ? y0 : y1) + pad + 1;
    return pz_rect_clip((SK_Rect){ lx0, ly0, lx1 - lx0, ly1 - ly0 }, w, h);
}

static bool hatch_hit(int x, int y, int r) {
    int step = r * 3 + 9;
    if (step < 12) step = 12;
    int w = (r >= 6) ? 3 : (r >= 3 ? 2 : 1);
    int m = (x + y) % step;
    if (m < 0) m += step;
    return m < w;
}

/* Returns true and sets *out_col when pixel (x,y) belongs to the shape outline or fill */
static bool eval_shape_pixel(int x, int y, PZ_ShapeKind shape,
                             PZ_LineStyle ls, PZ_FillStyle fs,
                             int x0, int y0, int x1, int y1,
                             int radius, uint8_t tone,
                             const FPt poly[10], int poly_n,
                             FPt wl, FPt wr, uint8_t *out_col) {
    float r = (float)(radius < 1 ? 1 : radius);
    float px = (float)x;
    float py = (float)y;
    uint8_t outline_col = (fs == PZ_FILL_SOLID && pz_shape_is_closed(shape) && tone > 0u)
                          ? 0x00u : tone;

    if (shape == PZ_SHAPE_LINE) {
        float t = 0.0f;
        float d = seg_dist_with_t(px, py, (FPt){ (float)x0, (float)y0 },
                                  (FPt){ (float)x1, (float)y1 }, &t);
        if (d <= r) {
            float seg_len = hypotf((float)(x1 - x0), (float)(y1 - y0));
            if (line_pattern_on(t * seg_len, radius, ls)) {
                *out_col = tone;
                return true;
            }
        }
        return false;
    }

    if (shape == PZ_SHAPE_ARROW) {
        FPt a = { (float)x0, (float)y0 };
        FPt b = { (float)x1, (float)y1 };
        float t = 0.0f;
        float d = seg_dist_with_t(px, py, a, b, &t);
        if (d <= r) {
            float seg_len = hypotf(b.x - a.x, b.y - a.y);
            if (line_pattern_on(t * seg_len, radius, ls)) {
                *out_col = tone;
                return true;
            }
        }
        /* Arrowhead wings stay solid for crisp readability */
        if (seg_dist_with_t(px, py, b, wl, NULL) <= r ||
            seg_dist_with_t(px, py, b, wr, NULL) <= r) {
            *out_col = tone;
            return true;
        }
        return false;
    }

    if (shape == PZ_SHAPE_CIRCLE) {
        float cr = hypotf((float)(x1 - x0), (float)(y1 - y0));
        float dist = hypotf(px - (float)x0, py - (float)y0);
        if (fabsf(dist - cr) <= r + 0.35f) {
            if (ls == PZ_LINE_SOLID) {
                *out_col = outline_col;
                return true;
            }
            float ang = atan2f(py - (float)y0, px - (float)x0);
            if (ang < 0.0f) ang += 6.2831853f;
            if (line_pattern_on(ang * cr, radius, ls)) {
                *out_col = outline_col;
                return true;
            }
        }
        if (dist < cr && fs != PZ_FILL_NONE) {
            if (fs == PZ_FILL_SOLID || hatch_hit(x, y, radius)) {
                *out_col = tone;
                return true;
            }
        }
        return false;
    }

    if (shape == PZ_SHAPE_CLOUD) {
        float d = cloud_sdf(px, py, x0, y0, x1, y1);
        if (fabsf(d) <= r + 0.35f) {
            if (ls == PZ_LINE_SOLID) {
                *out_col = outline_col;
                return true;
            }
            float cx = (float)(x0 + x1) * 0.5f;
            float cy = (float)(y0 + y1) * 0.5f;
            float ang = atan2f(py - cy, px - cx);
            if (ang < 0.0f) ang += 6.2831853f;
            float approx_r = (float)(abs(x1 - x0) + abs(y1 - y0)) * 0.25f;
            if (line_pattern_on(ang * approx_r, radius, ls)) {
                *out_col = outline_col;
                return true;
            }
        }
        if (d < 0.0f && fs != PZ_FILL_NONE) {
            if (fs == PZ_FILL_SOLID || hatch_hit(x, y, radius)) {
                *out_col = tone;
                return true;
            }
        }
        return false;
    }

    /* Polygon shapes: RECT, TRIANGLE, DIAMOND, STAR */
    if (poly_n >= 3) {
        float arc = 0.0f;
        for (int i = 0; i < poly_n; i++) {
            FPt a = poly[i];
            FPt b = poly[(i + 1) % poly_n];
            float t = 0.0f;
            float d = seg_dist_with_t(px, py, a, b, &t);
            float sl = hypotf(b.x - a.x, b.y - a.y);
            if (d <= r) {
                if (line_pattern_on(arc + t * sl, radius, ls)) {
                    *out_col = outline_col;
                    return true;
                }
            }
            arc += sl;
        }
        if (fs != PZ_FILL_NONE && point_in_poly(px, py, poly, poly_n)) {
            if (fs == PZ_FILL_SOLID || hatch_hit(x, y, radius)) {
                *out_col = tone;
                return true;
            }
        }
    }
    return false;
}

SK_Rect pz_canvas_draw_shape(PZ_Canvas *pc, PZ_ShapeKind shape,
                             PZ_LineStyle ls, PZ_FillStyle fs,
                             int x0, int y0, int x1, int y1,
                             int radius, uint8_t val) {
    if (!pc || !pc->ink) return (SK_Rect){ 0, 0, 0, 0 };
    if ((int)shape < 0 || shape >= PZ_SHAPE_COUNT) shape = PZ_SHAPE_LINE;
    if ((int)ls < 0 || ls >= PZ_LINE_COUNT) ls = PZ_LINE_SOLID;
    if ((int)fs < 0 || fs >= PZ_FILL_COUNT) fs = PZ_FILL_NONE;
    if (radius < 1) radius = 1;

    SK_Rect b = shape_bounds_raw(shape, x0, y0, x1, y1, radius, pc->w, pc->h);
    if (b.w <= 0 || b.h <= 0) return b;

    /* Fast path for solid unfilled line / rect (keeps exact Bresenham speed & watertightness) */
    if (shape == PZ_SHAPE_LINE && ls == PZ_LINE_SOLID) {
        return pz_canvas_stroke_to(pc, x0, y0, x1, y1, radius, val);
    }

    FPt poly[10];
    int poly_n = build_poly_shape(shape, x0, y0, x1, y1, poly);
    FPt wl = { 0, 0 }, wr = { 0, 0 };
    if (shape == PZ_SHAPE_ARROW) build_arrow_wings(x0, y0, x1, y1, radius, &wl, &wr);

    for (int y = b.y; y < b.y + b.h; y++) {
        uint8_t *row = pc->ink + y * pc->w;
        for (int x = b.x; x < b.x + b.w; x++) {
            uint8_t col = val;
            if (eval_shape_pixel(x, y, shape, ls, fs, x0, y0, x1, y1, radius, val,
                                 poly, poly_n, wl, wr, &col)) {
                row[x] = col;
            }
        }
    }
    if (pc->op_active) mark_dirty(pc, b.x, b.y, b.x + b.w, b.y + b.h);
    return b;
}

SK_Rect pz_canvas_draw_line(PZ_Canvas *pc, int x0, int y0, int x1, int y1, int radius, uint8_t val) {
    return pz_canvas_draw_shape(pc, PZ_SHAPE_LINE, PZ_LINE_SOLID, PZ_FILL_NONE,
                                x0, y0, x1, y1, radius, val);
}

SK_Rect pz_canvas_draw_rect(PZ_Canvas *pc, int x0, int y0, int x1, int y1, int radius, uint8_t val) {
    return pz_canvas_draw_shape(pc, PZ_SHAPE_RECT, PZ_LINE_SOLID, PZ_FILL_NONE,
                                x0, y0, x1, y1, radius, val);
}

SK_Rect pz_canvas_draw_circle(PZ_Canvas *pc, int x0, int y0, int x1, int y1, int radius, uint8_t val) {
    return pz_canvas_draw_shape(pc, PZ_SHAPE_CIRCLE, PZ_LINE_SOLID, PZ_FILL_NONE,
                                x0, y0, x1, y1, radius, val);
}

/* ---- Iterative scanline flood fill (zero recursion) ---- */

typedef struct {
    int16_t y;
    int16_t x;
} FillSeed;

bool pz_canvas_fill(PZ_Canvas *pc, int sx, int sy, uint8_t val, SK_Rect *out_dirty) {
    if (out_dirty) *out_dirty = (SK_Rect){ 0, 0, 0, 0 };
    if (!pc || !pc->ink) return false;
    if ((unsigned)sx >= (unsigned)pc->w || (unsigned)sy >= (unsigned)pc->h) return false;

    uint8_t target = pc->ink[sy * pc->w + sx];
    if (target == val) return false;

    size_t cap = 4096;
    size_t sp = 0;
    FillSeed *stack = (FillSeed *)malloc(cap * sizeof(FillSeed));
    if (!stack) return false;

    stack[sp++] = (FillSeed){ (int16_t)sy, (int16_t)sx };
    int min_x = sx, max_x = sx, min_y = sy, max_y = sy;
    int w = pc->w;
    int h = pc->h;
    uint8_t *ink = pc->ink;

    while (sp > 0) {
        FillSeed s = stack[--sp];
        int y = s.y;
        int x = s.x;
        if (y < 0 || y >= h || x < 0 || x >= w) continue;
        uint8_t *row = ink + y * w;
        if (row[x] != target) continue;

        int lx = x;
        while (lx > 0 && row[lx - 1] == target) lx--;
        int rx = x;
        while (rx + 1 < w && row[rx + 1] == target) rx++;

        memset(row + lx, val, (size_t)(rx - lx + 1));
        if (lx < min_x) min_x = lx;
        if (rx > max_x) max_x = rx;
        if (y < min_y) min_y = y;
        if (y > max_y) max_y = y;

        for (int dir = -1; dir <= 1; dir += 2) {
            int ny = y + dir;
            if (ny < 0 || ny >= h) continue;
            uint8_t *nrow = ink + ny * w;
            bool in_span = false;
            for (int nx = lx; nx <= rx; nx++) {
                if (nrow[nx] == target) {
                    if (!in_span) {
                        if (sp >= cap) {
                            size_t new_cap = cap * 2;
                            if (new_cap > (size_t)w * (size_t)h) new_cap = (size_t)w * (size_t)h;
                            if (sp >= new_cap) {
                                free(stack);
                                SK_Rect dr = { min_x, min_y, max_x - min_x + 1, max_y - min_y + 1 };
                                if (pc->op_active) mark_dirty(pc, dr.x, dr.y, dr.x + dr.w, dr.y + dr.h);
                                if (out_dirty) *out_dirty = dr;
                                return true;
                            }
                            FillSeed *ns = (FillSeed *)realloc(stack, new_cap * sizeof(FillSeed));
                            if (!ns) {
                                free(stack);
                                SK_Rect dr = { min_x, min_y, max_x - min_x + 1, max_y - min_y + 1 };
                                if (pc->op_active) mark_dirty(pc, dr.x, dr.y, dr.x + dr.w, dr.y + dr.h);
                                if (out_dirty) *out_dirty = dr;
                                return true;
                            }
                            stack = ns;
                            cap = new_cap;
                        }
                        stack[sp++] = (FillSeed){ (int16_t)ny, (int16_t)nx };
                        in_span = true;
                    }
                } else {
                    in_span = false;
                }
            }
        }
    }

    free(stack);
    SK_Rect dr = { min_x, min_y, max_x - min_x + 1, max_y - min_y + 1 };
    if (pc->op_active) mark_dirty(pc, dr.x, dr.y, dr.x + dr.w, dr.y + dr.h);
    if (out_dirty) *out_dirty = dr;
    return true;
}

SK_Rect pz_canvas_clear_ink(PZ_Canvas *pc) {
    if (!pc || !pc->ink) return (SK_Rect){ 0, 0, 0, 0 };
    memset(pc->ink, PZ_INK_EMPTY, (size_t)pc->w * (size_t)pc->h);
    SK_Rect full = { 0, 0, pc->w, pc->h };
    if (pc->op_active) mark_dirty(pc, 0, 0, pc->w, pc->h);
    return full;
}

void pz_canvas_import_ink(PZ_Canvas *pc, const uint8_t *src, int sw, int sh) {
    if (!pc || !pc->ink || !src || sw <= 0 || sh <= 0) return;
    memset(pc->ink, PZ_INK_EMPTY, (size_t)pc->w * (size_t)pc->h);
    if (sw == pc->w && sh == pc->h) {
        memcpy(pc->ink, src, (size_t)sw * (size_t)sh);
        return;
    }
    double sx = (double)pc->w / (double)sw;
    double sy = (double)pc->h / (double)sh;
    double s = sx < sy ? sx : sy;
    if (s > 1.0) s = 1.0;
    int dw = (int)lrint((double)sw * s);
    int dh = (int)lrint((double)sh * s);
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    int ox = (pc->w - dw) / 2;
    int oy = (pc->h - dh) / 2;
    for (int y = 0; y < dh; y++) {
        int sy_i = (y * sh) / dh;
        if (sy_i >= sh) sy_i = sh - 1;
        const uint8_t *srow = src + sy_i * sw;
        uint8_t *drow = pc->ink + (oy + y) * pc->w + ox;
        for (int x = 0; x < dw; x++) {
            int sx_i = (x * sw) / dw;
            if (sx_i >= sw) sx_i = sw - 1;
            drow[x] = srow[sx_i];
        }
    }
}

/* ---- Non-destructive background templates & live preview compositing ---- */

static int template_step(int w) {
    int step = w / 22;
    if (step < 24) step = 24;
    if (step > 84) step = 84;
    return step;
}

uint8_t pz_template_pixel(int x, int y, int w, int h, PZ_BgTemplate bg) {
    (void)h;
    if (bg == PZ_BG_BLANK) return 0xFFu;
    int step = template_step(w);
    if (bg == PZ_BG_GRID) {
        if ((x % step) == 0 || (y % step) == 0) return 0xD2u;
        return 0xFFu;
    }
    if (bg == PZ_BG_LINES) {
        int lstep = (step * 5) / 4;
        if (lstep < 28) lstep = 28;
        if ((y % lstep) == (lstep - 1)) return 0xC8u;
        return 0xFFu;
    }
    if (bg == PZ_BG_DOTS) {
        int half = step / 2;
        int dx = ((x + half) % step) - half;
        int dy = ((y + half) % step) - half;
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        int dot_r = (w >= 1400) ? 2 : 1;
        if (dx <= dot_r && dy <= dot_r && (dx + dy) <= dot_r + 1) {
            return 0xB4u;
        }
        return 0xFFu;
    }
    return 0xFFu;
}

SK_Rect pz_shape_preview_bounds(const PZ_Canvas *pc, const PZ_ShapePreview *pv) {
    if (!pc || !pv || !pv->active) return (SK_Rect){ 0, 0, 0, 0 };
    return shape_bounds_raw(pv->shape, pv->x0, pv->y0, pv->x1, pv->y1,
                            pv->radius, pc->w, pc->h);
}

void pz_canvas_composite_rect(const PZ_Canvas *pc,
                              const PZ_ShapePreview *preview,
                              uint8_t *dst, int dst_w, int dst_h, int dst_stride,
                              int dst_ox, int dst_oy,
                              SK_Rect local_rect) {
    if (!pc || !pc->ink || !dst) return;
    SK_Rect r = pz_rect_clip(local_rect, pc->w, pc->h);
    if (r.w <= 0 || r.h <= 0) return;

    SK_Rect pv_bounds = { 0, 0, 0, 0 };
    bool use_pv = (preview && preview->active);
    FPt poly[10];
    int poly_n = 0;
    FPt wl = { 0, 0 }, wr = { 0, 0 };
    if (use_pv) {
        pv_bounds = pz_shape_preview_bounds(pc, preview);
        poly_n = build_poly_shape(preview->shape, preview->x0, preview->y0,
                                  preview->x1, preview->y1, poly);
        if (preview->shape == PZ_SHAPE_ARROW) {
            build_arrow_wings(preview->x0, preview->y0, preview->x1, preview->y1,
                              preview->radius, &wl, &wr);
        }
    }

    for (int y = r.y; y < r.y + r.h; y++) {
        int dy = dst_oy + y;
        if ((unsigned)dy >= (unsigned)dst_h) continue;
        const uint8_t *irow = pc->ink + y * pc->w;
        uint8_t *drow = dst + (size_t)dy * (size_t)dst_stride;
        bool row_pv = use_pv && (y >= pv_bounds.y && y < pv_bounds.y + pv_bounds.h);

        for (int x = r.x; x < r.x + r.w; x++) {
            int dx = dst_ox + x;
            if ((unsigned)dx >= (unsigned)dst_w) continue;
            uint8_t pv_col = 0u;
            if (row_pv && x >= pv_bounds.x && x < pv_bounds.x + pv_bounds.w &&
                eval_shape_pixel(x, y, preview->shape, preview->line_style, preview->fill_style,
                                 preview->x0, preview->y0, preview->x1, preview->y1,
                                 preview->radius, preview->tone,
                                 poly, poly_n, wl, wr, &pv_col)) {
                drow[dx] = pv_col;
            } else {
                uint8_t v = irow[x];
                drow[dx] = (v == PZ_INK_EMPTY) ? pz_template_pixel(x, y, pc->w, pc->h, pc->bg) : v;
            }
        }
    }
}
