/* bq25895.h — charger over I²C1 (program 2). */
#ifndef BQ25895_H
#define BQ25895_H

#include <stdint.h>
#include <stdbool.h>
#include "bq25895_regs.h"

bool bq_init_bus(void);
bool bq_read(uint8_t reg, uint8_t *val);
bool bq_write(uint8_t reg, uint8_t val);
bool bq_read_all(uint8_t regs[BQ_NREGS]);

/* Boot: snapshot every register, then apply IC_GUIDE §2 Firmware rules 1–3. */
bool bq_boot(void);
bool bq_apply_rules(void);
void bq_print_dump(void);
void bq_print_boot_snapshot(void);
bool bq_set_charging(bool enable);
bool bq_adc_oneshot(void);
void bq_print_brief(void);     /* one line for "info" */

#endif
