# Toolchain file for the bring-up firmware: Arm GNU Toolchain (arm-none-eabi).
# Default location: the no-sudo tarball install in ~/opt (see README "Build").
# Override with -DARM_TOOLCHAIN_DIR=/path/to/bin or the environment variable.
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

if(NOT ARM_TOOLCHAIN_DIR)
  if(DEFINED ENV{ARM_TOOLCHAIN_DIR})
    set(ARM_TOOLCHAIN_DIR "$ENV{ARM_TOOLCHAIN_DIR}")
  else()
    set(ARM_TOOLCHAIN_DIR "$ENV{HOME}/opt/arm-gnu-toolchain-14.3.rel1-darwin-arm64-arm-none-eabi/bin")
  endif()
endif()
set(ARM_TOOLCHAIN_DIR "${ARM_TOOLCHAIN_DIR}" CACHE PATH "Folder holding arm-none-eabi-gcc")

find_program(CMAKE_C_COMPILER   arm-none-eabi-gcc     HINTS "${ARM_TOOLCHAIN_DIR}" REQUIRED)
find_program(CMAKE_ASM_COMPILER arm-none-eabi-gcc     HINTS "${ARM_TOOLCHAIN_DIR}" REQUIRED)
find_program(CMAKE_OBJCOPY      arm-none-eabi-objcopy HINTS "${ARM_TOOLCHAIN_DIR}" REQUIRED)
find_program(CMAKE_SIZE         arm-none-eabi-size    HINTS "${ARM_TOOLCHAIN_DIR}" REQUIRED)

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
