#ifndef PZ_UI_H
#define PZ_UI_H

#include <stdbool.h>
#include <stdint.h>

#include "pz_canvas.h"
#include "pz_io.h"
#include "sk_gfx.h"
#include "sk_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Kindle Pizarra - Portrait E-Ink UI (Sketchpad + Gallery + Modals)
 * ============================================================================ */

#define PZ_GALLERY_PER_PAGE 6

typedef enum {
    PZ_SCREEN_DRAW = 0,
    PZ_SCREEN_GALLERY = 1
} PZ_Screen;

typedef enum {
    PZ_MODAL_NONE = 0,
    PZ_MODAL_CLEAR = 1,
    PZ_MODAL_DELETE = 2
} PZ_Modal;

typedef enum {
    PZ_ACT_NONE = 0,
    PZ_ACT_QUIT,
    PZ_ACT_OPEN_QUICK,
    PZ_ACT_NEW_DOC,
    PZ_ACT_OPEN_DOC,
    PZ_ACT_DELETE_DOC,
    PZ_ACT_OPEN_GALLERY,
    PZ_ACT_CLOSE_GALLERY,
    PZ_ACT_EXPORT_PNG,
    PZ_ACT_UNDO,
    PZ_ACT_REDO,
    PZ_ACT_CLEAR_CONFIRMED,
    PZ_ACT_BG_CHANGED,
    PZ_ACT_REFRESH_CHANGED,
    PZ_ACT_REDRAW_FULL,
    PZ_ACT_REDRAW_CHROME
} PZ_Action;

typedef struct {
    int w;
    int h;
    int pad;
    int hdr_h;
    int st_h;
    int tb_h;

    /* Top bar */
    SK_Rect btn_gal;
    SK_Rect btn_new;
    SK_Rect btn_undo;
    SK_Rect btn_redo;
    SK_Rect btn_clear;
    SK_Rect btn_png;
    SK_Rect btn_gear;
    SK_Rect btn_exit;

    /* Status strip */
    SK_Rect status_rect;

    /* Canvas area (screen coords matching PZ_Canvas w x h) */
    SK_Rect canvas_rect;

    /* Bottom toolbar */
    SK_Rect tb_rect;
    SK_Rect tool_btns[PZ_TOOL_COUNT];
    SK_Rect size_btns[4];
    SK_Rect tone_btns[4];
    SK_Rect bg_btn;
    SK_Rect refr_btn;

    /* Gallery screen */
    SK_Rect gal_back_btn;
    SK_Rect gal_new_btn;
    SK_Rect gal_gear_btn;
    SK_Rect gal_exit_btn;
    SK_Rect gal_cards[PZ_GALLERY_PER_PAGE];
    SK_Rect gal_open_btns[PZ_GALLERY_PER_PAGE];
    SK_Rect gal_del_btns[PZ_GALLERY_PER_PAGE];
    SK_Rect gal_prev_btn;
    SK_Rect gal_next_btn;

    /* Confirmation modal */
    SK_Rect modal_card;
    SK_Rect modal_cancel;
    SK_Rect modal_confirm;
} PZ_Layout;

typedef struct {
    PZ_Layout layout;
    PZ_Screen screen;
    PZ_Modal  modal;

    char current_doc[PZ_DOC_NAME_MAX];
    char status[96];
    char docs_dir[256];

    /* Gallery state */
    PZ_DocEntry docs[PZ_MAX_DOCS];
    int doc_count;
    int gal_page;
    int pending_del_idx;

    /* Cached thumbnails for current gallery page */
    int      thumb_w;
    int      thumb_h;
    uint8_t *thumbs[PZ_GALLERY_PER_PAGE];
    bool     thumb_valid[PZ_GALLERY_PER_PAGE];
    char     thumb_names[PZ_GALLERY_PER_PAGE][PZ_DOC_NAME_MAX];
} PZ_UI;

bool pz_ui_init(PZ_UI *ui, int w, int h, const char *docs_dir);
void pz_ui_free(PZ_UI *ui);
void pz_ui_set_status(PZ_UI *ui, const char *msg);
void pz_ui_refresh_gallery(PZ_UI *ui);
void pz_ui_invalidate_thumbs(PZ_UI *ui);

void pz_ui_render(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc,
                  const PZ_Settings *st, const PZ_ShapePreview *pv);
void pz_ui_render_topbar(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc);
void pz_ui_render_toolbar(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc,
                          const PZ_Settings *st);
void pz_ui_render_status(SK_Canvas *c, const PZ_UI *ui, const PZ_Canvas *pc,
                         const PZ_Settings *st);

PZ_Action pz_ui_handle_chrome_input(PZ_UI *ui, PZ_Canvas *pc, PZ_Settings *st,
                                    const SK_InputState *in, int *out_doc_idx);

#ifdef __cplusplus
}
#endif

#endif /* PZ_UI_H */
