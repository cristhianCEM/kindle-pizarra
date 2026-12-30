#ifndef PZ_CANVAS_H
#define PZ_CANVAS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "sk_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Kindle Pizarra - Pure 8-bit Layered Drawing Engine (no platform/UI deps)
 *
 * Ink layer uses 0xFF (PZ_INK_EMPTY) for transparency over non-destructive
 * background templates (blank, grid, dots, ruled lines). All drawn ink values
 * are strictly < 0xFF, so erasing always reveals the intact template below.
 * ============================================================================ */

#define PZ_INK_EMPTY       0xFFu
#define PZ_MAX_UNDO_STEPS  24
#define PZ_MAX_UNDO_BYTES  (8u * 1024u * 1024u)
#define PZ_MAX_DIM         4096

typedef enum {
    PZ_TOOL_PEN = 0,
    PZ_TOOL_ERASER = 1,
    PZ_TOOL_LINE = 2,
    PZ_TOOL_RECT = 3,
    PZ_TOOL_CIRCLE = 4,
    PZ_TOOL_FILL = 5,
    PZ_TOOL_COUNT
} PZ_Tool;

typedef enum {
    PZ_BG_BLANK = 0,
    PZ_BG_GRID = 1,
    PZ_BG_DOTS = 2,
    PZ_BG_LINES = 3,
    PZ_BG_COUNT
} PZ_BgTemplate;

typedef struct {
    bool active;
    PZ_Tool tool;
    int x0, y0;
    int x1, y1;
    int radius;
    uint8_t tone;
} PZ_ShapePreview;

typedef struct {
    uint8_t *data;      /* Packed runs: [u32 offset][u16 len][before...][after...] */
    size_t   size;
    SK_Rect  bounds;
} PZ_DiffPatch;

typedef struct {
    int w;
    int h;
    uint8_t *ink;            /* w * h bytes; PZ_INK_EMPTY = transparent */
    uint8_t *stroke_backup;  /* w * h snapshot taken at begin_op() */

    PZ_BgTemplate bg;
    PZ_Tool tool;
    uint8_t brush_idx;       /* 0..3 */
    uint8_t tone_idx;        /* 0..3 */

    bool op_active;
    bool op_has_dirty;
    int op_min_x, op_min_y, op_max_x, op_max_y;

    PZ_DiffPatch undo_stack[PZ_MAX_UNDO_STEPS];
    int undo_count;
    PZ_DiffPatch redo_stack[PZ_MAX_UNDO_STEPS];
    int redo_count;
    size_t history_bytes;
} PZ_Canvas;

/* Tone / brush helpers (4 ink tones, 4 brush sizes scaled to canvas width) */
uint8_t pz_tone_value(uint8_t tone_idx);
const char *pz_tone_name(uint8_t tone_idx);
int     pz_brush_radius(const PZ_Canvas *pc, uint8_t brush_idx);
int     pz_eraser_radius(const PZ_Canvas *pc, uint8_t brush_idx);
const char *pz_bg_name(PZ_BgTemplate bg);
const char *pz_tool_name(PZ_Tool tool);

/* Lifecycle */
bool pz_canvas_init(PZ_Canvas *pc, int w, int h);
void pz_canvas_free(PZ_Canvas *pc);
void pz_canvas_clear_history(PZ_Canvas *pc);
void pz_canvas_reset_blank(PZ_Canvas *pc);
bool pz_canvas_is_empty(const PZ_Canvas *pc);

/* Rect helpers */
SK_Rect pz_rect_union(SK_Rect a, SK_Rect b);
SK_Rect pz_rect_clip(SK_Rect r, int w, int h);

/* Undoable operation transactions */
bool pz_canvas_begin_op(PZ_Canvas *pc);
bool pz_canvas_commit_op(PZ_Canvas *pc, SK_Rect *out_dirty);
void pz_canvas_cancel_op(PZ_Canvas *pc);
bool pz_canvas_undo(PZ_Canvas *pc, SK_Rect *out_dirty);
bool pz_canvas_redo(PZ_Canvas *pc, SK_Rect *out_dirty);
bool pz_canvas_can_undo(const PZ_Canvas *pc);
bool pz_canvas_can_redo(const PZ_Canvas *pc);

/* Drawing primitives (write into pc->ink and expand op dirty rect when active) */
SK_Rect pz_canvas_stamp_disk(PZ_Canvas *pc, int cx, int cy, int radius, uint8_t val);
SK_Rect pz_canvas_stroke_to(PZ_Canvas *pc, int x0, int y0, int x1, int y1, int radius, uint8_t val);
SK_Rect pz_canvas_draw_line(PZ_Canvas *pc, int x0, int y0, int x1, int y1, int radius, uint8_t val);
SK_Rect pz_canvas_draw_rect(PZ_Canvas *pc, int x0, int y0, int x1, int y1, int radius, uint8_t val);
SK_Rect pz_canvas_draw_circle(PZ_Canvas *pc, int x0, int y0, int x1, int y1, int radius, uint8_t val);
bool    pz_canvas_fill(PZ_Canvas *pc, int sx, int sy, uint8_t val, SK_Rect *out_dirty);
SK_Rect pz_canvas_clear_ink(PZ_Canvas *pc);

/* Import external ink buffer (centers or nearest-neighbor scales into pc->ink) */
void pz_canvas_import_ink(PZ_Canvas *pc, const uint8_t *src, int sw, int sh);

/* Background template & compositing */
uint8_t pz_template_pixel(int x, int y, int w, int h, PZ_BgTemplate bg);
void    pz_canvas_composite_rect(const PZ_Canvas *pc,
                                 const PZ_ShapePreview *preview,
                                 uint8_t *dst, int dst_w, int dst_h, int dst_stride,
                                 int dst_ox, int dst_oy,
                                 SK_Rect local_rect);
SK_Rect pz_shape_preview_bounds(const PZ_Canvas *pc, const PZ_ShapePreview *preview);

#ifdef __cplusplus
}
#endif

#endif /* PZ_CANVAS_H */
