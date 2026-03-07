cmake_minimum_required(VERSION 3.20)

if(DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "${CMAKE_TOOLCHAIN_FILE}" CACHE FILEPATH "CMake toolchain file")
endif()

project(mzm_mainboard C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(MCU_FLAGS "-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${MCU_FLAGS} -ffunction-sections -fdata-sections")
set(CMAKE_ASM_FLAGS "${CMAKE_ASM_FLAGS} ${MCU_FLAGS} -x assembler-with-cpp")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${MCU_FLAGS} -Wl,--gc-sections --specs=nano.specs --specs=nosys.specs")

set(STM32CUBE_F4_PATH "" CACHE PATH "STM32Cube FW F4 path")
set(CMSIS_EXTERNAL_ROOT "${CMAKE_SOURCE_DIR}/third_party/CMSIS" CACHE PATH "External CMSIS root path")

if(NOT STM32CUBE_F4_PATH)
  set(_stm32cube_f4_default_paths
    "$ENV{STM32CUBE_F4_PATH}"
    "$ENV{USERPROFILE}/STM32Cube/Repository/STM32Cube_FW_F4_V1.26.0"
    "$ENV{HOME}/STM32Cube/Repository/STM32Cube_FW_F4_V1.26.0"
  )

  foreach(_candidate IN LISTS _stm32cube_f4_default_paths)
    if(_candidate AND EXISTS "${_candidate}")
      set(STM32CUBE_F4_PATH "${_candidate}" CACHE PATH "STM32Cube FW F4 path" FORCE)
      break()
    endif()
  endforeach()
endif()

if(NOT STM32CUBE_F4_PATH OR NOT EXISTS "${STM32CUBE_F4_PATH}")
  message(FATAL_ERROR
    "STM32CUBE_F4_PATH is not set to a valid STM32Cube FW F4 directory. "
    "Set the cache entry or environment variable STM32CUBE_F4_PATH, "
    "for example: -DSTM32CUBE_F4_PATH=C:/Users/<user>/STM32Cube/Repository/STM32Cube_FW_F4_V1.26.0")
endif()

set(STARTUP_FILE "${STM32CUBE_F4_PATH}/Drivers/CMSIS/Device/ST/STM32F4xx/Source/Templates/gcc/startup_stm32f446xx.s")
set(SYSTEM_FILE  "${STM32CUBE_F4_PATH}/Projects/STM32446E-Nucleo/Templates/Src/system_stm32f4xx.c")
set(LINKER_FILE  "${STM32CUBE_F4_PATH}/Projects/STM32446E-Nucleo/Templates/SW4STM32/STM32446E_Nucleo/STM32F446RETx_FLASH.ld")

set(HAL_DIR "${STM32CUBE_F4_PATH}/Drivers/STM32F4xx_HAL_Driver")
set(CMSIS_DIR "${STM32CUBE_F4_PATH}/Drivers/CMSIS")

file(GLOB APP_SOURCES CONFIGURE_DEPENDS "Src/*.c")

set(HAL_SOURCES
  ${HAL_DIR}/Src/stm32f4xx_hal.c
  ${HAL_DIR}/Src/stm32f4xx_hal_cortex.c
  ${HAL_DIR}/Src/stm32f4xx_hal_dma.c
  ${HAL_DIR}/Src/stm32f4xx_hal_dma_ex.c
  ${HAL_DIR}/Src/stm32f4xx_hal_flash.c
  ${HAL_DIR}/Src/stm32f4xx_hal_flash_ex.c
  ${HAL_DIR}/Src/stm32f4xx_hal_flash_ramfunc.c
  ${HAL_DIR}/Src/stm32f4xx_hal_gpio.c
  ${HAL_DIR}/Src/stm32f4xx_hal_pwr.c
  ${HAL_DIR}/Src/stm32f4xx_hal_pwr_ex.c
  ${HAL_DIR}/Src/stm32f4xx_hal_rcc.c
  ${HAL_DIR}/Src/stm32f4xx_hal_rcc_ex.c
  ${HAL_DIR}/Src/stm32f4xx_hal_adc.c
  ${HAL_DIR}/Src/stm32f4xx_hal_adc_ex.c
  ${HAL_DIR}/Src/stm32f4xx_hal_dac.c
  ${HAL_DIR}/Src/stm32f4xx_hal_dac_ex.c
  ${HAL_DIR}/Src/stm32f4xx_hal_spi.c
  ${HAL_DIR}/Src/stm32f4xx_hal_tim.c
  ${HAL_DIR}/Src/stm32f4xx_hal_tim_ex.c
  ${HAL_DIR}/Src/stm32f4xx_hal_uart.c
)

add_executable(${PROJECT_NAME}.elf
  ${APP_SOURCES}
  ${SYSTEM_FILE}
  ${STARTUP_FILE}
  ${HAL_SOURCES}
)

target_link_libraries(${PROJECT_NAME}.elf PRIVATE m)

target_include_directories(${PROJECT_NAME}.elf PRIVATE
  Inc
  ${HAL_DIR}/Inc
  ${CMSIS_DIR}/Device/ST/STM32F4xx/Include
  ${CMSIS_EXTERNAL_ROOT}/Core/Include
  ${CMSIS_EXTERNAL_ROOT}/Include
  ${CMSIS_EXTERNAL_ROOT}/DSP/Include
)

target_compile_definitions(${PROJECT_NAME}.elf PRIVATE
  STM32F446xx
  USE_HAL_DRIVER
)

target_link_options(${PROJECT_NAME}.elf PRIVATE
  -T${LINKER_FILE}
)

add_custom_command(TARGET ${PROJECT_NAME}.elf POST_BUILD
  COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${PROJECT_NAME}.elf>
)
