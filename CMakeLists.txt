cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#
# Note: STM32CubeMX-generated build config is in cmake/stm32cubemx/CMakeLists.txt
# (HAL libraries, FreeRTOS, USB, startup sources, include dirs, linker flags).
# That file is not hand-edited: after an .ioc change, h743/generate.sh sync
# regenerates it with the rest of CubeMX's output (h743/README.md).
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

# Increase warning level for app code
add_compile_options(-Wall -Wextra)
# TinyUSB requires it (osal_none.h / tusb_fifo.c copy structs as words); without
# it GCC drops every USB event (found on the rev 1 board, docs/GOTCHAS.md).
add_compile_options(-fno-strict-aliasing)

# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME neo81)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# CubeMX's and ST's headers are vendor code: treat them as system headers so
# App's stricter warnings (-Wundef...) apply to App code only.
get_target_property(MX_INCLUDES stm32cubemx INTERFACE_INCLUDE_DIRECTORIES)
set_target_properties(stm32cubemx PROPERTIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${MX_INCLUDES}")

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# 1. Set the path to the lvgl folder
set(LVGL_ROOT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Middlewares/Third_Party/lvgl)

file(GLOB_RECURSE LVGL_SOURCES
    ${LVGL_ROOT_DIR}/src/*.c
)

# --- APP SOURCES ---
set(APP_SOURCES
    App/Fonts/jetbrains_mono_24.c
    App/Fonts/jetbrains_mono_20.c
    App/HW/Board/board_boot.c
    App/HW/Board/board_irq.c
    App/HW/Board/rev_policy.c
    App/HW/Display/backlight.c
    App/HW/Display/backlight_seq.c
    App/HW/Display/lcd.c
    App/HW/Display/lcd_logic.c
    App/HW/Keypad/keypad_logic.c
    App/HW/Keypad/keypad_scan.c
    App/HW/Power/bq25895_regs.c
    App/HW/Power/charger.c
    App/HW/Power/charger_logic.c
    App/HW/Power/i2c_timing.c
    App/HW/Power/pi.c
    App/HW/Power/pi_logic.c
    App/HW/Power/power.c
    App/HW/Power/power_logic.c
    App/HW/Power/thermal.c
    App/HW/Power/thermal_logic.c
    App/HW/Storage/flash_store.c
    App/HW/Storage/qspi_logic.c
    App/HW/Storage/storage.c
    App/HW/Storage/w25q.c
    App/HW/Keypad/keypad_map.c
    App/HW/Keypad/key_names.c
    App/HW/Usb/console.c
    App/HW/Usb/console_board.c
    App/HW/Usb/usb.c
    App/HW/Usb/usb_descriptors.c
    App/Src/app_init.c
    App/Src/calc_history.c
    App/Src/calculator_core.c
    App/Src/mode_dispatcher.c
    App/Src/ui_main_display.c
    App/Src/ui_mode.c
    App/Src/ui_input.c
    App/Src/key_text.c
    App/Src/ui_math_menu.c
    App/Src/calc_engine.c
    App/Src/calc_eval.c
    App/Src/calc_format.c
    App/Src/calc_matrix.c
    App/Src/calc_parse.c
    App/Src/calc_state.c
    App/Src/calc_store.c
    App/Src/crc32.c
    App/Src/platform_h743.c
    App/Src/expr_util.c
    App/Src/line_edit.c
    App/Src/expr_editor.c
    App/Src/graph.c
    App/Src/graph_draw.c
    App/Src/graph_raster.c
    App/Src/ui_param_yeq.c
    App/Src/persist.c
    App/Src/prgm_exec.c
    App/Src/ui_matrix.c
    App/Src/ui_stat.c
    App/Src/ui_stat_edit.c
    App/Src/calc_stat.c
    App/Src/ui_prgm.c
    App/Src/prgm_editor.c
    App/Src/ui_menu_screen.c
    App/Src/ui_prgm_ctl.c
    App/Src/ui_prgm_io.c
    App/Src/ui_prgm_exec.c
    App/Src/ui_prgm_mode.c
    App/Src/ui_draw.c
    App/Src/ui_vars.c
    App/Src/ui_yvars.c
    App/Src/ui_brightness.c
    App/Src/ui_battery.c
    App/Src/ui_busy.c
    App/Src/ui_reset.c
    App/Src/ui_error.c
    App/Src/graph_ui.c
    App/Src/ui_cursor.c
    App/Src/graph_ui_cursor.c
    App/Src/graph_ui_range.c
    App/Src/ui_graph_zoom.c
    App/Src/menu_state.c
    App/Display/lv_port_disp.c
    App/Display/lv_port_indev.c
)

# TinyUSB, device side (shared with bring-up: third_party/README.md)
set(TUSB_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/tinyusb/src)
set(TUSB_SOURCES
    ${TUSB_DIR}/tusb.c
    ${TUSB_DIR}/common/tusb_fifo.c
    ${TUSB_DIR}/device/usbd.c
    ${TUSB_DIR}/class/cdc/cdc_device.c
    ${TUSB_DIR}/class/dfu/dfu_rt_device.c
    ${TUSB_DIR}/portable/synopsys/dwc2/dcd_dwc2.c
    ${TUSB_DIR}/portable/synopsys/dwc2/dwc2_common.c
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    ${APP_SOURCES}
    ${LVGL_SOURCES}
    ${TUSB_SOURCES}
)

# Vendor code: its warnings aren't ours to fix.
set_source_files_properties(${TUSB_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")

# LVGL is vendor code nobody steps through: -Os in every build type, so a
# Debug image still fits flash bank 2 (STM32H743VG_neo81.ld).
set_source_files_properties(${LVGL_SOURCES} PROPERTIES COMPILE_OPTIONS "-Os")

# Strict warnings, as errors, on App sources only (CubeMX and vendor code are left alone)
set_source_files_properties(${APP_SOURCES} PROPERTIES COMPILE_OPTIONS
    "-Werror;-Wshadow;-Wundef;-Wstrict-prototypes;-Wfloat-conversion;-Wdouble-promotion")

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    App/Inc
    App/HW/Board
    App/HW/Display
    App/HW/Keypad
    App/HW/Power
    App/HW/Storage
    App/HW/Usb
    App/Display

    ${LVGL_ROOT_DIR}
    ${LVGL_ROOT_DIR}/..     # needed for #include "lvgl/lvgl.h" in generated font files
)
# TinyUSB's headers as system headers: App's -Wundef etc. stop at them.
target_include_directories(${CMAKE_PROJECT_NAME} SYSTEM PRIVATE ${TUSB_DIR})

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Relink when the linker script changes.
set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES LINK_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/STM32H743VG_neo81.ld)

# The image spans both flash banks (STM32H743VG_neo81.ld), so it is never
# one .bin [IC_GUIDE §1 Gotchas]: ELF or HEX for SWD and CubeProgrammer, one
# .bin per bank for dfu-util (docs/GETTING_STARTED.md step 3).
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary -R .bank2 $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}-bank1.bin
    COMMAND ${CMAKE_OBJCOPY} -O binary -j .bank2 $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}-bank2.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
    COMMENT "${CMAKE_PROJECT_NAME}: .hex, one .bin per flash bank, size")

# The DFU restart's check runs before CubeMX's ExitRun0Mode (board_boot.c).
target_link_options(${CMAKE_PROJECT_NAME} PRIVATE -Wl,--wrap=ExitRun0Mode)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)

# --- HOST TESTS ---
if(PROJECT_BUILD_TESTS)
    add_subdirectory(App/Tests)
endif()

