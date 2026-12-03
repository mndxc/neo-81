/**
 * @file    fuzz_driver.c
 * @brief   Runs a fuzz target without libFuzzer, so every compiler can.
 *
 *   fuzz_<name> [iterations] [seed]
 *
 * Feeds the target its seed inputs, then `iterations` random inputs built by
 * splicing tokens from its dictionary with random bytes. Deterministic for
 * a given seed. With clang, -DFUZZ=ON builds the same targets against
 * libFuzzer instead, for coverage-guided runs.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

/* Each target's seeds and dictionary, from fuzz_dict_<name>.c */
extern const char *const k_fuzz_seeds[];
extern const char *const k_fuzz_dict[];

static uint32_t rng_state;
static uint32_t rng(void)            /* xorshift32 */
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

int main(int argc, char **argv)
{
    long iterations = (argc > 1) ? strtol(argv[1], NULL, 10) : 20000;
    rng_state       = (argc > 2) ? (uint32_t)strtoul(argv[2], NULL, 10) : 0x81u;
    if (rng_state == 0) rng_state = 1;

    size_t n_dict = 0;
    while (k_fuzz_dict[n_dict] != NULL)
        n_dict++;

    for (size_t i = 0; k_fuzz_seeds[i] != NULL; i++)
        LLVMFuzzerTestOneInput((const uint8_t *)k_fuzz_seeds[i], strlen(k_fuzz_seeds[i]));

    static uint8_t buf[4096];
    for (long it = 0; it < iterations; it++) {
        size_t len    = 0;
        size_t pieces = 1 + rng() % 24;
        for (size_t p = 0; p < pieces; p++) {
            const char *piece;
            char        raw[2] = {0, 0};
            if (rng() % 8 == 0) {             /* a random byte now and then */
                raw[0] = (char)(1 + rng() % 255);
                piece  = raw;
            } else {
                piece = k_fuzz_dict[rng() % n_dict];
            }
            size_t pl = strlen(piece);
            if (len + pl >= sizeof(buf)) break;
            memcpy(buf + len, piece, pl);
            len += pl;
        }
        LLVMFuzzerTestOneInput(buf, len);
    }
    printf("%ld inputs OK\n", iterations);
    return 0;
}
