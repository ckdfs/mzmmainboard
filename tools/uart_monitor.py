#!/usr/bin/env python3
"""
uart_monitor.py — STM32 serial log monitor

Usage:
    python tools/uart_monitor.py                      # auto-detect port
    python tools/uart_monitor.py COM3                 # explicit port
    python tools/uart_monitor.py COM3 --baud 115200   # explicit baud rate
    python tools/uart_monitor.py COM3 --save          # auto-save log to reports/
    python tools/uart_monitor.py --list               # list available ports

Requires: pyserial  (pip install pyserial)
"""

import sys
import os
import argparse
import threading
import datetime
import signal

try:
    import serial
    import serial.tools.list_ports
except ImportError:
    print("ERROR: pyserial not installed. Run: pip install pyserial")
    sys.exit(1)

# ANSI color codes (disabled automatically on Windows without color support)
class Color:
    RESET   = "\033[0m"
    CYAN    = "\033[36m"
    YELLOW  = "\033[33m"
    GREEN   = "\033[32m"
    RED     = "\033[31m"
    GREY    = "\033[90m"
    BOLD    = "\033[1m"

def supports_color():
    return sys.stdout.isatty() and os.name != "nt" or os.environ.get("FORCE_COLOR")

def colorize(text, code):
    return f"{code}{text}{Color.RESET}" if supports_color() else text

def timestamp():
    return datetime.datetime.now().strftime("%H:%M:%S.%f")[:-3]

def list_ports():
    ports = list(serial.tools.list_ports.comports())
    if not ports:
        print("No serial ports found.")
        return
    print(f"{'Port':<12} {'Description':<40} {'HWID'}")
    print("-" * 72)
    for p in ports:
        print(f"{p.device:<12} {p.description:<40} {p.hwid}")

def auto_detect_port():
    ports = list(serial.tools.list_ports.comports())
    # Prefer ST-Link VCP or USB Serial
    for p in ports:
        desc = p.description.lower()
        if "stlink" in desc or "stm32" in desc or "virtual com" in desc:
            return p.device
    if ports:
        return ports[0].device
    return None

def make_log_path():
    reports_dir = os.path.join(os.path.dirname(__file__), "..", "reports")
    os.makedirs(reports_dir, exist_ok=True)
    ts = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    return os.path.join(reports_dir, f"uart_{ts}.log")

def run_monitor(port, baud, save, prefix):
    log_file = None
    if save:
        log_path = make_log_path()
        log_file = open(log_path, "w", encoding="utf-8")
        print(colorize(f"Saving log → {log_path}", Color.GREY))

    stop_event = threading.Event()

    def signal_handler(sig, frame):
        print(colorize("\n[monitor] Ctrl+C — closing.", Color.YELLOW))
        stop_event.set()

    signal.signal(signal.SIGINT, signal_handler)

    try:
        ser = serial.Serial(port, baud, timeout=0.1)
    except serial.SerialException as e:
        print(colorize(f"ERROR: Cannot open {port}: {e}", Color.RED))
        sys.exit(1)

    print(colorize(f"[monitor] Connected to {port} @ {baud} baud", Color.GREEN))
    print(colorize("[monitor] Press Ctrl+C to exit.", Color.GREY))
    print()

    line_buf = b""
    while not stop_event.is_set():
        try:
            data = ser.read(256)
        except serial.SerialException as e:
            print(colorize(f"\n[monitor] Serial error: {e}", Color.RED))
            break

        if not data:
            continue

        line_buf += data
        while b"\n" in line_buf:
            line, line_buf = line_buf.split(b"\n", 1)
            decoded = line.rstrip(b"\r").decode("utf-8", errors="replace")
            ts = timestamp()
            out = f"{colorize(ts, Color.GREY)} {colorize(prefix, Color.CYAN)}{decoded}"
            print(out)
            if log_file:
                log_file.write(f"{ts} {prefix}{decoded}\n")
                log_file.flush()

    ser.close()
    if log_file:
        log_file.close()
        print(colorize(f"[monitor] Log saved.", Color.GREEN))

def main():
    parser = argparse.ArgumentParser(
        description="STM32 UART log monitor with timestamps"
    )
    parser.add_argument("port", nargs="?", help="Serial port (e.g. COM3 or /dev/ttyACM0)")
    parser.add_argument("--baud", "-b", type=int, default=115200, help="Baud rate (default: 115200)")
    parser.add_argument("--save", "-s", action="store_true", help="Save log to reports/uart_<timestamp>.log")
    parser.add_argument("--list", "-l", action="store_true", help="List available serial ports and exit")
    parser.add_argument("--prefix", default="", help="Line prefix label (e.g. [MCU] )")
    args = parser.parse_args()

    if args.list:
        list_ports()
        return

    port = args.port
    if not port:
        port = auto_detect_port()
        if not port:
            print("ERROR: No serial port detected. Use --list to see available ports.")
            sys.exit(1)
        print(colorize(f"[monitor] Auto-detected port: {port}", Color.YELLOW))

    run_monitor(port, args.baud, args.save, args.prefix)

if __name__ == "__main__":
    main()
