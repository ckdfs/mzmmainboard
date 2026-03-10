#!/usr/bin/env python3
"""
flash.py — STM32 OpenOCD flash + optional serial monitor launcher

Usage:
    python tools/flash.py                                 # flash default ELF
    python tools/flash.py --elf build/mzm_mainboard.elf  # explicit ELF
    python tools/flash.py --monitor                       # flash then open UART monitor
    python tools/flash.py --monitor --port COM3           # with explicit port
    python tools/flash.py --verify                        # flash + verify
    python tools/flash.py --reset-only                    # just reset the target

Requires: openocd on PATH, arm-none-eabi-size on PATH (optional)
"""

import sys
import os
import argparse
import subprocess
import shutil

# ── project-relative defaults ──────────────────────────────────────────────────
SCRIPT_DIR   = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.normpath(os.path.join(SCRIPT_DIR, ".."))
DEFAULT_ELF  = os.path.join(PROJECT_ROOT, "build", "mzm_mainboard.elf")

# OpenOCD config — adjust if you use a different probe or target cfg
OPENOCD_INTERFACE = "interface/stlink.cfg"
OPENOCD_TARGET    = "target/stm32f4x.cfg"

def find_openocd():
    ocd = shutil.which("openocd")
    if ocd:
        return ocd
    # common Windows install paths
    candidates = [
        r"C:\Program Files\OpenOCD\bin\openocd.exe",
        r"C:\ProgramData\chocolatey\bin\openocd.exe",
        r"C:\msys64\mingw64\bin\openocd.exe",
    ]
    for c in candidates:
        if os.path.isfile(c):
            return c
    return None

def print_size(elf):
    size_tool = shutil.which("arm-none-eabi-size")
    if size_tool and os.path.isfile(elf):
        result = subprocess.run([size_tool, elf], capture_output=True, text=True)
        if result.returncode == 0:
            print(result.stdout.strip())

def run_openocd(openocd, commands, verbose=False):
    """Run openocd with a sequence of TCL commands."""
    cmd = [
        openocd,
        "-f", OPENOCD_INTERFACE,
        "-f", OPENOCD_TARGET,
        "-c", "; ".join(commands),
    ]
    print(f"[flash] Running: {' '.join(cmd)}")
    result = subprocess.run(cmd, capture_output=not verbose, text=True)
    if verbose:
        return result.returncode
    if result.returncode != 0:
        print(result.stdout)
        print(result.stderr)
    return result.returncode

def do_flash(elf, verify=True, verbose=False):
    openocd = find_openocd()
    if not openocd:
        print("ERROR: openocd not found on PATH.")
        print("Install via: choco install openocd  OR  set PATH manually.")
        sys.exit(1)

    if not os.path.isfile(elf):
        print(f"ERROR: ELF not found: {elf}")
        print("Build first with: cmake --build build/")
        sys.exit(1)

    print(f"[flash] ELF: {elf}")
    print_size(elf)

    # Use forward slashes — OpenOCD on Windows requires them
    elf_path = elf.replace("\\", "/")
    verify_arg = "verify " if verify else ""
    commands = [
        "init",
        "reset halt",
        f"program {{{elf_path}}} {verify_arg}reset exit",
    ]
    rc = run_openocd(openocd, commands, verbose=verbose)
    if rc == 0:
        print("[flash] Flash successful.")
    else:
        print(f"[flash] Flash FAILED (exit code {rc}).")
        sys.exit(rc)

def do_reset(verbose=False):
    openocd = find_openocd()
    if not openocd:
        print("ERROR: openocd not found.")
        sys.exit(1)
    commands = ["init", "reset run", "exit"]
    rc = run_openocd(openocd, commands, verbose=verbose)
    if rc == 0:
        print("[flash] Target reset.")
    else:
        print(f"[flash] Reset FAILED (exit code {rc}).")
        sys.exit(rc)

def do_monitor(port, baud, save):
    monitor_script = os.path.join(SCRIPT_DIR, "uart_monitor.py")
    cmd = [sys.executable, monitor_script]
    if port:
        cmd.append(port)
    cmd += ["--baud", str(baud)]
    if save:
        cmd.append("--save")
    print(f"[flash] Launching UART monitor: {' '.join(cmd)}")
    # Replace current process with monitor (blocking)
    try:
        subprocess.run(cmd)
    except KeyboardInterrupt:
        pass

def main():
    parser = argparse.ArgumentParser(description="Flash STM32 via OpenOCD and optionally open UART monitor")
    parser.add_argument("--elf", default=DEFAULT_ELF, help="Path to ELF file")
    parser.add_argument("--verify", action="store_true", default=True, help="Verify flash after write (default: on)")
    parser.add_argument("--no-verify", dest="verify", action="store_false", help="Skip flash verification")
    parser.add_argument("--monitor", "-m", action="store_true", help="Open UART monitor after flashing")
    parser.add_argument("--port", "-p", help="Serial port for monitor (e.g. COM3)")
    parser.add_argument("--baud", "-b", type=int, default=115200, help="Baud rate for monitor (default: 115200)")
    parser.add_argument("--save", "-s", action="store_true", help="Save UART log to reports/")
    parser.add_argument("--reset-only", action="store_true", help="Just reset the target, do not flash")
    parser.add_argument("--verbose", "-v", action="store_true", help="Show full OpenOCD output")
    args = parser.parse_args()

    if args.reset_only:
        do_reset(verbose=args.verbose)
    else:
        do_flash(args.elf, verify=args.verify, verbose=args.verbose)

    if args.monitor:
        do_monitor(args.port, args.baud, args.save)

if __name__ == "__main__":
    main()
