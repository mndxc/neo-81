# Host tests for the bring-up firmware's pure logic (no hardware, no ARM toolchain).
#   cmake -S bringup/tests -B bringup/build-tests && cmake --build bringup/build-tests
#   ctest --test-dir bringup/build-tests --output-on-failure
cmake_minimum_required(VERSION 3.20)
project(neo81_bringup_tests C)
set(CMAKE_C_STANDARD 11)
enable_testing()

set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../src)

function(bringup_test name)
  add_executable(${name} ${name}.c ${ARGN})
  target_include_directories(${name} PRIVATE ${SRC} ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_options(${name} PRIVATE -Wall -Wextra -Werror)
  add_test(NAME ${name} COMMAND ${name})
endfunction()

bringup_test(test_rev_policy   ${SRC}/rev_policy.c)
bringup_test(test_bq25895      ${SRC}/bq25895_regs.c ${SRC}/i2c_timing.c)
bringup_test(test_backlight    ${SRC}/backlight_seq.c)
bringup_test(test_lcd_logic    ${SRC}/lcd_logic.c)
bringup_test(test_keypad_logic ${SRC}/keypad_logic.c)
bringup_test(test_qspi_logic   ${SRC}/qspi_logic.c)
