#!/usr/bin/env python3
"""
Sweep the PA4 DAC offset and log scope + MCU FFT power readings.
"""

import argparse
import csv
import os
import re
import select
import subprocess
import sys
import termios
import time

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.dirname(SCRIPT_DIR)
if PROJECT_ROOT not in sys.path:
    sys.path.insert(0, PROJECT_ROOT)

from tools.instruments import DHO924


MCU_VDDA_NOMINAL_V = 3.3
DAC_AMPLITUDE_FS = (0.03 / 2.0) / MCU_VDDA_NOMINAL_V
TELEMETRY_RE = re.compile(
    r"a1s=([-0-9.]+)\s+a2s=([-0-9.]+).*?vdda_mv=([0-9]+)"
)


def set_dac_offset(elf_path: str, offset_v: float) -> None:
    offset_fs = offset_v / MCU_VDDA_NOMINAL_V
    gdb_cmd = [
        "arm-none-eabi-gdb",
        "-q",
        elf_path,
        "-ex", "target extended-remote localhost:3333",
        "-ex", "monitor halt",
        "-ex", f"call (int)dac_sine_set_amp_offset({DAC_AMPLITUDE_FS:.8f}f, {offset_fs:.8f}f)",
        "-ex", "monitor resume",
        "-ex", "detach",
        "-ex", "quit",
    ]
    subprocess.run(gdb_cmd, check=True, capture_output=True, text=True)


def open_serial(port: str) -> int:
    fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    attrs = termios.tcgetattr(fd)
    attrs[0] = 0
    attrs[1] = 0
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    attrs[3] = 0
    attrs[4] = termios.B115200
    attrs[5] = termios.B115200
    attrs[6][termios.VMIN] = 0
    attrs[6][termios.VTIME] = 0
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    termios.tcflush(fd, termios.TCIFLUSH)
    return fd


def read_mcu_sample(fd: int, timeout_s: float = 4.0) -> dict:
    deadline = time.time() + timeout_s
    latest = None
    buf = b""
    while time.time() < deadline:
        r, _, _ = select.select([fd], [], [], 0.5)
        if fd not in r:
            continue
        chunk = os.read(fd, 4096)
        if not chunk:
            continue
        buf += chunk
        for line in buf.decode("utf-8", errors="replace").splitlines():
            if "demo_v1" in line and "a1s=" in line and "a2s=" in line:
                latest = line
    if latest is None:
        raise RuntimeError("No MCU telemetry captured.")

    match = TELEMETRY_RE.search(latest)
    if not match:
        raise RuntimeError(f"Failed to parse telemetry: {latest}")
    return {
        "mcu_1k_dbm": float(match.group(1)),
        "mcu_2k_dbm": float(match.group(2)),
        "vdda_mv": int(match.group(3)),
        "telemetry": latest,
    }


def sweep_offsets(start_v: float, stop_v: float, step_v: float) -> list[float]:
    values = []
    current = start_v
    while current <= stop_v + 1.0e-9:
        values.append(round(current, 3))
        current += step_v
    return values


def main() -> None:
    parser = argparse.ArgumentParser(description="Sweep PA4 offset and log scope + MCU FFT levels")
    parser.add_argument("--host", default="192.168.99.208", help="Scope IP")
    parser.add_argument("--port", default="/dev/cu.usbmodem2103", help="MCU serial port")
    parser.add_argument("--elf", default=os.path.join(PROJECT_ROOT, "build", "mzm_mainboard.elf"), help="ELF path")
    parser.add_argument("--output", default=os.path.join(PROJECT_ROOT, "reports", "pa4_bias_scan.csv"), help="CSV output path")
    parser.add_argument("--start", type=float, default=0.5, help="Start offset in volts")
    parser.add_argument("--stop", type=float, default=3.0, help="Stop offset in volts")
    parser.add_argument("--step", type=float, default=0.1, help="Offset step in volts")
    parser.add_argument("--settle", type=float, default=1.2, help="Settling time after each offset update")
    args = parser.parse_args()

    offsets = sweep_offsets(args.start, args.stop, args.step)
    rows = []
    fd = open_serial(args.port)

    try:
        with DHO924(args.host, timeout=8.0) as scope:
            for offset_v in offsets:
                set_dac_offset(args.elf, offset_v)
                time.sleep(args.settle)
                scope_1k = scope.read_fft_tone(1000.0, search_span_hz=200.0, reference_impedance_ohm=50.0)
                scope_2k = scope.read_fft_tone(2000.0, search_span_hz=200.0, reference_impedance_ohm=50.0)
                mcu = read_mcu_sample(fd)
                row = {
                    "offset_v": offset_v,
                    "scope_1k_freq_hz": round(scope_1k["measured_freq_hz"], 3),
                    "scope_1k_dbv": round(scope_1k["level_dbv"], 2),
                    "scope_1k_dbm": round(scope_1k["level_dbm"], 2),
                    "scope_2k_freq_hz": round(scope_2k["measured_freq_hz"], 3),
                    "scope_2k_dbv": round(scope_2k["level_dbv"], 2),
                    "scope_2k_dbm": round(scope_2k["level_dbm"], 2),
                    "mcu_1k_dbm": round(mcu["mcu_1k_dbm"], 2),
                    "mcu_2k_dbm": round(mcu["mcu_2k_dbm"], 2),
                    "vdda_mv": mcu["vdda_mv"],
                }
                rows.append(row)
                print(row)
    finally:
        os.close(fd)

    os.makedirs(os.path.dirname(args.output), exist_ok=True)
    with open(args.output, "w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    main()
