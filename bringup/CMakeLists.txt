# Neo-81 main board bring-up firmware (STM32H743VGT6, rev 1 board).
# Separate from the F429 firmware build in the repository root.
#
#   cmake -S bringup -B bringup/build -G Ninja -DCMAKE_TOOLCHAIN_FILE=bringup/cmake/arm-gcc.cmake
#   cmake --build bringup/build
#
# Output: bringup/build/neo81_bringup.{elf,bin,hex}. The linker script holds the
# image to bank 1 (512 KB at 0x08000000): an overflow is a link error.
cmake_minimum_required(VERSION 3.20)
project(neo81_bringup C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXECUTABLE_SUFFIX ".elf")
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE MinSizeRel)
endif()

set(TP ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
set(TUSB ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/tinyusb/src)  # shared with the calculator firmware

set(APP_SOURCES
  src/main.c
  src/system.c
  src/clock.c
  ../App/HW/Board/rev_policy.c
  src/tick.c
  src/gpio.c
  src/console.c
  src/usb_descriptors.c
  ../App/HW/Power/i2c_timing.c
  src/bq25895.c
  ../App/HW/Power/bq25895_regs.c
  src/backlight.c
  ../App/HW/Display/backlight_seq.c
  src/lcd.c
  ../App/HW/Display/lcd_logic.c
  src/keypad.c
  ../App/HW/Keypad/keypad_logic.c
  src/qspi.c
  ../App/HW/Storage/qspi_logic.c
  src/syscalls.c
)

set(TUSB_SOURCES
  ${TUSB}/tusb.c
  ${TUSB}/common/tusb_fifo.c
  ${TUSB}/device/usbd.c
  ${TUSB}/class/cdc/cdc_device.c
  ${TUSB}/portable/synopsys/dwc2/dcd_dwc2.c
  ${TUSB}/portable/synopsys/dwc2/dwc2_common.c
)

add_executable(neo81_bringup
  ${APP_SOURCES}
  ${TUSB_SOURCES}
  ${TP}/cmsis_device_h7/Source/startup_stm32h743xx.s
)

target_include_directories(neo81_bringup PRIVATE
  src
  ../App/HW/Board
  ../App/HW/Display
  ../App/HW/Keypad
  ../App/HW/Power
  ../App/HW/Storage
  ${TP}/cmsis_core/Include
  ${TP}/cmsis_device_h7/Include
  ${TUSB}
)

target_compile_definitions(neo81_bringup PRIVATE STM32H743xx)

set(CPU_FLAGS -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard)
target_compile_options(neo81_bringup PRIVATE
  ${CPU_FLAGS}
  -ffunction-sections -fdata-sections -fno-common
  # TinyUSB requires it: without it GCC drops every USB event (docs/GOTCHAS.md)
  -fno-strict-aliasing
  $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra -Wno-unused-parameter>
)
# Third-party code: their warnings aren't ours to fix.
set_source_files_properties(${TUSB_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")

target_link_options(neo81_bringup PRIVATE
  ${CPU_FLAGS}
  -T${CMAKE_CURRENT_SOURCE_DIR}/linker/stm32h743vg_bank1.ld
  --specs=nano.specs --specs=nosys.specs
  -Wl,--gc-sections
  -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/neo81_bringup.map
  -Wl,--print-memory-usage
  -Wl,--no-warn-rwx-segments
)
set_target_properties(neo81_bringup PROPERTIES LINK_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/linker/stm32h743vg_bank1.ld)

add_custom_command(TARGET neo81_bringup POST_BUILD
  COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:neo81_bringup> ${CMAKE_CURRENT_BINARY_DIR}/neo81_bringup.bin
  COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:neo81_bringup> ${CMAKE_CURRENT_BINARY_DIR}/neo81_bringup.hex
  COMMAND ${CMAKE_SIZE} $<TARGET_FILE:neo81_bringup>
  COMMENT "neo81_bringup: .bin, .hex and size"
)
