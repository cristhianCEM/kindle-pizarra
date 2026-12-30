#ifndef PZ_IO_H
#define PZ_IO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "pz_canvas.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Kindle Pizarra - Atomic Storage (.pzr PackBits RLE), Settings, Gallery,
 * and Zero-Dependency Pure-C Grayscale PNG Export
 * ============================================================================ */

#define PZ_MAX_DOCS     256
#define PZ_DOC_NAME_MAX 64

typedef struct {
    uint8_t  contrast_mode;   /* 0 = Claro (papel), 1 = Oscuro (pizarra) */
    uint8_t  refresh_mode;    /* 0 = Híbrido (DU+GL16), 1 = DU rápido, 2 = GL16 */
    uint8_t  flip_180;        /* 0 / 1 */
    uint8_t  default_bg;      /* PZ_BgTemplate */
    uint8_t  brush_idx;       /* 0..3 */
    uint8_t  tone_idx;        /* 0..3 */
    uint8_t  shape_kind;      /* PZ_ShapeKind */
    uint8_t  line_style;      /* PZ_LineStyle */
    uint8_t  fill_style;      /* PZ_FillStyle */
    uint32_t next_doc_seq;    /* monotonic sketch sequence number */
    char     last_doc[PZ_DOC_NAME_MAX]; /* filename without dir, e.g. "boceto_001.pzr" */
} PZ_Settings;

typedef struct {
    char          name[PZ_DOC_NAME_MAX]; /* e.g. "boceto_001.pzr" */
    char          label[40];             /* display name without extension */
    int           w;
    int           h;
    PZ_BgTemplate bg;
} PZ_DocEntry;

/* Settings defaults / atomic load & save */
void pz_settings_defaults(PZ_Settings *s);
bool pz_settings_load(PZ_Settings *s, const char *path);
bool pz_settings_save(const PZ_Settings *s, const char *path);

/* Resolve and ensure sketches folder (prefers /mnt/us/pizarras on Kindle) */
const char *pz_io_get_dir(char *buf, int buf_size);

/* Safe filename validation (rejects slashes and "..") */
bool pz_io_valid_doc_name(const char *name);
void pz_io_make_doc_name(uint32_t seq, char *out, size_t out_size);
void pz_io_doc_to_png_name(const char *pzr_name, char *out, size_t out_size);
void pz_io_doc_label(const char *pzr_name, char *out, size_t out_size);

/* Native .pzr atomic save / validated load */
bool pz_io_save_pzr(const PZ_Canvas *pc, const char *path);
bool pz_io_load_pzr(PZ_Canvas *pc, const char *path);
bool pz_io_load_pzr_header(const char *path, PZ_DocEntry *out);

/* Render crisp composited thumbnail (tw * th bytes, 8-bit grayscale) from .pzr */
bool pz_io_load_pzr_thumb(const char *path, uint8_t *dst, int tw, int th);

/* Gallery enumeration & delete */
int  pz_io_list_docs(const char *dir, PZ_DocEntry *out, int max_out);
bool pz_io_delete_doc(const char *dir, const char *name);

/* Pure-C 8-bit grayscale PNG export (template + ink, atomic write) */
bool pz_io_export_png(const PZ_Canvas *pc, const char *path);

#ifdef __cplusplus
}
#endif

#endif /* PZ_IO_H */
