"""
tools/instruments/dho924.py — Rigol DHO924 Digital Oscilloscope controller

Talks to the DHO924 via raw SCPI over LAN (TCP port 5555).
No NI-VISA or proprietary driver required.

Quick start:
    from tools.instruments.dho924 import DHO924

    with DHO924("192.168.1.101") as scope:
        print(scope.idn())
        scope.autoscale()
        scope.set_timebase(1e-3)          # 1 ms/div
        scope.set_channel_scale(1, 1.0)   # CH1: 1 V/div
        scope.set_trigger(source=1, level=1.0)
        scope.run()
        scope.screenshot("reports/capture.png")
        times, volts = scope.get_waveform(channel=1)
"""

import os
import time
import struct
from .scpi_client import ScpiClient, ScpiError


class DHO924(ScpiClient):
    """High-level driver for the Rigol DHO924 4-channel oscilloscope."""

    def __init__(self, host: str, port: int = 5555, timeout: float = 10.0):
        super().__init__(host, port, timeout)

    # ── acquisition control ───────────────────────────────────────────────────

    def run(self):
        """Start continuous acquisition."""
        self.send(":RUN")

    def stop(self):
        """Stop acquisition (freeze display)."""
        self.send(":STOP")

    def single(self):
        """Arm for a single trigger."""
        self.send(":SINGle")

    def autoscale(self):
        """Run autoscale. Blocks until complete (~3 s)."""
        self.send(":AUToscale")
        time.sleep(4.0)

    # ── timebase ─────────────────────────────────────────────────────────────

    def set_timebase(self, seconds_per_div: float):
        """Set horizontal scale (seconds/div)."""
        self.send(f":TIMebase:SCALe {seconds_per_div:.6e}")

    def get_timebase(self) -> float:
        return float(self.query(":TIMebase:SCALe?"))

    def set_timebase_offset(self, offset: float):
        self.send(f":TIMebase:OFFSet {offset:.6e}")

    # ── channels ──────────────────────────────────────────────────────────────

    def channel_on(self, ch: int):
        self.send(f":CHANnel{ch}:DISPlay ON")

    def channel_off(self, ch: int):
        self.send(f":CHANnel{ch}:DISPlay OFF")

    def set_channel_scale(self, ch: int, volts_per_div: float):
        """Set vertical scale for channel ch (1–4)."""
        self.send(f":CHANnel{ch}:SCALe {volts_per_div:.6e}")

    def get_channel_scale(self, ch: int) -> float:
        return float(self.query(f":CHANnel{ch}:SCALe?"))

    def set_channel_offset(self, ch: int, volts: float):
        self.send(f":CHANnel{ch}:OFFSet {volts:.6e}")

    def set_channel_coupling(self, ch: int, coupling: str = "DC"):
        """coupling: DC | AC | GND"""
        self.send(f":CHANnel{ch}:COUPling {coupling.upper()}")

    def set_channel_probe(self, ch: int, ratio: float = 1.0):
        """Set probe attenuation ratio (1, 10, 100 …)."""
        self.send(f":CHANnel{ch}:PROBe {ratio:.0f}")

    # ── trigger ───────────────────────────────────────────────────────────────

    def set_trigger(self, source: int = 1, level: float = 0.0,
                    slope: str = "POS", mode: str = "EDGE"):
        """Configure edge trigger on channel source."""
        self.send(f":TRIGger:MODE {mode}")
        self.send(f":TRIGger:EDGe:SOURce CHANnel{source}")
        self.send(f":TRIGger:EDGe:SLOPe {slope}")
        self.send(f":TRIGger:EDGe:LEVel {level:.6e}")

    def set_trigger_sweep(self, sweep: str = "AUTO"):
        """sweep: AUTO | NORMal | SINGle"""
        self.send(f":TRIGger:SWEep {sweep}")

    # ── measurements ─────────────────────────────────────────────────────────

    def measure(self, item: str, ch: int = 1) -> float:
        """
        Query a built-in measurement.
        Common items: VMAX, VMIN, VAMP, VRMS, FREQ, PERI, RISE, FALL, DUTY
        """
        result = self.query(f":MEASure:ITEM? {item},CHANnel{ch}")
        try:
            return float(result)
        except ValueError:
            return float("nan")

    def measure_freq(self, ch: int = 1) -> float:
        return self.measure("FREQ", ch)

    def measure_vpp(self, ch: int = 1) -> float:
        return self.measure("VAMP", ch)

    def measure_vrms(self, ch: int = 1) -> float:
        return self.measure("VRMS", ch)

    def measure_vmax(self, ch: int = 1) -> float:
        return self.measure("VMAX", ch)

    def measure_vmin(self, ch: int = 1) -> float:
        return self.measure("VMIN", ch)

    # ── waveform data ─────────────────────────────────────────────────────────

    def get_waveform(self, channel: int = 1,
                     mode: str = "NORMal") -> tuple[list[float], list[float]]:
        """
        Download waveform data for `channel`.
        Returns (time_s, voltage_v) as lists of floats.

        mode: NORMal (screen points) | RAW (memory)
        """
        self.stop()
        self.send(f":WAVeform:SOURce CHANnel{channel}")
        self.send(f":WAVeform:MODE {mode}")
        self.send(":WAVeform:FORMat BYTE")

        # Read preamble: format,type,points,count,xincrement,xorigin,xref,yincrement,yorigin,yref
        preamble = self.query(":WAVeform:PREamble?").split(",")
        x_inc    = float(preamble[4])
        x_orig   = float(preamble[5])
        x_ref    = float(preamble[6])
        y_inc    = float(preamble[7])
        y_orig   = float(preamble[8])
        y_ref    = float(preamble[9])

        self.send(":WAVeform:DATA?")
        raw = self.read_binary()
        samples = struct.unpack(f"{len(raw)}B", raw)

        times  = [x_orig + (i - x_ref) * x_inc for i in range(len(samples))]
        volts  = [(s - y_orig - y_ref) * y_inc  for s in samples]
        return times, volts

    # ── screenshot ────────────────────────────────────────────────────────────

    def screenshot(self, path: str = "reports/scope.png"):
        """
        Capture the screen and save as PNG.
        The DHO924 returns a BMP via :DISPlay:DATA?
        We save it as-is (BMP) unless pillow is available to convert.
        """
        self.send(":DISPlay:DATA? ON,OFF,PNG")
        data = self.read_binary()

        # Ensure directory exists
        os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)

        with open(path, "wb") as f:
            f.write(data)
        print(f"[scope] Screenshot saved → {path}")
        return path
