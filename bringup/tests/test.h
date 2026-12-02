/* test.h — minimal soft-fail test macros (same style as App/Tests). */
#ifndef BRINGUP_TEST_H
#define BRINGUP_TEST_H

#include <stdio.h>
#include <string.h>

static int g_pass, g_fail;

#define EXPECT_EQ(a, b, msg) do { long long _a = (long long)(a), _b = (long long)(b); \
    if (_a == _b) g_pass++; \
    else { g_fail++; printf("FAIL [%s:%d] %s: got %lld, expected %lld\n", __FILE__, __LINE__, (msg), _a, _b); } \
} while (0)
#define EXPECT_TRUE(e, msg)  EXPECT_EQ(!!(e), 1, msg)
#define EXPECT_FALSE(e, msg) EXPECT_EQ(!!(e), 0, msg)
#define EXPECT_STREQ(a, b, msg) do { \
    if (strcmp((a), (b)) == 0) g_pass++; \
    else { g_fail++; printf("FAIL [%s:%d] %s: got \"%s\", expected \"%s\"\n", __FILE__, __LINE__, (msg), (a), (b)); } \
} while (0)
#define TEST_DONE() do { printf("%s: %d passed, %d failed\n", __FILE__, g_pass, g_fail); \
    return g_fail ? 1 : 0; } while (0)

#endif
