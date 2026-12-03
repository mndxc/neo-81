/* backlight_seq.c — see backlight_seq.h. Pure: runs on the host too. */
#include "backlight_seq.h"

bool bl_edges_valid(int edges)
{
    return edges >= BL_EDGES_MIN && edges <= BL_EDGES_MAX;
}

int bl_level_edges(int level)
{
    static const int8_t edges[BL_LEVELS] = {16, 15, 14, 13, 12, 11, 10, 8, 6, 4};
    if (level < 0) level = 0;
    if (level >= BL_LEVELS) level = BL_LEVELS - 1;
    return edges[level];
}

bool bl_set_from_off(const bl_io_t *io, int edges)
{
    if (!bl_edges_valid(edges)) return false;

    io->pin(io->ctx, false);                  /* shutdown: count back to 0 */
    io->delay_us(io->ctx, BL_T_SHUTDOWN_US);
    io->pin(io->ctx, true);                   /* edge 1 */
    io->delay_us(io->ctx, BL_T_FIRST_HIGH_US);
    for (int i = 1; i < edges; i++) {
        /* Only the low phase has a maximum (500 µs), so only it is guarded. */
        io->irq_off(io->ctx);
        io->pin(io->ctx, false);
        io->delay_us(io->ctx, BL_T_LOW_US);
        io->pin(io->ctx, true);               /* edge i + 1 */
        io->irq_on(io->ctx);
        io->delay_us(io->ctx, BL_T_HIGH_US);
    }
    return true;                              /* EN stays high: level holds */
}

void bl_off(const bl_io_t *io)
{
    io->pin(io->ctx, false);
}

uint32_t bl_total_ma_x100(int edges, bool worst)
{
    if (edges < 1 || edges > 16) return 0;
    uint32_t per_ch_x100 = 2000u - 125u * (uint32_t)(edges - 1);   /* mA × 100 */
    uint32_t total       = 4u * per_ch_x100;
    return worst ? (total * 1175u + 500u) / 1000u : total;
}
