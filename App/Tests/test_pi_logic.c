/**
 * @file    test_pi_logic.c
 * @brief   The Pi's power state machine [IC_GUIDE §4 Firmware rules 1–7]
 *          and the charger's condition for starting it [rule 2].
 */

#include "unity.h"
#include "charger_logic.h"
#include "pi_logic.h"

void setUp(void) {}
void tearDown(void) {}

static pi_inputs_t idle(void)
{
    pi_inputs_t in = {.en_high = false, .heard = false, .power_ok = true, .low_battery = false};
    return in;
}

static pi_outputs_t run(pi_t *pi, const pi_inputs_t *in, uint32_t ms)
{
    pi_outputs_t out = {0};
    for (uint32_t t = 0; t < ms; t += 10)
        out = pi_step(pi, in, 10);
    return out;
}

static void test_boot_reads_pb0_first(void)
{
    pi_t pi;
    pi_boot(&pi, true);
    TEST_ASSERT_EQUAL_INT_MESSAGE(PI_RUNNING, pi.state, "a Pi that survived the MCU reset");
    pi_inputs_t in   = idle();
    in.en_high       = true;
    pi_outputs_t out = pi_step(&pi, &in, 10);
    TEST_ASSERT_EQUAL_INT_MESSAGE(PB0_INPUT, out.pb0, "left an input: the Pi holds itself");
    TEST_ASSERT_TRUE_MESSAGE(out.uart_on, "UART reopened");
    pi_boot(&pi, false);
    TEST_ASSERT_EQUAL_INT(PI_OFF, pi.state);
    out = pi_step(&pi, &in, 10);
    TEST_ASSERT_FALSE_MESSAGE(out.uart_on, "off: PA2/PA3 analog");
}

static void test_start_drives_pb0_then_releases_it(void)
{
    pi_t pi;
    pi_boot(&pi, false);
    pi_inputs_t in   = idle();
    in.want_on       = true;
    pi_outputs_t out = pi_step(&pi, &in, 10);
    TEST_ASSERT_EQUAL_INT(PB0_HIGH, out.pb0);
    TEST_ASSERT_TRUE_MESSAGE(out.uart_on, "UART before PB0 rises [rule 2]");
    in.want_on = false;
    in.en_high = true;
    out        = run(&pi, &in, PI_BOOT_HOLD_MS);
    TEST_ASSERT_EQUAL_INT(PI_RUNNING, pi.state);
    TEST_ASSERT_EQUAL_INT_MESSAGE(PB0_INPUT, out.pb0, "released after ≈ 1 s [rule 3]");
}

static void test_an_answer_ends_the_hold_early(void)
{
    pi_t pi;
    pi_boot(&pi, false);
    pi_inputs_t in = idle();
    in.want_on     = true;
    pi_step(&pi, &in, 10);
    in.heard   = true;
    in.en_high = true;
    pi_step(&pi, &in, 10);
    TEST_ASSERT_EQUAL_INT(PI_RUNNING, pi.state);
}

static void test_no_start_without_power(void)
{
    pi_t pi;
    pi_boot(&pi, false);
    pi_inputs_t in = idle();
    in.want_on     = true;
    in.power_ok    = false;
    TEST_ASSERT_EQUAL_INT(PB0_INPUT, run(&pi, &in, 500).pb0);
    TEST_ASSERT_EQUAL_INT(PI_OFF, pi.state);
}

static void test_shutdown_asks_then_waits_for_the_pi(void)
{
    pi_t pi;
    pi_boot(&pi, true);
    pi_inputs_t in   = idle();
    in.en_high       = true;
    in.want_off      = true;
    pi_outputs_t out = pi_step(&pi, &in, 10);
    TEST_ASSERT_TRUE_MESSAGE(out.send_shutdown, "asked over the UART [rule 4]");
    TEST_ASSERT_EQUAL_INT_MESSAGE(PB0_INPUT, out.pb0, "not forced");
    out = pi_step(&pi, &in, 10);
    TEST_ASSERT_FALSE_MESSAGE(out.send_shutdown, "asked once");
    in.en_high = false; /* it halted and dropped GPIO4 */
    out        = pi_step(&pi, &in, 10);
    TEST_ASSERT_EQUAL_INT(PI_OFF, pi.state);
    TEST_ASSERT_FALSE(out.uart_on);
}

static void test_hung_pi_is_forced_off(void)
{
    pi_t pi;
    pi_boot(&pi, true);
    pi_inputs_t in   = idle();
    in.en_high       = true;
    in.want_off      = true;
    pi_outputs_t out = run(&pi, &in, PI_STOP_TIMEOUT_MS + 10);
    TEST_ASSERT_EQUAL_INT_MESSAGE(PB0_LOW, out.pb0, "still on after 30 s: force off [rule 4]");
    in.en_high = false;
    run(&pi, &in, PI_FORCE_LOW_MS + 10);
    TEST_ASSERT_EQUAL_INT(PI_OFF, pi.state);
}

/* Forcing off holds PB0 low for the full PI_FORCE_LOW_MS, and ends only once
 * EN reads low too [rule 4]: a Pi that drops EN at once still gets the whole
 * pulse, and one whose EN stays high is never reported off. */
static void test_force_off_pulse_is_held_until_en_drops(void)
{
    pi_t pi;
    pi_boot(&pi, true);
    pi_inputs_t in = idle();
    in.en_high     = true;
    in.want_off    = true;
    run(&pi, &in, PI_STOP_TIMEOUT_MS + 10);
    TEST_ASSERT_EQUAL_INT(PI_FORCING_OFF, pi.state);

    in.en_high       = false; /* EN falls at once */
    pi_outputs_t out = run(&pi, &in, PI_FORCE_LOW_MS - 10);
    TEST_ASSERT_EQUAL_INT_MESSAGE(PB0_LOW, out.pb0, "the pulse isn't cut short");
    run(&pi, &in, 10);
    TEST_ASSERT_EQUAL_INT_MESSAGE(PI_OFF, pi.state, "off at PI_FORCE_LOW_MS exactly");

    pi_boot(&pi, true);
    in.en_high = true;
    run(&pi, &in, PI_STOP_TIMEOUT_MS + 10 + PI_FORCE_LOW_MS * 3);
    TEST_ASSERT_EQUAL_INT_MESSAGE(PI_FORCING_OFF, pi.state, "EN still high: not off");
}

static void test_low_battery_shuts_it_down_but_an_unknown_reading_does_not(void)
{
    pi_t pi;
    pi_boot(&pi, true);
    pi_inputs_t in = idle();
    in.en_high     = true;
    in.power_ok    = false; /* no reading yet after the MCU reset */
    pi_step(&pi, &in, 10);
    TEST_ASSERT_EQUAL_INT_MESSAGE(PI_RUNNING, pi.state, "not shut down for want of a reading");
    in.low_battery   = true;
    pi_outputs_t out = pi_step(&pi, &in, 10);
    TEST_ASSERT_TRUE_MESSAGE(out.send_shutdown, "at the warning [rule 7]");
}

static void test_pi_that_halts_by_itself(void)
{
    pi_t pi;
    pi_boot(&pi, true);
    pi_inputs_t in = idle();
    pi_step(&pi, &in, 10); /* en low: sudo poweroff on the Pi */
    TEST_ASSERT_EQUAL_INT(PI_OFF, pi.state);
}

static void test_charger_condition_for_the_pi(void)
{
    TEST_ASSERT_TRUE(charger_pi_power_ok(true, 1500, false, 0));
    TEST_ASSERT_FALSE_MESSAGE(charger_pi_power_ok(true, 100, true, 4000), "USB at 100 mA: can't tell a cell");
    TEST_ASSERT_TRUE(charger_pi_power_ok(false, 0, true, 3700));
    TEST_ASSERT_FALSE(charger_pi_power_ok(false, 0, true, 3550));
    TEST_ASSERT_FALSE(charger_pi_power_ok(false, 0, false, 0));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_boot_reads_pb0_first);
    RUN_TEST(test_start_drives_pb0_then_releases_it);
    RUN_TEST(test_an_answer_ends_the_hold_early);
    RUN_TEST(test_no_start_without_power);
    RUN_TEST(test_shutdown_asks_then_waits_for_the_pi);
    RUN_TEST(test_hung_pi_is_forced_off);
    RUN_TEST(test_force_off_pulse_is_held_until_en_drops);
    RUN_TEST(test_low_battery_shuts_it_down_but_an_unknown_reading_does_not);
    RUN_TEST(test_pi_that_halts_by_itself);
    RUN_TEST(test_charger_condition_for_the_pi);
    return UNITY_END();
}
