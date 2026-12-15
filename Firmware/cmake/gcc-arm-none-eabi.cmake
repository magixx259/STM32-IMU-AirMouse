# ==============================================================
# 交叉编译工具链：GNU Tools for STM32 13.3.rel1 (arm-none-eabi-gcc)
# 默认从 PATH 找 arm-none-eabi-gcc；也可用 -DTOOLCHAIN_DIR=<bin目录> 指定
# ==============================================================

set(CMAKE_SYSTEM_NAME      Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(TOOLCHAIN_PREFIX "arm-none-eabi-")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES TOOLCHAIN_DIR)

if(WIN32)
  set(_TC_EXE ".exe")
else()
  set(_TC_EXE "")
endif()

if(NOT TOOLCHAIN_DIR)
  find_program(ARM_GCC_EXECUTABLE NAMES ${TOOLCHAIN_PREFIX}gcc)
  if(NOT ARM_GCC_EXECUTABLE)
    message(FATAL_ERROR "找不到 arm-none-eabi-gcc，请用 -DTOOLCHAIN_DIR=<bin目录> 指定")
  endif()
  get_filename_component(TOOLCHAIN_DIR "${ARM_GCC_EXECUTABLE}" DIRECTORY)
endif()

set(CMAKE_C_COMPILER   "${TOOLCHAIN_DIR}/${TOOLCHAIN_PREFIX}gcc${_TC_EXE}")
set(CMAKE_ASM_COMPILER "${TOOLCHAIN_DIR}/${TOOLCHAIN_PREFIX}gcc${_TC_EXE}")
set(CMAKE_CXX_COMPILER "${TOOLCHAIN_DIR}/${TOOLCHAIN_PREFIX}g++${_TC_EXE}")
set(CMAKE_AR           "${TOOLCHAIN_DIR}/${TOOLCHAIN_PREFIX}ar${_TC_EXE}")
set(CMAKE_OBJCOPY      "${TOOLCHAIN_DIR}/${TOOLCHAIN_PREFIX}objcopy${_TC_EXE}")
set(CMAKE_OBJDUMP      "${TOOLCHAIN_DIR}/${TOOLCHAIN_PREFIX}objdump${_TC_EXE}")
set(CMAKE_SIZE         "${TOOLCHAIN_DIR}/${TOOLCHAIN_PREFIX}size${_TC_EXE}")
set(CMAKE_GDB          "${TOOLCHAIN_DIR}/${TOOLCHAIN_PREFIX}gdb${_TC_EXE}")

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
