/* backlight_seq.h — AW9364 pulse-count sequence and the user's brightness
 * levels (pure logic, host-tested). All rules from IC_GUIDE §6 (Timing,
 * Gotchas, Firmware rules 1, 2 and 7). Used by App/HW/Display/backlight.c
 * and by bringup/. */
#ifndef BACKLIGHT_SEQ_H
#define BACKLIGHT_SEQ_H

#include <stdint.h>
#include <stdbool.h>

/* n = rising edges since shutdown: 1 = brightest (20 mA/ch), 16 = dimmest.
 * Never fewer than 4: n = 1–3 can push the four LEDs past the panel's 80 mA
 * [IC_GUIDE §6 Gotchas "Full brightness can over-drive the panel",
 * Firmware rule 2]. */
#define BL_EDGES_MIN 4
#define BL_EDGES_MAX 16

#define BL_T_SHUTDOWN_US   3000u  /* EN low ≥ 2.5 ms resets the count (T_SHDN) */
#define BL_T_FIRST_HIGH_US 60u    /* first high ≥ 50 µs (T_ON > 20 µs, IC_GUIDE asks 50) */
#define BL_T_LOW_US        2u     /* each low 2 µs: ≥ 0.5 µs, far under 500 µs */
#define BL_T_HIGH_US       2u     /* each high ≥ 0.5 µs */

typedef struct {
    void (*pin)(void *ctx, bool high);         /* drive EN; return once it reads back */
    void (*delay_us)(void *ctx, uint32_t us);
    void (*irq_off)(void *ctx);
    void (*irq_on)(void *ctx);
    void *ctx;
} bl_io_t;

bool bl_edges_valid(int edges);

/* The user's brightness, 0 (dimmest) to 9 (brightest), as an edge count.
 * The AW9364's steps are linear in current and the eye is closer to
 * logarithmic, so the levels are spread toward the dim end: 16, 15, 14, 13,
 * 12, 11, 10, 8, 6, 4 [IC_GUIDE §6 "Brightness steps", Firmware rule 7].
 * Out-of-range levels are clamped. */
#define BL_LEVELS 10
int bl_level_edges(int level);

/* Full set from off: low ≥ 2.5 ms → high ≥ 50 µs → (n − 1) × [critical
 * section: low 2 µs, high] → leave high. Returns false (and touches nothing)
 * if n is outside 4…16. [IC_GUIDE §6 Firmware rules 1, 2 and 4; Gotchas
 * "An interrupt inside a low phase can turn the backlight off"]. */
bool bl_set_from_off(const bl_io_t *io, int edges);

/* EN low: the chip shuts down after 0.8–2.5 ms and draws ≤ 1 µA. */
void bl_off(const bl_io_t *io);

/* Approximate current for n edges, typical and worst case, in mA × 100
 * (IC_GUIDE §6 "Brightness steps": I = 20 − 1.25 × (n − 1) mA per channel,
 * four channels, worst case × 1.175). */
uint32_t bl_total_ma_x100(int edges, bool worst);

#endif
