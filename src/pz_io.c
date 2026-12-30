#include "pz_io.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define pz_mkdir_one(p) _mkdir(p)
#else
#define pz_mkdir_one(p) mkdir((p), 0755)
#endif

/* ---- Binary helpers & checksums ---- */

static void wr_u16_le(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static uint16_t rd_u16_le(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void wr_u32_le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint32_t rd_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static void wr_u32_be(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)((v >> 24) & 0xFFu);
    p[1] = (uint8_t)((v >> 16) & 0xFFu);
    p[2] = (uint8_t)((v >> 8) & 0xFFu);
    p[3] = (uint8_t)(v & 0xFFu);
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (int b = 0; b < 8; b++) {
            uint32_t mask = -(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return crc;
}

static uint32_t crc32_calc(const uint8_t *data, size_t len) {
    return ~crc32_update(0xFFFFFFFFu, data, len);
}

static uint32_t adler32_update(uint32_t a, const uint8_t *data, size_t len) {
    uint32_t s1 = a & 0xFFFFu;
    uint32_t s2 = (a >> 16) & 0xFFFFu;
    /* Defer modulo per RFC 1950 / zlib chunking (5552 bytes max before u32 overflow) */
    while (len > 0) {
        size_t chunk = (len > 5552u) ? 5552u : len;
        len -= chunk;
        for (size_t i = 0; i < chunk; i++) {
            s1 += data[i];
            s2 += s1;
        }
        s1 %= 65521u;
        s2 %= 65521u;
        data += chunk;
    }
    return (s2 << 16) | s1;
}

static bool write_file_atomic(const char *path, const uint8_t *data, size_t size) {
    if (!path || !path[0] || !data) return false;
    char tmp[600];
    int n = snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    if (n <= 0 || n >= (int)sizeof(tmp)) return false;

    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    bool ok = (fwrite(data, 1, size, f) == size);
    if (fflush(f) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok) {
        remove(tmp);
        return false;
    }
#ifdef _WIN32
    remove(path);
#endif
    if (rename(tmp, path) != 0) {
        remove(tmp);
        return false;
    }
    return true;
}

static bool dir_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* ---- Settings persistence (.kindle_pizarra_save) ---- */

void pz_settings_defaults(PZ_Settings *s) {
    memset(s, 0, sizeof(*s));
    s->contrast_mode = 0;
    s->refresh_mode = 0; /* Híbrido: DU al arrastrar + GL16 al soltar */
    s->flip_180 = 0;
    s->default_bg = (uint8_t)PZ_BG_DOTS;
    s->brush_idx = 1;
    s->tone_idx = 0;
    s->shape_kind = (uint8_t)PZ_SHAPE_RECT;
    s->line_style = (uint8_t)PZ_LINE_SOLID;
    s->fill_style = (uint8_t)PZ_FILL_NONE;
    s->next_doc_seq = 1;
    snprintf(s->last_doc, sizeof(s->last_doc), "boceto_001.pzr");
}

#define PZ_SETTINGS_SIZE 88u

bool pz_settings_save(const PZ_Settings *s, const char *path) {
    if (!s || !path || !path[0]) return false;
    uint8_t buf[PZ_SETTINGS_SIZE];
    memset(buf, 0, sizeof(buf));
    memcpy(buf, "PZS1", 4);
    buf[4] = 2u; /* format version 2 (adds shape_kind, line_style, fill_style) */
    buf[5] = s->contrast_mode ? 1u : 0u;
    buf[6] = (s->refresh_mode <= 2u) ? s->refresh_mode : 0u;
    buf[7] = s->flip_180 ? 1u : 0u;
    buf[8] = (s->default_bg < PZ_BG_COUNT) ? s->default_bg : (uint8_t)PZ_BG_DOTS;
    buf[9] = (s->brush_idx <= 3u) ? s->brush_idx : 1u;
    buf[10] = (s->tone_idx <= 3u) ? s->tone_idx : 0u;
    buf[11] = (s->shape_kind < PZ_SHAPE_COUNT) ? s->shape_kind : (uint8_t)PZ_SHAPE_RECT;
    wr_u32_le(buf + 12, s->next_doc_seq ? s->next_doc_seq : 1u);
    strncpy((char *)(buf + 16), s->last_doc, PZ_DOC_NAME_MAX - 1);
    buf[16 + PZ_DOC_NAME_MAX - 1] = '\0';
    buf[80] = (s->line_style < PZ_LINE_COUNT) ? s->line_style : (uint8_t)PZ_LINE_SOLID;
    buf[81] = (s->fill_style < PZ_FILL_COUNT) ? s->fill_style : (uint8_t)PZ_FILL_NONE;
    buf[82] = 0u;
    buf[83] = 0u;
    wr_u32_le(buf + 84, crc32_calc(buf, 84));
    return write_file_atomic(path, buf, sizeof(buf));
}

bool pz_settings_load(PZ_Settings *s, const char *path) {
    pz_settings_defaults(s);
    if (!path || !path[0]) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    uint8_t buf[PZ_SETTINGS_SIZE];
    size_t got = fread(buf, 1, sizeof(buf), f);
    int extra = fgetc(f);
    fclose(f);
    if (extra != EOF) return false;
    if (memcmp(buf, "PZS1", 4) != 0) return false;

    /* Backward compatibility: accept v1 (84 bytes) cleanly without losing user settings */
    if (buf[4] == 1u && got == 84u) {
        if (rd_u32_le(buf + 80) != crc32_calc(buf, 80)) return false;
    } else if (buf[4] == 2u && got == PZ_SETTINGS_SIZE) {
        if (rd_u32_le(buf + 84) != crc32_calc(buf, 84)) return false;
        s->shape_kind = (buf[11] < PZ_SHAPE_COUNT) ? buf[11] : (uint8_t)PZ_SHAPE_RECT;
        s->line_style = (buf[80] < PZ_LINE_COUNT) ? buf[80] : (uint8_t)PZ_LINE_SOLID;
        s->fill_style = (buf[81] < PZ_FILL_COUNT) ? buf[81] : (uint8_t)PZ_FILL_NONE;
    } else {
        return false;
    }

    s->contrast_mode = buf[5] ? 1u : 0u;
    s->refresh_mode = (buf[6] <= 2u) ? buf[6] : 0u;
    s->flip_180 = buf[7] ? 1u : 0u;
    s->default_bg = (buf[8] < PZ_BG_COUNT) ? buf[8] : (uint8_t)PZ_BG_DOTS;
    s->brush_idx = (buf[9] <= 3u) ? buf[9] : 1u;
    s->tone_idx = (buf[10] <= 3u) ? buf[10] : 0u;
    s->next_doc_seq = rd_u32_le(buf + 12);
    if (s->next_doc_seq == 0) s->next_doc_seq = 1u;
    char name[PZ_DOC_NAME_MAX];
    memcpy(name, buf + 16, PZ_DOC_NAME_MAX);
    name[PZ_DOC_NAME_MAX - 1] = '\0';
    if (pz_io_valid_doc_name(name)) {
        memcpy(s->last_doc, name, PZ_DOC_NAME_MAX);
    }
    return true;
}

/* ---- Folder & filename utilities ---- */

const char *pz_io_get_dir(char *buf, int buf_size) {
    if (!buf || buf_size <= 0) return "";
    if (sk_platform_is_kindle()) {
        if (dir_exists("/mnt/us/pizarras") ||
            (pz_mkdir_one("/mnt/us/pizarras") == 0 && dir_exists("/mnt/us/pizarras"))) {
            snprintf(buf, (size_t)buf_size, "/mnt/us/pizarras");
            return buf;
        }
        if (dir_exists("/mnt/us/games/kindle-pizarra") ||
            (pz_mkdir_one("/mnt/us/games/kindle-pizarra") == 0)) {
            pz_mkdir_one("/mnt/us/games/kindle-pizarra/pizarras");
            if (dir_exists("/mnt/us/games/kindle-pizarra/pizarras")) {
                snprintf(buf, (size_t)buf_size, "/mnt/us/games/kindle-pizarra/pizarras");
                return buf;
            }
        }
        pz_mkdir_one("/tmp/pizarras");
        snprintf(buf, (size_t)buf_size, "/tmp/pizarras");
        return buf;
    }
    pz_mkdir_one("pizarras_local");
    snprintf(buf, (size_t)buf_size, "pizarras_local");
    return buf;
}

static bool has_ext_ci(const char *name, const char *ext) {
    size_t nl = strlen(name);
    size_t el = strlen(ext);
    if (nl <= el) return false;
    const char *tail = name + (nl - el);
    for (size_t i = 0; i < el; i++) {
        if (tolower((unsigned char)tail[i]) != tolower((unsigned char)ext[i])) return false;
    }
    return true;
}

bool pz_io_valid_doc_name(const char *name) {
    if (!name || !name[0]) return false;
    size_t len = strlen(name);
    if (len >= PZ_DOC_NAME_MAX || len < 5) return false;
    if (!has_ext_ci(name, ".pzr")) return false;
    if (strstr(name, "..") != NULL) return false;
    for (size_t i = 0; i < len; i++) {
        char ch = name[i];
        if (ch == '/' || ch == '\\' || (unsigned char)ch < 32u) return false;
    }
    return true;
}

void pz_io_make_doc_name(uint32_t seq, char *out, size_t out_size) {
    if (seq == 0) seq = 1u;
    snprintf(out, out_size, "boceto_%03u.pzr", (unsigned)seq);
}

void pz_io_doc_to_png_name(const char *pzr_name, char *out, size_t out_size) {
    size_t len = strlen(pzr_name);
    if (has_ext_ci(pzr_name, ".pzr") && len > 4) {
        size_t base = len - 4;
        if (base + 5 > out_size) base = out_size - 5;
        memcpy(out, pzr_name, base);
        memcpy(out + base, ".png", 5);
    } else {
        snprintf(out, out_size, "%s.png", pzr_name);
    }
}

void pz_io_doc_label(const char *pzr_name, char *out, size_t out_size) {
    if (!out || out_size == 0) return;
    size_t len = strlen(pzr_name);
    if (has_ext_ci(pzr_name, ".pzr") && len > 4) len -= 4;
    if (len >= out_size) len = out_size - 1;
    memcpy(out, pzr_name, len);
    out[len] = '\0';
}

/* ---- PackBits byte RLE ---- */

static size_t rle_encode(const uint8_t *src, size_t len, uint8_t *dst, size_t dst_cap) {
    size_t i = 0;
    size_t o = 0;
    while (i < len) {
        size_t run = 1;
        while (i + run < len && run < 129u && src[i + run] == src[i]) {
            run++;
        }
        if (run >= 2u) {
            if (o + 2u > dst_cap) return 0;
            dst[o++] = (uint8_t)(257u - run);
            dst[o++] = src[i];
            i += run;
        } else {
            size_t lit_start = i;
            size_t lit_len = 0;
            while (i < len && lit_len < 128u) {
                if (i + 1u < len && src[i] == src[i + 1u]) {
                    if (lit_len > 0) break;
                }
                i++;
                lit_len++;
            }
            if (o + 1u + lit_len > dst_cap) return 0;
            dst[o++] = (uint8_t)(lit_len - 1u);
            memcpy(dst + o, src + lit_start, lit_len);
            o += lit_len;
        }
    }
    return o;
}

static bool rle_decode(const uint8_t *src, size_t src_len, uint8_t *dst, size_t expected_len) {
    size_t i = 0;
    size_t o = 0;
    while (i < src_len) {
        uint8_t ctrl = src[i++];
        if (ctrl <= 127u) {
            size_t cnt = (size_t)ctrl + 1u;
            if (i + cnt > src_len || o + cnt > expected_len) return false;
            memcpy(dst + o, src + i, cnt);
            i += cnt;
            o += cnt;
        } else {
            size_t cnt = 257u - (size_t)ctrl;
            if (i >= src_len || o + cnt > expected_len) return false;
            uint8_t val = src[i++];
            memset(dst + o, val, cnt);
            o += cnt;
        }
    }
    return (o == expected_len);
}

/* ---- Native .pzr format (24-byte LE header + PackBits RLE payload) ---- */

#define PZR_HEADER_SIZE 24u

bool pz_io_save_pzr(const PZ_Canvas *pc, const char *path) {
    if (!pc || !pc->ink || !path || !path[0]) return false;
    size_t raw_len = (size_t)pc->w * (size_t)pc->h;
    size_t rle_cap = raw_len + (raw_len / 64u) + 64u;
    uint8_t *buf = (uint8_t *)malloc(PZR_HEADER_SIZE + rle_cap);
    if (!buf) return false;

    size_t rle_len = rle_encode(pc->ink, raw_len, buf + PZR_HEADER_SIZE, rle_cap);
    if (rle_len == 0) {
        free(buf);
        return false;
    }

    memcpy(buf, "PZR1", 4);
    wr_u16_le(buf + 4, (uint16_t)pc->w);
    wr_u16_le(buf + 6, (uint16_t)pc->h);
    buf[8] = (uint8_t)pc->bg;
    buf[9] = pc->brush_idx;
    buf[10] = pc->tone_idx;
    buf[11] = 0u;
    wr_u32_le(buf + 12, (uint32_t)rle_len);
    uint32_t crc = crc32_update(0xFFFFFFFFu, buf, 16);
    crc = ~crc32_update(crc, buf + PZR_HEADER_SIZE, rle_len);
    wr_u32_le(buf + 16, crc);
    wr_u32_le(buf + 20, 0u);

    bool ok = write_file_atomic(path, buf, PZR_HEADER_SIZE + rle_len);
    free(buf);
    return ok;
}

static bool read_pzr_file(const char *path, uint8_t **out_buf, size_t *out_size,
                          int *out_w, int *out_h, PZ_BgTemplate *out_bg,
                          uint8_t *out_brush, uint8_t *out_tone, uint32_t *out_rle_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    if (sz < (long)PZR_HEADER_SIZE || sz > 32L * 1024L * 1024L) {
        fclose(f);
        return false;
    }
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    if (!buf) {
        fclose(f);
        return false;
    }
    if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        free(buf);
        fclose(f);
        return false;
    }
    fclose(f);

    if (memcmp(buf, "PZR1", 4) != 0) {
        free(buf);
        return false;
    }
    int w = (int)rd_u16_le(buf + 4);
    int h = (int)rd_u16_le(buf + 6);
    uint8_t bg = buf[8];
    uint8_t brush = buf[9];
    uint8_t tone = buf[10];
    uint32_t rle_len = rd_u32_le(buf + 12);
    uint32_t saved_crc = rd_u32_le(buf + 16);

    if (w < 16 || h < 16 || w > PZ_MAX_DIM || h > PZ_MAX_DIM || bg >= PZ_BG_COUNT ||
        PZR_HEADER_SIZE + (size_t)rle_len != (size_t)sz) {
        free(buf);
        return false;
    }
    uint32_t crc = crc32_update(0xFFFFFFFFu, buf, 16);
    crc = ~crc32_update(crc, buf + PZR_HEADER_SIZE, rle_len);
    if (crc != saved_crc) {
        free(buf);
        return false;
    }

    *out_buf = buf;
    *out_size = (size_t)sz;
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
    if (out_bg) *out_bg = (PZ_BgTemplate)bg;
    if (out_brush) *out_brush = (brush <= 3u) ? brush : 1u;
    if (out_tone) *out_tone = (tone <= 3u) ? tone : 0u;
    if (out_rle_len) *out_rle_len = rle_len;
    return true;
}

bool pz_io_load_pzr_header(const char *path, PZ_DocEntry *out) {
    if (!path || !out) return false;
    memset(out, 0, sizeof(*out));
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    uint8_t hdr[PZR_HEADER_SIZE];
    size_t got = fread(hdr, 1, sizeof(hdr), f);
    fclose(f);
    if (got != sizeof(hdr) || memcmp(hdr, "PZR1", 4) != 0) return false;
    int w = (int)rd_u16_le(hdr + 4);
    int h = (int)rd_u16_le(hdr + 6);
    uint8_t bg = hdr[8];
    if (w < 16 || h < 16 || w > PZ_MAX_DIM || h > PZ_MAX_DIM || bg >= PZ_BG_COUNT) return false;
    out->w = w;
    out->h = h;
    out->bg = (PZ_BgTemplate)bg;
    const char *slash = strrchr(path, '/');
    const char *bslash = strrchr(path, '\\');
    const char *base = path;
    if (slash && slash + 1 > base) base = slash + 1;
    if (bslash && bslash + 1 > base) base = bslash + 1;
    snprintf(out->name, sizeof(out->name), "%s", base);
    pz_io_doc_label(out->name, out->label, sizeof(out->label));
    return true;
}

bool pz_io_load_pzr(PZ_Canvas *pc, const char *path) {
    if (!pc || !pc->ink || !path || !path[0]) return false;
    uint8_t *buf = NULL;
    size_t sz = 0;
    int w = 0, h = 0;
    PZ_BgTemplate bg = PZ_BG_DOTS;
    uint8_t brush = 1, tone = 0;
    uint32_t rle_len = 0;
    if (!read_pzr_file(path, &buf, &sz, &w, &h, &bg, &brush, &tone, &rle_len)) return false;

    size_t raw_len = (size_t)w * (size_t)h;
    uint8_t *raw = (uint8_t *)malloc(raw_len);
    if (!raw) {
        free(buf);
        return false;
    }
    bool ok = rle_decode(buf + PZR_HEADER_SIZE, rle_len, raw, raw_len);
    free(buf);
    if (!ok) {
        free(raw);
        return false;
    }

    pz_canvas_clear_history(pc);
    pc->op_active = false;
    pc->op_has_dirty = false;
    pz_canvas_import_ink(pc, raw, w, h);
    pc->bg = bg;
    pc->brush_idx = brush;
    pc->tone_idx = tone;
    free(raw);
    return true;
}

bool pz_io_load_pzr_thumb(const char *path, uint8_t *dst, int tw, int th) {
    if (!path || !dst || tw <= 0 || th <= 0) return false;
    memset(dst, 0xFF, (size_t)tw * (size_t)th);
    uint8_t *buf = NULL;
    size_t sz = 0;
    int w = 0, h = 0;
    PZ_BgTemplate bg = PZ_BG_DOTS;
    uint32_t rle_len = 0;
    if (!read_pzr_file(path, &buf, &sz, &w, &h, &bg, NULL, NULL, &rle_len)) return false;

    size_t raw_len = (size_t)w * (size_t)h;
    uint8_t *raw = (uint8_t *)malloc(raw_len);
    if (!raw) {
        free(buf);
        return false;
    }
    bool ok = rle_decode(buf + PZR_HEADER_SIZE, rle_len, raw, raw_len);
    free(buf);
    if (!ok) {
        free(raw);
        return false;
    }

    /* Preserve source aspect ratio inside (tw x th) with subtle outer mat */
    memset(dst, 0xEC, (size_t)tw * (size_t)th);
    double sx_f = (double)tw / (double)w;
    double sy_f = (double)th / (double)h;
    double scale = (sx_f < sy_f) ? sx_f : sy_f;
    int dw = (int)(w * scale + 0.5);
    int dh = (int)(h * scale + 0.5);
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    if (dw > tw) dw = tw;
    if (dh > th) dh = th;
    int ox = (tw - dw) / 2;
    int oy = (th - dh) / 2;

    /* Area-min sampling preserves thin black strokes clearly in small thumbnails */
    for (int ty = 0; ty < dh; ty++) {
        int sy0 = (ty * h) / dh;
        int sy1 = ((ty + 1) * h) / dh;
        if (sy1 <= sy0) sy1 = sy0 + 1;
        if (sy1 > h) sy1 = h;
        for (int tx = 0; tx < dw; tx++) {
            int sx0 = (tx * w) / dw;
            int sx1 = ((tx + 1) * w) / dw;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            if (sx1 > w) sx1 = w;
            uint8_t min_v = 0xFFu;
            for (int sy = sy0; sy < sy1; sy++) {
                const uint8_t *row = raw + sy * w;
                for (int sx = sx0; sx < sx1; sx++) {
                    if (row[sx] < min_v) min_v = row[sx];
                }
            }
            dst[(oy + ty) * tw + (ox + tx)] = min_v;
        }
    }
    free(raw);
    return true;
}

/* ---- Gallery listing ---- */

static int cmp_doc_desc(const void *a, const void *b) {
    const PZ_DocEntry *da = (const PZ_DocEntry *)a;
    const PZ_DocEntry *db = (const PZ_DocEntry *)b;
    return strcmp(db->name, da->name);
}

int pz_io_list_docs(const char *dir, PZ_DocEntry *out, int max_out) {
    if (!dir || !out || max_out <= 0) return 0;
    DIR *dp = opendir(dir);
    if (!dp) return 0;

    int count = 0;
    struct dirent *ent;
    while ((ent = readdir(dp)) != NULL && count < max_out) {
        if (!pz_io_valid_doc_name(ent->d_name)) continue;
        char full[512];
        snprintf(full, sizeof(full), "%s/%s", dir, ent->d_name);
        PZ_DocEntry item;
        if (pz_io_load_pzr_header(full, &item)) {
            out[count++] = item;
        }
    }
    closedir(dp);
    if (count > 1) {
        qsort(out, (size_t)count, sizeof(PZ_DocEntry), cmp_doc_desc);
    }
    return count;
}

bool pz_io_delete_doc(const char *dir, const char *name) {
    if (!dir || !pz_io_valid_doc_name(name)) return false;
    char full[512];
    snprintf(full, sizeof(full), "%s/%s", dir, name);
    return (remove(full) == 0);
}

/* ---- Pure-C 8-bit grayscale PNG writer (RFC 1950 stored DEFLATE) ---- */

static size_t append_png_chunk(uint8_t *dst, const char tag[4], const uint8_t *data, size_t len) {
    wr_u32_be(dst, (uint32_t)len);
    memcpy(dst + 4, tag, 4);
    if (len > 0) memcpy(dst + 8, data, len);
    uint32_t crc = crc32_calc(dst + 4, 4u + len);
    wr_u32_be(dst + 8 + len, crc);
    return 12u + len;
}

bool pz_io_export_png(const PZ_Canvas *pc, const char *path) {
    if (!pc || !pc->ink || !path || !path[0]) return false;
    size_t row_bytes = 1u + (size_t)pc->w;
    size_t raw_len = row_bytes * (size_t)pc->h;
    uint8_t *raw = (uint8_t *)malloc(raw_len);
    if (!raw) return false;

    for (int y = 0; y < pc->h; y++) {
        uint8_t *row = raw + (size_t)y * row_bytes;
        row[0] = 0u; /* PNG filter: None */
        const uint8_t *irow = pc->ink + y * pc->w;
        for (int x = 0; x < pc->w; x++) {
            uint8_t v = irow[x];
            row[1 + x] = (v == PZ_INK_EMPTY) ? pz_template_pixel(x, y, pc->w, pc->h, pc->bg) : v;
        }
    }

    /* Zlib header (2) + stored blocks (5 bytes overhead each <= 65535) + Adler-32 (4) */
    size_t num_blocks = (raw_len + 65534u) / 65535u;
    if (num_blocks == 0) num_blocks = 1u;
    size_t idat_len = 2u + raw_len + num_blocks * 5u + 4u;
    size_t png_cap = 8u + (12u + 13u) + (12u + idat_len) + 12u;

    uint8_t *idat = (uint8_t *)malloc(idat_len);
    uint8_t *png = (uint8_t *)malloc(png_cap);
    if (!idat || !png) {
        free(raw);
        free(idat);
        free(png);
        return false;
    }

    /* Build stored-block zlib stream */
    size_t zp = 0;
    idat[zp++] = 0x78u;
    idat[zp++] = 0x01u;
    size_t rem = raw_len;
    size_t off = 0;
    while (rem > 0 || off == 0) {
        uint16_t blk = (rem > 65535u) ? 65535u : (uint16_t)rem;
        bool is_last = (rem <= 65535u);
        idat[zp++] = is_last ? 0x01u : 0x00u;
        wr_u16_le(idat + zp, blk);
        wr_u16_le(idat + zp + 2, (uint16_t)(~blk));
        zp += 4u;
        if (blk > 0) {
            memcpy(idat + zp, raw + off, blk);
            zp += blk;
            off += blk;
            rem -= blk;
        }
        if (is_last) break;
    }
    uint32_t adler = adler32_update(1u, raw, raw_len);
    wr_u32_be(idat + zp, adler);
    zp += 4u;
    free(raw);

    /* Assemble PNG chunks */
    static const uint8_t sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    size_t pp = 0;
    memcpy(png + pp, sig, 8);
    pp += 8;

    uint8_t ihdr[13];
    wr_u32_be(ihdr, (uint32_t)pc->w);
    wr_u32_be(ihdr + 4, (uint32_t)pc->h);
    ihdr[8] = 8u;  /* bit depth */
    ihdr[9] = 0u;  /* color type: grayscale */
    ihdr[10] = 0u; /* compression: deflate */
    ihdr[11] = 0u; /* filter: adaptive */
    ihdr[12] = 0u; /* interlace: none */
    pp += append_png_chunk(png + pp, "IHDR", ihdr, 13);
    pp += append_png_chunk(png + pp, "IDAT", idat, zp);
    pp += append_png_chunk(png + pp, "IEND", NULL, 0);
    free(idat);

    bool ok = write_file_atomic(path, png, pp);
    free(png);
    return ok;
}
