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
import math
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

    def get_waveform_source(self, source: str, mode: str = "NORMal") -> tuple[list[float], list[float]]:
        """
        Download waveform data for an arbitrary source, e.g. CHANnel1 or MATH1.
        Returns (x_values, y_values) using the source's native preamble scaling.
        """
        self.stop()
        self.send(f":WAVeform:SOURce {source}")
        self.send(f":WAVeform:MODE {mode}")
        self.send(":WAVeform:FORMat BYTE")

        preamble = self.query(":WAVeform:PREamble?").split(",")
        x_inc = float(preamble[4])
        x_orig = float(preamble[5])
        x_ref = float(preamble[6])
        y_inc = float(preamble[7])
        y_orig = float(preamble[8])
        y_ref = float(preamble[9])

        self.send(":WAVeform:DATA?")
        raw = self.read_binary()
        samples = struct.unpack(f"{len(raw)}B", raw)

        xs = [x_orig + (i - x_ref) * x_inc for i in range(len(samples))]
        ys = [(s - y_orig - y_ref) * y_inc for s in samples]
        return xs, ys

    @staticmethod
    def _parse_freq_to_hz(text: str) -> float:
        value = text.strip().lower()
        if value.endswith("mhz"):
            return float(value[:-3]) * 1.0e6
        if value.endswith("khz"):
            return float(value[:-3]) * 1.0e3
        if value.endswith("hz"):
            return float(value[:-2])
        return float(value)

    @staticmethod
    def _parse_level_db(text: str) -> float:
        value = text.strip().lower()
        for suffix in ("dbv", "dbm", "db"):
            if value.endswith(suffix):
                return float(value[:-len(suffix)])
        return float(value)

    def get_fft_settings(self, math_index: int = 1) -> dict:
        """Return FFT source and axis settings for the selected math trace."""
        prefix = f":MATH{math_index}:FFT"
        return {
            "source": self.query(f"{prefix}:SOURce?"),
            "window": self.query(f"{prefix}:WINDow?"),
            "unit": self.query(f"{prefix}:UNIT?"),
            "start_hz": float(self.query(f"{prefix}:FREQuency:STARt?")),
            "end_hz": float(self.query(f"{prefix}:FREQuency:END?")),
        }

    def get_fft_peak_table(self, math_index: int = 1) -> list[dict]:
        """Return the FFT peak-search table as parsed rows."""
        rows = []
        response = self.query(f":MATH{math_index}:FFT:SEARch:RES?")
        for line in response.splitlines():
            parts = [part.strip() for part in line.split(",")]
            if len(parts) != 3:
                continue
            rows.append({
                "index": parts[0],
                "frequency": parts[1],
                "level": parts[2],
            })
        return rows

    def find_fft_peak_near(self, target_hz: float, search_span_hz: float = 200.0, math_index: int = 1) -> dict:
        """
        Narrow the FFT frequency window around target_hz, run peak search, and
        return the closest local peak. The original FFT display settings are
        restored before returning. Calls should be serialized because this
        method temporarily mutates shared FFT instrument state.
        """
        prefix = f":MATH{math_index}:FFT"
        orig_start = self.query(f"{prefix}:FREQuency:STARt?").strip()
        orig_end = self.query(f"{prefix}:FREQuency:END?").strip()
        orig_enable = self.query(f"{prefix}:SEARch:ENABle?").strip()
        orig_num = self.query(f"{prefix}:SEARch:NUM?").strip()
        orig_order = self.query(f"{prefix}:SEARch:ORDer?").strip()

        full_start_hz = float(orig_start)
        full_end_hz = float(orig_end)
        half_span_hz = max(search_span_hz / 2.0, 1.0)
        narrow_start_hz = max(full_start_hz, target_hz - half_span_hz)
        narrow_end_hz = min(full_end_hz, target_hz + half_span_hz)
        if narrow_end_hz <= narrow_start_hz:
            raise ScpiError("Requested FFT search span is outside the current FFT view.")

        try:
            self.send(f"{prefix}:SEARch:ENABle ON")
            self.send(f"{prefix}:SEARch:NUM 15")
            self.send(f"{prefix}:SEARch:ORDer FREQorder")
            self.send(f"{prefix}:FREQuency:STARt {narrow_start_hz:.6f}")
            self.send(f"{prefix}:FREQuency:END {narrow_end_hz:.6f}")
            time.sleep(0.3)

            peaks = self.get_fft_peak_table(math_index)
            if not peaks:
                raise ScpiError("No FFT peaks were returned in the narrowed search window.")

            best = min(
                peaks,
                key=lambda peak: abs(self._parse_freq_to_hz(peak["frequency"]) - target_hz),
            )
            best_freq_hz = self._parse_freq_to_hz(best["frequency"])
            best_level_db = self._parse_level_db(best["level"])
            return {
                "target_hz": target_hz,
                "measured_freq_hz": best_freq_hz,
                "level_dbv": best_level_db,
                "level_text": best["level"],
                "search_span_hz": search_span_hz,
            }
        finally:
            self.send(f"{prefix}:SEARch:ENABle {'ON' if orig_enable == '1' else 'OFF'}")
            self.send(f"{prefix}:FREQuency:STARt {orig_start}")
            self.send(f"{prefix}:FREQuency:END {orig_end}")
            self.send(f"{prefix}:SEARch:NUM {orig_num}")
            self.send(f"{prefix}:SEARch:ORDer {orig_order}")

    def read_fft_tone(self, target_hz: float, search_span_hz: float = 200.0,
                      math_index: int = 1, reference_impedance_ohm: float = 50.0,
                      tolerance_hz: float | None = None, max_attempts: int = 3) -> dict:
        """
        Return a stable FFT tone readout near target_hz with both dBV and dBm.
        """
        if tolerance_hz is None:
            tolerance_hz = max(search_span_hz / 4.0, 20.0)

        best_peak = None
        for _ in range(max_attempts):
            peak = self.find_fft_peak_near(target_hz, search_span_hz=search_span_hz, math_index=math_index)
            best_peak = peak
            if abs(peak["measured_freq_hz"] - target_hz) <= tolerance_hz:
                break
        if best_peak is None:
            raise ScpiError("Unable to read FFT tone.")

        peak = best_peak
        result = dict(peak)
        if reference_impedance_ohm > 0.0:
            result["level_dbm"] = peak["level_dbv"] + (10.0 * math.log10(1000.0 / reference_impedance_ohm))
        else:
            result["level_dbm"] = None
        result["tolerance_hz"] = tolerance_hz
        result["accepted"] = abs(peak["measured_freq_hz"] - target_hz) <= tolerance_hz
        return result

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
