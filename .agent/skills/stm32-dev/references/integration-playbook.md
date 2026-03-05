# STM32 CubeMX + CMake + OpenOCD + ST-Link + GDB Playbook

## Quick Start

Use this baseline sequence from project root:

```bash
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-gcc-toolchain.cmake -DCMAKE_BUILD_TYPE=Debug
cmake --build build
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg
arm-none-eabi-gdb build/firmware.elf
```

In GDB:

```gdb
target extended-remote :3333
monitor reset halt
load
monitor reset halt
break main
continue
```

## Suggested Project Layout

```text
project/
  CMakeLists.txt
  cmake/
    arm-gcc-toolchain.cmake
  Core/
  Drivers/
  startup_stm32xxxx.s
  STM32xxxx_FLASH.ld
  app/
    main_app.c
```

## Minimal Toolchain File Template

Create `cmake/arm-gcc-toolchain.cmake`:

```cmake
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(TOOLCHAIN_PREFIX arm-none-eabi)
set(CMAKE_C_COMPILER   ${TOOLCHAIN_PREFIX}-gcc)
set(CMAKE_CXX_COMPILER ${TOOLCHAIN_PREFIX}-g++)
set(CMAKE_ASM_COMPILER ${TOOLCHAIN_PREFIX}-gcc)
set(CMAKE_OBJCOPY      ${TOOLCHAIN_PREFIX}-objcopy)
set(CMAKE_SIZE         ${TOOLCHAIN_PREFIX}-size)

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
```

## Minimal CMake Target Pattern

Key points to keep stable:

- Include startup assembly file and all generated HAL/CMSIS sources.
- Set MCU-specific flags (`-mcpu`, `-mthumb`, optional FPU flags).
- Pass linker script with `-T` and use `--specs=nano.specs` if needed.

Example fragment:

```cmake
add_executable(firmware
  Core/Src/main.c
  Core/Src/stm32xxxx_it.c
  Drivers/STM32xxxx_HAL_Driver/Src/stm32xxxx_hal.c
  startup_stm32xxxx.s
)

target_include_directories(firmware PRIVATE
  Core/Inc
  Drivers/CMSIS/Include
  Drivers/CMSIS/Device/ST/STM32xxxx/Include
  Drivers/STM32xxxx_HAL_Driver/Inc
)

target_compile_options(firmware PRIVATE
  -mcpu=cortex-m4 -mthumb -ffunction-sections -fdata-sections
  -Wall -Wextra -Og -g3
)

target_link_options(firmware PRIVATE
  -T${CMAKE_SOURCE_DIR}/STM32xxxx_FLASH.ld
  -Wl,--gc-sections
  -mcpu=cortex-m4 -mthumb
)

add_custom_command(TARGET firmware POST_BUILD
  COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:firmware> firmware.hex
  COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:firmware> firmware.bin
)
```

## OpenOCD Patterns

Common launch:

```bash
openocd -f interface/stlink.cfg -f target/stm32f1x.cfg
```

Flash from OpenOCD CLI:

```bash
openocd -f interface/stlink.cfg -f target/stm32f1x.cfg \
  -c "program build/firmware.elf verify reset exit"
```

If connection is unstable, lower adapter speed:

```bash
openocd -f interface/stlink.cfg -f target/stm32f1x.cfg -c "adapter speed 1000"
```

## GDB Command Set

```gdb
file build/firmware.elf
target extended-remote :3333
monitor reset halt
monitor arm semihosting enable
load
thbreak main
continue
```

Useful inspect commands:

```gdb
info registers
x/16wx 0x20000000
bt
```

## Regeneration Workflow (CubeMX)

1. Update `.ioc` and regenerate code.
2. Diff generated source list and include paths.
3. Update CMake lists only where required.
4. Rebuild and ensure no duplicate/system file conflicts.

## Troubleshooting Matrix

| Symptom | Likely Cause | Fast Check | Fix |
|---|---|---|---|
| `undefined reference to SystemInit` | Startup/system file missing | Check executable source list | Add startup/system source from CubeMX |
| HardFault at reset | Wrong linker/startup or clock init mismatch | Inspect vector table and reset handler symbol | Match startup file + linker script to exact MCU |
| OpenOCD cannot connect | Wrong target cfg/SWD wiring/speed | Read OpenOCD banner and probe info | Use correct `target/stm32*` cfg, lower speed, verify wiring |
| `No symbols` in GDB | Using HEX/BIN instead of ELF | Run `file` in GDB | Load `build/firmware.elf` |
| Breakpoint not hit at `main` | Optimized build or reset flow skips expected path | Confirm build type and reset strategy | Use `Debug`, `-Og -g3`, `monitor reset halt` then `thbreak main` |
| Flash verify fails | Protection/option bytes or wrong flash bank assumptions | Check device state in OpenOCD | Mass erase/unlock if needed, validate flash region |

## Verification Checklist

- Build produces `firmware.elf`, `firmware.hex`, `firmware.bin`
- OpenOCD detects ST-Link and target correctly
- GDB connects on `:3333`
- `load` succeeds without verify errors
- Breakpoint at `main` is hit
