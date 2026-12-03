# Neo-81 desktop simulator: the firmware's UI and engine in an SDL window.
#
#   cmake -S sim -B build-sim && cmake --build build-sim && ./build-sim/neo81-sim
#
# Needs SDL2 (macOS: brew install sdl2; Debian/Ubuntu: apt install libsdl2-dev).
cmake_minimum_required(VERSION 3.22)
project(Neo81Sim C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(SDL2 REQUIRED)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(LVGL ${ROOT}/Middlewares/Third_Party/lvgl)

# LVGL, configured by sim/lv_conf.h (the device's lv_conf.h with SDL on)
file(GLOB_RECURSE LVGL_SOURCES ${LVGL}/src/*.c)
add_library(lvgl STATIC ${LVGL_SOURCES})
target_include_directories(lvgl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${LVGL} ${LVGL}/..)
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)
target_link_libraries(lvgl PUBLIC SDL2::SDL2)
if(TARGET SDL2::SDL2main)
    # not used: the simulator has its own main()
endif()

# The calculator: every portable App source, exactly as the firmware builds it
file(GLOB APP_SOURCES ${ROOT}/App/Src/*.c)
list(REMOVE_ITEM APP_SOURCES
    ${ROOT}/App/Src/app_init.c          # FreeRTOS tasks, clocks, LCD bring-up
    ${ROOT}/App/Src/platform_h743.c)    # replaced by platform_sim.c

add_executable(neo81-sim
    main.c platform_sim.c sim_keys.c
    ${APP_SOURCES}
    ${ROOT}/App/HW/Keypad/keypad_map.c
    ${ROOT}/App/HW/Keypad/key_names.c
    ${ROOT}/App/Fonts/jetbrains_mono_24.c
    ${ROOT}/App/Fonts/jetbrains_mono_20.c)
target_include_directories(neo81-sim PRIVATE ${ROOT}/App/Inc ${ROOT}/App/HW/Keypad)
target_link_libraries(neo81-sim PRIVATE lvgl m)
target_compile_options(neo81-sim PRIVATE -Wall -Wextra -Wshadow -Wundef -Wstrict-prototypes)
