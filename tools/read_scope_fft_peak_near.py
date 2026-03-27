#!/usr/bin/env python3
"""
Read the local FFT peak nearest a requested frequency from a Rigol DHO900 scope.

Example:
    python3 tools/read_scope_fft_peak_near.py 192.168.99.208 1000 --span 200
"""

import argparse
import os
import sys

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.dirname(SCRIPT_DIR)
if PROJECT_ROOT not in sys.path:
    sys.path.insert(0, PROJECT_ROOT)

from tools.instruments import DHO924


def main():
    parser = argparse.ArgumentParser(description="Read the FFT peak nearest a requested frequency")
    parser.add_argument("host", help="Scope IP address")
    parser.add_argument("target_hz", type=float, help="Target frequency in Hz")
    parser.add_argument("--span", type=float, default=200.0, help="Search span in Hz around the target")
    parser.add_argument("--math", type=int, default=1, help="Math FFT trace index")
    parser.add_argument("--impedance", type=float, default=50.0, help="Reference impedance for dBm conversion")
    parser.add_argument("--tolerance", type=float, default=None, help="Accepted frequency error in Hz")
    parser.add_argument("--attempts", type=int, default=3, help="Retry count if the returned peak is outside tolerance")
    args = parser.parse_args()

    with DHO924(args.host, timeout=8.0) as scope:
        peak = scope.read_fft_tone(
            args.target_hz,
            search_span_hz=args.span,
            math_index=args.math,
            reference_impedance_ohm=args.impedance,
            tolerance_hz=args.tolerance,
            max_attempts=args.attempts,
        )

    print(
        f"target_hz={peak['target_hz']:.3f} measured_freq_hz={peak['measured_freq_hz']:.3f} "
        f"level={peak['level_text']} accepted={peak['accepted']}"
    )
    if peak["level_dbm"] is not None:
        print(f"level_dbm={peak['level_dbm']:.3f}")


if __name__ == "__main__":
    main()
