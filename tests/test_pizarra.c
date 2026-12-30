#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pz_canvas.h"
#include "pz_io.h"

#ifndef APP_VERSION
#define APP_VERSION "0.1.0"
#endif

static int g_checks = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        g_checks++;                                                              \
        if (!(cond)) {                                                           \
            fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #cond);    \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

static void test_version_defined(void) {
    CHECK(strlen(APP_VERSION) >= 5);
    CHECK(strchr(APP_VERSION, '.') != NULL);
}

static void test_canvas_stroke_and_erase(void) {
    PZ_Canvas c;
    CHECK(pz_canvas_init(&c, 200, 160));
    CHECK(pz_canvas_is_empty(&c));

    /* Draw diagonal stroke inside undoable op */
    CHECK(pz_canvas_begin_op(&c));
    SK_Rect sr = pz_canvas_stroke_to(&c, 10, 10, 100, 100, 3, pz_tone_value(0));
    CHECK(sr.w > 80 && sr.h > 80);
    SK_Rect dr = { 0, 0, 0, 0 };
    CHECK(pz_canvas_commit_op(&c, &dr));
    CHECK(!pz_canvas_is_empty(&c));
    CHECK(c.ink[55 * c.w + 55] == 0x00u);
    CHECK(c.ink[10 * c.w + 10] == 0x00u);
    CHECK(pz_canvas_can_undo(&c));
    CHECK(!pz_canvas_can_redo(&c));

    /* Erase middle reveals transparent PZ_INK_EMPTY (template stays intact!) */
    CHECK(pz_canvas_begin_op(&c));
    pz_canvas_stamp_disk(&c, 55, 55, 8, PZ_INK_EMPTY);
    CHECK(pz_canvas_commit_op(&c, &dr));
    CHECK(c.ink[55 * c.w + 55] == PZ_INK_EMPTY);
    CHECK(c.ink[10 * c.w + 10] == 0x00u);

    /* Undo erase -> stroke returns */
    CHECK(pz_canvas_undo(&c, &dr));
    CHECK(c.ink[55 * c.w + 55] == 0x00u);
    CHECK(pz_canvas_can_redo(&c));

    /* Undo stroke -> canvas empty again */
    CHECK(pz_canvas_undo(&c, &dr));
    CHECK(pz_canvas_is_empty(&c));
    CHECK(!pz_canvas_can_undo(&c));

    /* Redo stroke -> stroke restored */
    CHECK(pz_canvas_redo(&c, &dr));
    CHECK(c.ink[55 * c.w + 55] == 0x00u);

    pz_canvas_free(&c);
}

static void test_shapes_and_watertight_fill(void) {
    PZ_Canvas c;
    CHECK(pz_canvas_init(&c, 200, 160));

    /* Draw closed rectangle outline */
    CHECK(pz_canvas_begin_op(&c));
    pz_canvas_draw_rect(&c, 30, 30, 90, 80, 2, pz_tone_value(0));
    SK_Rect dr;
    CHECK(pz_canvas_commit_op(&c, &dr));

    /* Fill inside rectangle with medium gray; must NOT leak outside */
    CHECK(pz_canvas_begin_op(&c));
    SK_Rect fr;
    CHECK(pz_canvas_fill(&c, 60, 55, pz_tone_value(2), &fr));
    CHECK(pz_canvas_commit_op(&c, &dr));
    CHECK(c.ink[55 * c.w + 60] == pz_tone_value(2));
    CHECK(c.ink[10 * c.w + 10] == PZ_INK_EMPTY);
    CHECK(c.ink[120 * c.w + 120] == PZ_INK_EMPTY);

    /* Fill inside same color must be a no-op */
    CHECK(pz_canvas_begin_op(&c));
    CHECK(!pz_canvas_fill(&c, 60, 55, pz_tone_value(2), &fr));
    CHECK(!pz_canvas_commit_op(&c, &dr));

    /* Circle + undoable clear */
    CHECK(pz_canvas_begin_op(&c));
    pz_canvas_draw_circle(&c, 140, 80, 170, 80, 2, pz_tone_value(1));
    CHECK(pz_canvas_commit_op(&c, &dr));
    CHECK(c.ink[80 * c.w + 170] == pz_tone_value(1));

    CHECK(pz_canvas_begin_op(&c));
    pz_canvas_clear_ink(&c);
    CHECK(pz_canvas_commit_op(&c, &dr));
    CHECK(pz_canvas_is_empty(&c));

    /* Undo clear restores everything */
    CHECK(pz_canvas_undo(&c, &dr));
    CHECK(c.ink[55 * c.w + 60] == pz_tone_value(2));
    CHECK(c.ink[80 * c.w + 170] == pz_tone_value(1));

    pz_canvas_free(&c);
}

static void test_spray_and_extended_shapes(void) {
    PZ_Canvas c;
    CHECK(pz_canvas_init(&c, 260, 220));

    /* Airbrush scatters pixels deterministically and supports undo */
    CHECK(pz_canvas_begin_op(&c));
    SK_Rect sr = pz_canvas_spray_at(&c, 60, 60, 20, 0x00u);
    pz_canvas_spray_to(&c, 60, 60, 120, 60, 20, 0x00u);
    CHECK(sr.w > 30 && sr.h > 30);
    SK_Rect dr;
    CHECK(pz_canvas_commit_op(&c, &dr));
    int spray_px = 0;
    for (int i = 0; i < c.w * c.h; i++) {
        if (c.ink[i] == 0x00u) spray_px++;
    }
    CHECK(spray_px > 20);
    CHECK(pz_canvas_undo(&c, &dr));
    CHECK(pz_canvas_is_empty(&c));

    /* Test all 8 shapes with solid/dashed/dotted and none/solid/hatch */
    for (int sh = 0; sh < PZ_SHAPE_COUNT; sh++) {
        pz_canvas_reset_blank(&c);
        CHECK(pz_canvas_begin_op(&c));
        PZ_LineStyle ls = (PZ_LineStyle)(sh % PZ_LINE_COUNT);
        PZ_FillStyle fs = (PZ_FillStyle)(sh % PZ_FILL_COUNT);
        pz_canvas_draw_shape(&c, (PZ_ShapeKind)sh, ls, fs,
                             60, 60, 180, 150, 3, pz_tone_value(1));
        CHECK(pz_canvas_commit_op(&c, &dr));
        CHECK(!pz_canvas_is_empty(&c));
    }

    /* Solid-filled cloud with gray tone draws dark outline (0x00) and gray interior (0x8C) */
    pz_canvas_reset_blank(&c);
    pz_canvas_draw_shape(&c, PZ_SHAPE_CLOUD, PZ_LINE_SOLID, PZ_FILL_SOLID,
                         40, 40, 220, 160, 3, pz_tone_value(2));
    CHECK(c.ink[100 * c.w + 130] == pz_tone_value(2));
    bool saw_dark_border = false;
    for (int i = 0; i < c.w * c.h; i++) {
        if (c.ink[i] == 0x00u) saw_dark_border = true;
    }
    CHECK(saw_dark_border);

    /* Non-destructive preview for new shape kind (star + hatch) leaves ink empty */
    pz_canvas_reset_blank(&c);
    uint8_t dst[260 * 220];
    PZ_ShapePreview pv = {
        .active = true,
        .shape = PZ_SHAPE_STAR,
        .line_style = PZ_LINE_SOLID,
        .fill_style = PZ_FILL_HATCH,
        .x0 = 40, .y0 = 40,
        .x1 = 180, .y1 = 180,
        .radius = 2,
        .tone = 0x00u
    };
    pz_canvas_composite_rect(&c, &pv, dst, 260, 220, 260, 0, 0, (SK_Rect){ 0, 0, 260, 220 });
    CHECK(pz_canvas_is_empty(&c));
    int pv_ink = 0;
    for (int i = 0; i < 260 * 220; i++) {
        if (dst[i] == 0x00u) pv_ink++;
    }
    CHECK(pv_ink > 100);

    pz_canvas_free(&c);
}

static void test_template_and_preview_non_destructive(void) {
    PZ_Canvas c;
    CHECK(pz_canvas_init(&c, 220, 180));
    c.bg = PZ_BG_GRID;

    uint8_t dst[220 * 180];
    memset(dst, 0xAA, sizeof(dst));
    PZ_ShapePreview pv = {
        .active = true,
        .shape = PZ_SHAPE_LINE,
        .line_style = PZ_LINE_SOLID,
        .fill_style = PZ_FILL_NONE,
        .x0 = 20, .y0 = 20,
        .x1 = 120, .y1 = 20,
        .radius = 2,
        .tone = 0x00u
    };
    pz_canvas_composite_rect(&c, &pv, dst, 220, 180, 220, 0, 0, (SK_Rect){ 0, 0, 220, 180 });
    /* Preview pixel appears in composited dst but ink[] stays completely empty */
    CHECK(dst[20 * 220 + 70] == 0x00u);
    CHECK(c.ink[20 * 220 + 70] == PZ_INK_EMPTY);
    /* Grid line pixel visible in composite */
    CHECK(dst[0] < 0xFFu);

    /* Cancelling an active op restores exact prior pixels */
    CHECK(pz_canvas_begin_op(&c));
    pz_canvas_draw_line(&c, 0, 0, 100, 100, 3, 0x00u);
    CHECK(!pz_canvas_is_empty(&c));
    pz_canvas_cancel_op(&c);
    CHECK(pz_canvas_is_empty(&c));

    pz_canvas_free(&c);
}

static void test_history_limit_and_import(void) {
    PZ_Canvas c;
    CHECK(pz_canvas_init(&c, 128, 128));
    for (int i = 0; i < PZ_MAX_UNDO_STEPS + 6; i++) {
        CHECK(pz_canvas_begin_op(&c));
        pz_canvas_stamp_disk(&c, 10 + (i % 80), 20 + (i / 2), 2, 0x00u);
        SK_Rect dr;
        CHECK(pz_canvas_commit_op(&c, &dr));
    }
    CHECK(c.undo_count == PZ_MAX_UNDO_STEPS);

    /* Import smaller ink buffer -> centered without stretching */
    PZ_Canvas src;
    CHECK(pz_canvas_init(&src, 40, 40));
    src.ink[20 * 40 + 20] = 0x00u;
    pz_canvas_import_ink(&c, src.ink, src.w, src.h);
    CHECK(c.ink[64 * 128 + 64] == 0x00u);
    CHECK(c.ink[0] == PZ_INK_EMPTY);

    pz_canvas_free(&src);
    pz_canvas_free(&c);
}

static void test_io_roundtrip_and_png(void) {
    const char *dir = "build/test_pz_dir";
    /* Ensure clean test paths */
    remove("build/test_pz_dir/boceto_001.pzr");
    remove("build/test_pz_dir/boceto_002.pzr");
    remove("build/test_pz_dir/export_test.png");
    remove("build/test_pz_dir/settings.bin");

    /* Use pz_io_get_dir indirectly? We test explicit paths under build/ */
#ifdef _WIN32
    system("if not exist build\\test_pz_dir mkdir build\\test_pz_dir");
#else
    system("mkdir -p build/test_pz_dir");
#endif

    /* Filename validation rejects traversal */
    CHECK(pz_io_valid_doc_name("boceto_001.pzr"));
    CHECK(!pz_io_valid_doc_name("../evil.pzr"));
    CHECK(!pz_io_valid_doc_name("a/b.pzr"));
    CHECK(!pz_io_valid_doc_name("bad.txt"));

    char name[64], png_name[64], label[40];
    pz_io_make_doc_name(7, name, sizeof(name));
    CHECK(strcmp(name, "boceto_007.pzr") == 0);
    pz_io_doc_to_png_name(name, png_name, sizeof(png_name));
    CHECK(strcmp(png_name, "boceto_007.png") == 0);
    pz_io_doc_label(name, label, sizeof(label));
    CHECK(strcmp(label, "boceto_007") == 0);

    /* Settings roundtrip (v2: shape_kind, line_style, fill_style) + corruption check */
    PZ_Settings st;
    pz_settings_defaults(&st);
    st.contrast_mode = 1;
    st.refresh_mode = 2;
    st.default_bg = (uint8_t)PZ_BG_GRID;
    st.brush_idx = 3;
    st.tone_idx = 1;
    st.shape_kind = (uint8_t)PZ_SHAPE_CLOUD;
    st.line_style = (uint8_t)PZ_LINE_DASHED;
    st.fill_style = (uint8_t)PZ_FILL_HATCH;
    st.next_doc_seq = 42;
    CHECK(pz_settings_save(&st, "build/test_pz_dir/settings.bin"));

    PZ_Settings loaded;
    CHECK(pz_settings_load(&loaded, "build/test_pz_dir/settings.bin"));
    CHECK(loaded.contrast_mode == 1);
    CHECK(loaded.refresh_mode == 2);
    CHECK(loaded.default_bg == (uint8_t)PZ_BG_GRID);
    CHECK(loaded.brush_idx == 3);
    CHECK(loaded.tone_idx == 1);
    CHECK(loaded.shape_kind == (uint8_t)PZ_SHAPE_CLOUD);
    CHECK(loaded.line_style == (uint8_t)PZ_LINE_DASHED);
    CHECK(loaded.fill_style == (uint8_t)PZ_FILL_HATCH);
    CHECK(loaded.next_doc_seq == 42);

    /* Flip 1 byte in settings -> load must reject & restore defaults */
    FILE *cf = fopen("build/test_pz_dir/settings.bin", "r+b");
    CHECK(cf != NULL);
    fseek(cf, 5, SEEK_SET);
    fputc(0, cf);
    fclose(cf);
    CHECK(!pz_settings_load(&loaded, "build/test_pz_dir/settings.bin"));
    CHECK(loaded.next_doc_seq == 1);

    /* Create sketch (300x260 exercises multi-block stored DEFLATE > 65535 bytes!) */
    PZ_Canvas c;
    CHECK(pz_canvas_init(&c, 300, 260));
    c.bg = PZ_BG_GRID;
    c.brush_idx = 2;
    c.tone_idx = 1;
    pz_canvas_draw_rect(&c, 20, 20, 180, 160, 3, pz_tone_value(0));
    pz_canvas_draw_circle(&c, 220, 140, 260, 140, 2, pz_tone_value(2));
    pz_canvas_fill(&c, 100, 90, pz_tone_value(3), NULL);

    CHECK(pz_io_save_pzr(&c, "build/test_pz_dir/boceto_001.pzr"));
    CHECK(pz_io_save_pzr(&c, "build/test_pz_dir/boceto_002.pzr"));

    /* Load back into blank canvas & verify pixel-exact equality */
    PZ_Canvas c2;
    CHECK(pz_canvas_init(&c2, 300, 260));
    CHECK(pz_io_load_pzr(&c2, "build/test_pz_dir/boceto_001.pzr"));
    CHECK(c2.bg == PZ_BG_GRID);
    CHECK(c2.brush_idx == 2);
    CHECK(c2.tone_idx == 1);
    CHECK(memcmp(c.ink, c2.ink, (size_t)c.w * (size_t)c.h) == 0);

    /* Gallery listing descending + thumbnail + delete */
    PZ_DocEntry docs[8];
    int nd = pz_io_list_docs(dir, docs, 8);
    CHECK(nd == 2);
    CHECK(strcmp(docs[0].name, "boceto_002.pzr") == 0);
    CHECK(strcmp(docs[1].name, "boceto_001.pzr") == 0);
    CHECK(docs[0].w == 300 && docs[0].h == 260);

    uint8_t thumb[60 * 52];
    CHECK(pz_io_load_pzr_thumb("build/test_pz_dir/boceto_001.pzr", thumb, 60, 52));
    bool saw_dark = false;
    for (int i = 0; i < 60 * 52; i++) {
        if (thumb[i] == 0x00u) saw_dark = true;
    }
    CHECK(saw_dark);

    CHECK(pz_io_delete_doc(dir, "boceto_002.pzr"));
    CHECK(pz_io_list_docs(dir, docs, 8) == 1);

    /* Corrupt CRC in .pzr -> load must reject safely */
    FILE *pf = fopen("build/test_pz_dir/boceto_001.pzr", "r+b");
    CHECK(pf != NULL);
    fseek(pf, 24, SEEK_SET);
    int b = fgetc(pf);
    fseek(pf, 24, SEEK_SET);
    fputc(b ^ 0x55, pf);
    fclose(pf);
    CHECK(!pz_io_load_pzr(&c2, "build/test_pz_dir/boceto_001.pzr"));

    /* Export pure-C PNG (multi-block DEFLATE) */
    CHECK(pz_io_export_png(&c, "build/test_pz_dir/export_test.png"));

    pz_canvas_free(&c2);
    pz_canvas_free(&c);
}

int main(void) {
    test_version_defined();
    test_canvas_stroke_and_erase();
    test_shapes_and_watertight_fill();
    test_template_and_preview_non_destructive();
    test_history_limit_and_import();
    test_spray_and_extended_shapes();
    test_io_roundtrip_and_png();
    printf("PASS: %d checks (kindle-pizarra v%s)\n", g_checks, APP_VERSION);
    return 0;
}
