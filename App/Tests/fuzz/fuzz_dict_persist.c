/* Seeds and dictionary for fuzz_persist: fragments of a saved block. */
#include <stddef.h>

const char *const k_fuzz_seeds[] = {"", "\xDE\xC0\x1C\xCA", NULL};

const char *const k_fuzz_dict[] = {
    "\xDE\xC0\x1C\xCA",          /* PERSIST_MAGIC, little-endian */
    "\x0A\0\0\0",                /* PERSIST_VERSION */
    "\xFF\xFF\xFF\xFF",
    "\x01",
    "\x7F",
    NULL,
};
