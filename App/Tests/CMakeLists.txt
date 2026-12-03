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

# neo81_test(<name> [HOST_TEST] SOURCES <files...>)
#   Builds test_<name> from test_<name>.c plus the listed sources and registers
#   it with CTest. HOST_TEST compiles with -DHOST_TEST=1 for modules that swap
#   in test stubs for LVGL / RTOS / HAL.
function(neo81_test name)
    cmake_parse_arguments(T "HOST_TEST" "" "SOURCES" ${ARGN})
    set(target test_${name})
    add_executable(${target} test_${name}.c ${T_SOURCES})
    target_include_directories(${target} PRIVATE
        ${APP}/Inc ${APP}/HW/Keypad ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_options(${target} PRIVATE ${NEO81_WARNINGS})
    target_link_libraries(${target} PRIVATE unity m)
    if(T_HOST_TEST)
        target_compile_definitions(${target} PRIVATE HOST_TEST=1)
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

# neo81_fuzz(<name> [HOST_TEST] SOURCES <files...>)
#   fuzz/fuzz_<name>.c is the target (LLVMFuzzerTestOneInput) and
#   fuzz/fuzz_dict_<name>.c its seeds and dictionary. Always builds
#   fuzz_<name> with the portable driver and runs it as a test; with FUZZ=ON
#   also builds libfuzz_<name> against libFuzzer.
function(neo81_fuzz name)
    cmake_parse_arguments(F "HOST_TEST" "" "SOURCES" ${ARGN})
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
        if(F_HOST_TEST)
            target_compile_definitions(${t} PRIVATE HOST_TEST=1)
        endif()
    endforeach()
    neo81_sanitize(${target})
    add_test(NAME fuzz_${name} COMMAND ${target})
    set_tests_properties(fuzz_${name} PROPERTIES TIMEOUT 120)
endfunction()

# Groups of sources that travel together.
set(ENGINE      ${SRC}/calc_engine.c ${SRC}/calc_state.c)
set(PLATFORM    ${CMAKE_CURRENT_SOURCE_DIR}/platform_test.c)
set(EXPR        ${SRC}/expr_util.c ${SRC}/expr_buffer.c)
set(PRGM        ${SRC}/prgm_exec.c ${SRC}/crc32.c ${PLATFORM} ${ENGINE} ${EXPR})
set(PRGM_HOST   ${PRGM} ${CMAKE_CURRENT_SOURCE_DIR}/prgm_test_globals.c)
set(CORE_UI
    ${SRC}/calc_history.c ${SRC}/calculator_core.c ${SRC}/ui_main_display.c
    ${SRC}/mode_dispatcher.c ${SRC}/ui_mode.c ${SRC}/ui_input.c ${SRC}/key_text.c ${SRC}/ui_sto.c
    ${SRC}/expr_editor.c ${PRGM} ${APP}/HW/Keypad/keypad_map.c
    ${CMAKE_CURRENT_SOURCE_DIR}/core_ui_test_globals.c)

# The whole calculator on the real LVGL, headless (ui_test.h): every portable
# App source as the firmware builds it, with platform_test.c as the platform.
set(LVGL_DIR ${APP}/../Middlewares/Third_Party/lvgl)
file(GLOB_RECURSE LVGL_SOURCES ${LVGL_DIR}/src/*.c)
add_library(lvgl_host STATIC ${LVGL_SOURCES})
target_include_directories(lvgl_host PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/lvgl ${LVGL_DIR} ${LVGL_DIR}/..)
target_compile_definitions(lvgl_host PUBLIC LV_CONF_INCLUDE_SIMPLE)
neo81_sanitize(lvgl_host)

file(GLOB APP_SOURCES ${SRC}/*.c)
list(REMOVE_ITEM APP_SOURCES ${SRC}/app_init.c ${SRC}/platform_f429.c)
add_library(neo81_app STATIC ${APP_SOURCES}
    ${APP}/HW/Keypad/keypad_map.c ${APP}/HW/Keypad/key_names.c
    ${APP}/Fonts/jetbrains_mono_24.c ${APP}/Fonts/jetbrains_mono_20.c
    ${PLATFORM} ${CMAKE_CURRENT_SOURCE_DIR}/ui_test.c)
target_include_directories(neo81_app PUBLIC ${APP}/Inc ${APP}/HW/Keypad ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(neo81_app PRIVATE ${NEO81_WARNINGS})
target_link_libraries(neo81_app PUBLIC lvgl_host unity m)
if(COVERAGE)
    target_compile_options(neo81_app PRIVATE --coverage)
endif()
neo81_sanitize(neo81_app)

# neo81_ui_test(<name>): test_<name>.c against the whole calculator.
function(neo81_ui_test name)
    neo81_test(${name})
    target_link_libraries(test_${name} PRIVATE neo81_app)
endfunction()

# --- Maths engine -----------------------------------------------------------
neo81_test(calc_engine    SOURCES ${ENGINE})
neo81_test(parse_eval     SOURCES ${ENGINE})
neo81_test(error_codes    SOURCES ${ENGINE})
neo81_test(param          SOURCES ${ENGINE})
neo81_test(yvars          SOURCES ${ENGINE})
neo81_test(stat           HOST_TEST SOURCES ${SRC}/calc_stat.c ${ENGINE})

# --- Expression buffer ------------------------------------------------------
neo81_test(expr_util      HOST_TEST SOURCES ${SRC}/expr_util.c)
neo81_test(expr_buffer    HOST_TEST SOURCES ${EXPR})
neo81_test(calc_history   SOURCES ${SRC}/calc_history.c)

# --- Persistence and programs -----------------------------------------------
neo81_test(persist_roundtrip HOST_TEST SOURCES ${SRC}/persist.c ${SRC}/crc32.c ${PLATFORM} ${ENGINE})
neo81_test(prgm_exec      HOST_TEST SOURCES ${PRGM_HOST})
neo81_test(prgm_cmd_table HOST_TEST SOURCES ${PRGM_HOST})

# --- Menus, key handling, rendering -----------------------------------------
neo81_test(menu_state     HOST_TEST SOURCES ${SRC}/menu_state.c)
neo81_test(ui_menu_screen HOST_TEST SOURCES ${SRC}/ui_menu_screen.c ${SRC}/menu_state.c)
neo81_test(normal_mode    HOST_TEST SOURCES ${CORE_UI})
neo81_test(mode_topology  HOST_TEST SOURCES ${CORE_UI})
neo81_test(graph_render   HOST_TEST SOURCES ${SRC}/graph.c ${SRC}/graph_draw.c ${PLATFORM} ${ENGINE})
neo81_ui_test(guidebook)

# --- Fuzzing ------------------------------------------------------------------
neo81_fuzz(calc                   SOURCES ${ENGINE})
neo81_fuzz(prgm         HOST_TEST SOURCES ${PRGM_HOST})
neo81_fuzz(persist      HOST_TEST SOURCES ${SRC}/persist.c ${SRC}/crc32.c ${PLATFORM} ${ENGINE})
