cmake_minimum_required(VERSION 3.22)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/gcc-arm-none-eabi.cmake")
endif()
project(Mc02AirMouse C ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(arch -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard)
set(hal vendor/hal)
set(usb vendor/usb)
set(linker "${CMAKE_CURRENT_SOURCE_DIR}/cmake/STM32H723VGTX_FLASH.ld")

add_executable(mc02-air-mouse.elf
    src/main.c src/mouse_logic.c src/usb_port.c src/usb_descriptor.c
    src/system_stm32h7xx.c cmake/startup_stm32h723xx.s
    ${hal}/Src/stm32h7xx_hal.c ${hal}/Src/stm32h7xx_hal_cortex.c
    ${hal}/Src/stm32h7xx_hal_gpio.c ${hal}/Src/stm32h7xx_hal_rcc.c
    ${hal}/Src/stm32h7xx_hal_rcc_ex.c ${hal}/Src/stm32h7xx_hal_pwr.c
    ${hal}/Src/stm32h7xx_hal_pwr_ex.c ${hal}/Src/stm32h7xx_hal_spi.c
    ${hal}/Src/stm32h7xx_hal_dma.c ${hal}/Src/stm32h7xx_hal_dma_ex.c
    ${hal}/Src/stm32h7xx_hal_pcd.c ${hal}/Src/stm32h7xx_hal_pcd_ex.c
    ${hal}/Src/stm32h7xx_ll_usb.c
    ${usb}/Core/Src/usbd_core.c ${usb}/Core/Src/usbd_ctlreq.c
    ${usb}/Core/Src/usbd_ioreq.c ${usb}/Class/HID/Src/usbd_hid.c)
target_include_directories(mc02-air-mouse.elf PRIVATE include
    ${hal}/Inc ${hal}/Inc/Legacy vendor/device/Include vendor/cmsis/Include
    ${usb}/Core/Inc ${usb}/Class/HID/Inc)
target_compile_definitions(mc02-air-mouse.elf PRIVATE
    STM32H723xx USE_HAL_DRIVER HSE_VALUE=24000000UL HID_FS_BINTERVAL=1)
target_compile_options(mc02-air-mouse.elf PRIVATE ${arch} -Og -g3 -Wall -Wextra
    -ffunction-sections -fdata-sections)
target_link_options(mc02-air-mouse.elf PRIVATE ${arch} "-T${linker}" -nostartfiles
    --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections,-Map=mc02-air-mouse.map)
target_link_libraries(mc02-air-mouse.elf PRIVATE m)
set_property(TARGET mc02-air-mouse.elf APPEND PROPERTY LINK_DEPENDS "${linker}")
add_custom_command(TARGET mc02-air-mouse.elf POST_BUILD
    BYPRODUCTS mc02-air-mouse.hex mc02-air-mouse.bin
    COMMAND "${CMAKE_SIZE}" "$<TARGET_FILE_NAME:mc02-air-mouse.elf>"
    COMMAND "${CMAKE_OBJCOPY}" -O ihex "$<TARGET_FILE_NAME:mc02-air-mouse.elf>" mc02-air-mouse.hex
    COMMAND "${CMAKE_OBJCOPY}" -O binary "$<TARGET_FILE_NAME:mc02-air-mouse.elf>" mc02-air-mouse.bin
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    VERBATIM)
