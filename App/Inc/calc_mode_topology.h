#ifndef CALC_MODE_TOPOLOGY_H
#define CALC_MODE_TOPOLOGY_H
#include <stdbool.h>
#include "app_common.h"  /* CalcMode_t, MODE_COUNT */

/** True if @p to is a mode the calculator can be in (not the MODE_COUNT sentinel or beyond). */
static inline bool CalcMode_IsValidTransition(CalcMode_t to)
{
    return (unsigned)to < (unsigned)MODE_COUNT;
}

#endif /* CALC_MODE_TOPOLOGY_H */
