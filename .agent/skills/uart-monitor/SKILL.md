---
name: uart-monitor
description: STM32 UART serial log monitor. Use when you need to capture, display, or save serial output from an STM32 target — including timestamped logs, auto port detection, and automatic log saving to reports/.
---

# UART Monitor

## Overview

Capture timestamped serial log output from an STM32 target over a UART/VCP connection.
The monitor auto-detects ST-Link VCP ports, adds `HH:MM:SS.mmm` timestamps to every line, and can save logs to `reports/uart_<timestamp>.log`.

## Script

`tools/uart_monitor.py`

## Usage

```bash
# List available ports
python tools/uart_monitor.py --list

# Auto-detect port (prefers ST-Link VCP)
python tools/uart_monitor.py

# Explicit port and baud rate
python tools/uart_monitor.py COM3 --baud 115200

# Save log to reports/
python tools/uart_monitor.py COM3 --save

# With a label prefix on each line
python tools/uart_monitor.py COM3 --prefix "[MCU] "
```

## Dependency

```bash
pip install pyserial
```

## Operating Rules

- Port auto-detection scans for "stlink", "stm32", or "virtual com" in description.
- Logs are always timestamped; `--save` additionally writes to `reports/uart_YYYYMMDD_HHMMSS.log`.
- Press Ctrl+C to exit cleanly.
- Color output is auto-disabled on terminals without ANSI support; set `FORCE_COLOR=1` to override.

## Integration with flash.py

`tools/flash.py --monitor` launches this monitor automatically after flashing:

```bash
python tools/flash.py --monitor --port COM3 --save
```
