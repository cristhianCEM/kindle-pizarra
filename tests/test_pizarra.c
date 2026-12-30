#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

int main(void) {
    test_version_defined();
    printf("PASS: %d checks (kindle-pizarra v%s scaffold)\n", g_checks, APP_VERSION);
    return 0;
}
