# Host tests for the Neo-81 firmware: plain C, no ARM toolchain needed.
#
#   cmake -S App/Tests -B build-tests
#   cmake --build build-tests
#   ctest --test-dir build-tests --output-on-failure
#
# Options:
#   -DCOVERAGE=ON   gcov instrumentation (report with gcovr)
#   -DSANITIZE=ON   AddressSanitizer + UndefinedBehaviorSanitizer, failing on the first report
#   -DFUZZ=ON       (clang) build the fuzz targets against libFuzzer as well:
#                   ./build-tests/libfuzz_calc -max_total_time=60
cmake_minimum_required(VERSION 3.22)
project(Neo81Tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(COVERAGE "Enable gcov branch coverage instrumentation" OFF)
option(SANITIZE "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(FUZZ "Also build libFuzzer binaries (clang only)" OFF)

set(APP ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(SRC ${APP}/Src)

set(NEO81_WARNINGS -Wall -Wextra -Wshadow -Wundef -Wstrict-prototypes -Wfloat-conversion -Wdouble-promotion -Werror)

enable_testing()

# Unity test framework (vendored, MIT): third_party/unity
set(UNITY_DIR ${APP}/../third_party/unity)
add_library(unity STATIC ${UNITY_DIR}/unity.c)
target_include_directories(unity PUBLIC ${UNITY_DIR})
target_compile_definitions(unity PUBLIC UNITY_INCLUDE_DOUBLE)

# neo81_test(<name> [CORE] [SOURCES <files...>])
#   Builds test_<name> from test_<name>.c plus the listed sources and registers
#   it with CTest. The sources are compiled exactly as for the firmware.
#   CORE: link the core library (neo81_core).
function(neo81_test name)
    cmake_parse_arguments(T "CORE" "" "SOURCES" ${ARGN})
    set(target test_${name})
    add_executable(${target} test_${name}.c ${T_SOURCES})
    target_include_directories(${target} PRIVATE
        ${APP}/Inc ${APP}/HW/Keypad ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_options(${target} PRIVATE ${NEO81_WARNINGS})
    target_link_libraries(${target} PRIVATE unity m)
    if(T_CORE)
        target_link_libraries(${target} PRIVATE neo81_core)
    endif()
    if(COVERAGE)
        target_compile_options(${target} PRIVATE --coverage)
        target_link_options(${target} PRIVATE --coverage)
    endif()
    neo81_sanitize(${target})
    add_test(NAME ${name} COMMAND ${target})
    # A hang is a failure: every suite finishes in well under a second.
    set_tests_properties(${name} PROPERTIES TIMEOUT 30)
endfunction()

# Sanitizer flags for a target, when SANITIZE is on.
function(neo81_sanitize target)
    if(SANITIZE)
        set(san -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
        target_compile_options(${target} PRIVATE ${san})
        target_link_options(${target} PRIVATE ${san})
    endif()
endfunction()

# neo81_fuzz(<name> [APP] [SOURCES <files...>])
#   fuzz/fuzz_<name>.c is the target (LLVMFuzzerTestOneInput) and
#   fuzz/fuzz_dict_<name>.c its seeds and dictionary. Always builds
#   fuzz_<name> with the portable driver and runs it as a test; with FUZZ=ON
#   also builds libfuzz_<name> against libFuzzer. APP: against the whole
#   calculator (neo81_app's and neo81_core's sources), as neo81_ui_test does.
function(neo81_fuzz name)
    cmake_parse_arguments(F "APP" "" "SOURCES" ${ARGN})
    if(F_APP)
        list(APPEND F_SOURCES ${NEO81_APP_SOURCES} ${CORE_SOURCES})
    endif()
    set(dir ${CMAKE_CURRENT_SOURCE_DIR}/fuzz)
    set(target fuzz_${name})
    add_executable(${target} ${dir}/fuzz_${name}.c ${dir}/fuzz_dict_${name}.c
                   ${dir}/fuzz_driver.c ${F_SOURCES})
    set(targets ${target})
    if(FUZZ)
        add_executable(lib${target} ${dir}/fuzz_${name}.c ${F_SOURCES})
        target_compile_options(lib${target} PRIVATE -fsanitize=fuzzer,address,undefined)
        target_link_options(lib${target} PRIVATE -fsanitize=fuzzer,address,undefined)
        list(APPEND targets lib${target})
    endif()
    foreach(t ${targets})
        target_include_directories(${t} PRIVATE ${APP}/Inc ${APP}/HW/Keypad ${CMAKE_CURRENT_SOURCE_DIR})
        target_compile_options(${t} PRIVATE ${NEO81_WARNINGS})
        target_link_libraries(${t} PRIVATE m)
        if(F_APP)
            target_link_libraries(${t} PRIVATE lvgl_host)
        endif()
    endforeach()
    neo81_sanitize(${target})
    add_test(NAME fuzz_${name} COMMAND ${target})
    set_tests_properties(fuzz_${name} PROPERTIES TIMEOUT 120)
endfunction()

# The core: the maths engine, variables, history, statistics, the expression
# buffer, the program executor. It is compiled with no LVGL on its include
# path, so a core file that reaches for the UI fails to build. It may call
# the platform interface (platform.h); each executable links one platform.
set(ENGINE      ${SRC}/calc_engine.c ${SRC}/calc_parse.c ${SRC}/calc_eval.c ${SRC}/calc_matrix.c ${SRC}/calc_format.c ${SRC}/calc_state.c ${SRC}/calc_store.c)
set(CORE_SOURCES ${ENGINE} ${SRC}/calc_stat.c ${SRC}/calc_history.c ${SRC}/expr_util.c
    ${SRC}/line_edit.c ${SRC}/menu_state.c ${SRC}/crc32.c ${SRC}/key_text.c ${SRC}/prgm_exec.c)
add_library(neo81_core STATIC ${CORE_SOURCES})
target_include_directories(neo81_core PUBLIC ${APP}/Inc ${APP}/HW/Keypad)
target_compile_options(neo81_core PRIVATE ${NEO81_WARNINGS})
target_link_libraries(neo81_core PUBLIC m)
if(COVERAGE)
    target_compile_options(neo81_core PRIVATE --coverage)
endif()
neo81_sanitize(neo81_core)
set(PLATFORM    ${CMAKE_CURRENT_SOURCE_DIR}/platform_test.c)

# The whole calculator on the real LVGL, headless (ui_test.h): every portable
# App source as the firmware builds it, with platform_test.c as the platform.
set(LVGL_DIR ${APP}/../Middlewares/Third_Party/lvgl)
file(GLOB_RECURSE LVGL_SOURCES ${LVGL_DIR}/src/*.c)
add_library(lvgl_host STATIC ${LVGL_SOURCES})
target_include_directories(lvgl_host PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/lvgl ${LVGL_DIR} ${LVGL_DIR}/..)
target_compile_definitions(lvgl_host PUBLIC LV_CONF_INCLUDE_SIMPLE)
neo81_sanitize(lvgl_host)
# LVGL's software draw masks call through a function pointer of another type
# (lv_draw_sw_mask.c), which newer Clang's UBSan -fsanitize=function flags in
# C. That is LVGL's code, not ours: skip that one check for LVGL only.
if(SANITIZE)
    target_compile_options(lvgl_host PRIVATE $<$<C_COMPILER_ID:Clang,AppleClang>:-fno-sanitize=function>)
endif()

file(GLOB APP_SOURCES ${SRC}/*.c)
list(REMOVE_ITEM APP_SOURCES ${SRC}/app_init.c ${SRC}/platform_h743.c ${CORE_SOURCES})
set(NEO81_UI_SOURCES ${APP_SOURCES}
    ${APP}/HW/Keypad/keypad_map.c ${APP}/HW/Keypad/key_names.c
    ${APP}/Fonts/jetbrains_mono_24.c ${APP}/Fonts/jetbrains_mono_20.c)
set(NEO81_APP_SOURCES ${NEO81_UI_SOURCES} ${PLATFORM})
# The platform is not in neo81_app: each test links platform_test.c as an
# object (neo81_ui_test). In the library, GNU ld's single pass could skip it
# before neo81_core's prgm_exec.c asks for Platform_StoreRead (macOS's
# linker rescans archives, so only Linux CI saw it).
add_library(neo81_app STATIC ${NEO81_UI_SOURCES} ${CMAKE_CURRENT_SOURCE_DIR}/ui_test.c
    ${CMAKE_CURRENT_SOURCE_DIR}/graph_probe.c)
target_include_directories(neo81_app PUBLIC ${APP}/Inc ${APP}/HW/Keypad ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(neo81_app PRIVATE ${NEO81_WARNINGS})
target_link_libraries(neo81_app PUBLIC neo81_core lvgl_host unity m)
if(COVERAGE)
    target_compile_options(neo81_app PRIVATE --coverage)
endif()
neo81_sanitize(neo81_app)

# neo81_ui_test(<name>): test_<name>.c against the whole calculator.
function(neo81_ui_test name)
    neo81_test(${name} SOURCES ${PLATFORM})
    target_link_libraries(test_${name} PRIVATE neo81_app)
endfunction()

# --- Maths engine -----------------------------------------------------------
neo81_test(calc_engine    CORE)
neo81_test(parse_eval     CORE)
neo81_test(calc_store     CORE)
neo81_test(error_codes    CORE)
neo81_test(param          CORE)
neo81_test(yvars          CORE)
neo81_test(stat           CORE)

# --- Expression buffer ------------------------------------------------------
neo81_test(expr_util      CORE)
neo81_test(line_edit      CORE)
neo81_test(calc_history   CORE)

# --- Persistence and programs -----------------------------------------------
neo81_ui_test(persist_roundtrip)
neo81_test(prgm_exec      CORE SOURCES ${PLATFORM})
neo81_ui_test(prgm_cmd_table)

# --- Menus, key handling, rendering -----------------------------------------
neo81_test(menu_state     CORE)
neo81_ui_test(ui_menu_screen)
neo81_ui_test(normal_mode)
neo81_ui_test(brightness)
neo81_ui_test(battery)
neo81_ui_test(pause_drawing)
neo81_ui_test(power_off)
neo81_ui_test(keypad)
target_sources(test_keypad PRIVATE ${APP}/HW/Keypad/keypad_logic.c)
neo81_ui_test(mode_topology)
neo81_ui_test(first_boot)
neo81_ui_test(graph_plot)
neo81_ui_test(graph_errors)
neo81_ui_test(graph_zoom)
neo81_ui_test(graph_explore)
neo81_ui_test(guidebook)
neo81_ui_test(graph_keys)
neo81_ui_test(graph_exits)
neo81_ui_test(draw)
neo81_ui_test(editors)
neo81_ui_test(instructions)
neo81_ui_test(stat_screens)
neo81_ui_test(matrix_screens)
neo81_ui_test(vars_screens)
neo81_ui_test(prgm_screens)
neo81_ui_test(prgm_control)
neo81_ui_test(prgm_keys)
neo81_ui_test(math_screens)
neo81_ui_test(param_screens)
neo81_ui_test(applications)
neo81_ui_test(operating)

# --- Board drivers: the pure logic under each H743 driver (no HAL) ----------
set(HW ${APP}/HW)
neo81_test(rev_policy     SOURCES ${HW}/Board/rev_policy.c)
target_include_directories(test_rev_policy PRIVATE ${HW}/Board)
neo81_test(lcd_logic      SOURCES ${HW}/Display/lcd_logic.c)
target_include_directories(test_lcd_logic PRIVATE ${HW}/Display)
neo81_test(backlight_seq  SOURCES ${HW}/Display/backlight_seq.c)
target_include_directories(test_backlight_seq PRIVATE ${HW}/Display)
neo81_test(qspi_logic     SOURCES ${HW}/Storage/qspi_logic.c)
target_include_directories(test_qspi_logic PRIVATE ${HW}/Storage)
neo81_test(flash_store    SOURCES ${HW}/Storage/flash_store.c ${SRC}/crc32.c)
target_include_directories(test_flash_store PRIVATE ${HW}/Storage)
neo81_test(charger        SOURCES ${HW}/Power/charger_logic.c ${HW}/Power/bq25895_regs.c ${HW}/Power/i2c_timing.c)
target_include_directories(test_charger PRIVATE ${HW}/Power)
neo81_test(pi_logic       SOURCES ${HW}/Power/pi_logic.c ${HW}/Power/charger_logic.c ${HW}/Power/bq25895_regs.c)
target_include_directories(test_pi_logic PRIVATE ${HW}/Power)
neo81_test(thermal_logic  SOURCES ${HW}/Power/thermal_logic.c)
target_include_directories(test_thermal_logic PRIVATE ${HW}/Power)
neo81_test(power_logic    SOURCES ${HW}/Power/power_logic.c)
target_include_directories(test_power_logic PRIVATE ${HW}/Power)
neo81_test(console        SOURCES ${HW}/Usb/console.c ${HW}/Keypad/key_names.c ${HW}/Keypad/keypad_map.c ${HW}/Keypad/keypad_logic.c)
target_include_directories(test_console PRIVATE ${HW}/Usb)

# --- Fuzzing ------------------------------------------------------------------
neo81_fuzz(calc                   SOURCES ${ENGINE})
neo81_fuzz(prgm                   SOURCES ${CORE_SOURCES} ${PLATFORM})
neo81_fuzz(persist      APP)
