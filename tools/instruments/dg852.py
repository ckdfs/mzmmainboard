"""
tools/instruments/dg852.py — Rigol DG852 Pro Function/Arbitrary Waveform Generator

Talks to the DG852 via raw SCPI over LAN (TCP port 5555).
No NI-VISA or proprietary driver required.

Quick start:
    from tools.instruments.dg852 import DG852

    with DG852("192.168.1.102") as gen:
        print(gen.idn())

        # CH1: 1 kHz sine, 1 Vpp, 0 V offset, 50 Ω load
        gen.sine(ch=1, freq=1e3, amp=1.0, offset=0.0)
        gen.output_on(1)

        # CH2: square wave, 50% duty
        gen.square(ch=2, freq=10e3, amp=3.3, offset=1.65, duty=50.0)
        gen.output_on(2)

        # Ramp down
        gen.output_off(1)
        gen.output_off(2)
"""

import time
from .scpi_client import ScpiClient, ScpiError


class DG852(ScpiClient):
    """High-level driver for the Rigol DG852 Pro 2-channel signal generator."""

    # ── output on/off ─────────────────────────────────────────────────────────

    def output_on(self, ch: int = 1):
        self.send(f":OUTPut{ch} ON")

    def output_off(self, ch: int = 1):
        self.send(f":OUTPut{ch} OFF")

    def is_output_on(self, ch: int = 1) -> bool:
        return self.query(f":OUTPut{ch}?").upper().strip() in ("ON", "1")

    # ── load impedance ────────────────────────────────────────────────────────

    def set_load(self, ch: int, ohms: float | str):
        """
        Set output load:
          ohms: numeric Ω value (1 – 10000) or 'INF' for high-Z / open
        """
        if str(ohms).upper() == "INF":
            self.send(f":OUTPut{ch}:LOAD INFinity")
        else:
            self.send(f":OUTPut{ch}:LOAD {float(ohms):.1f}")

    # ── waveform helpers ──────────────────────────────────────────────────────

    def _apply(self, ch: int, waveform: str, freq: float, amp: float,
               offset: float, phase: float = 0.0):
        """Generic APPLY command builder."""
        self.send(
            f":SOURce{ch}:APPLy:{waveform} "
            f"{freq:.6e},{amp:.6e},{offset:.6e},{phase:.3f}"
        )

    def sine(self, ch: int = 1, freq: float = 1e3, amp: float = 1.0,
             offset: float = 0.0, phase: float = 0.0):
        """Output a sine wave."""
        self._apply(ch, "SINusoid", freq, amp, offset, phase)

    def square(self, ch: int = 1, freq: float = 1e3, amp: float = 1.0,
               offset: float = 0.0, duty: float = 50.0, phase: float = 0.0):
        """Output a square wave with given duty cycle (%)."""
        self._apply(ch, "SQUare", freq, amp, offset, phase)
        self.send(f":SOURce{ch}:FUNCtion:SQUare:DCYCle {duty:.2f}")

    def ramp(self, ch: int = 1, freq: float = 1e3, amp: float = 1.0,
             offset: float = 0.0, symmetry: float = 50.0, phase: float = 0.0):
        """Output a ramp/triangle wave. symmetry 0–100 %."""
        self._apply(ch, "RAMP", freq, amp, offset, phase)
        self.send(f":SOURce{ch}:FUNCtion:RAMP:SYMMetry {symmetry:.2f}")

    def pulse(self, ch: int = 1, freq: float = 1e3, amp: float = 1.0,
              offset: float = 0.0, width: float | None = None,
              duty: float = 50.0):
        """Output a pulse. Specify width (seconds) OR duty cycle (%)."""
        self._apply(ch, "PULSe", freq, amp, offset)
        if width is not None:
            self.send(f":SOURce{ch}:PULSe:WIDTh {width:.6e}")
        else:
            period = 1.0 / freq
            self.send(f":SOURce{ch}:PULSe:WIDTh {period * duty / 100:.6e}")

    def noise(self, ch: int = 1, amp: float = 1.0, offset: float = 0.0):
        """Output white noise."""
        self.send(f":SOURce{ch}:APPLy:NOISe {amp:.6e},{offset:.6e}")

    def dc(self, ch: int = 1, level: float = 0.0):
        """Output a DC voltage level."""
        self.send(f":SOURce{ch}:APPLy:DC 1,1,{level:.6e}")

    # ── low-level parameter setters ───────────────────────────────────────────

    def set_freq(self, ch: int, freq: float):
        self.send(f":SOURce{ch}:FREQuency {freq:.6e}")

    def set_amp(self, ch: int, amp: float):
        self.send(f":SOURce{ch}:VOLTage {amp:.6e}")

    def set_offset(self, ch: int, offset: float):
        self.send(f":SOURce{ch}:VOLTage:OFFSet {offset:.6e}")

    def set_phase(self, ch: int, phase_deg: float):
        self.send(f":SOURce{ch}:PHASe {phase_deg:.3f}")

    # ── modulation ────────────────────────────────────────────────────────────

    def fm(self, ch: int = 1, carrier_freq: float = 1e3,
           dev_freq: float = 100.0, mod_freq: float = 10.0,
           carrier_amp: float = 1.0):
        """Set up FM modulation."""
        self.sine(ch, freq=carrier_freq, amp=carrier_amp)
        self.send(f":SOURce{ch}:FM:STATe ON")
        self.send(f":SOURce{ch}:FM:DEViation {dev_freq:.6e}")
        self.send(f":SOURce{ch}:FM:INTernal:FREQuency {mod_freq:.6e}")

    def am(self, ch: int = 1, carrier_freq: float = 1e3,
           depth: float = 100.0, mod_freq: float = 10.0,
           carrier_amp: float = 1.0):
        """Set up AM modulation. depth in %."""
        self.sine(ch, freq=carrier_freq, amp=carrier_amp)
        self.send(f":SOURce{ch}:AM:STATe ON")
        self.send(f":SOURce{ch}:AM:DEPTh {depth:.2f}")
        self.send(f":SOURce{ch}:AM:INTernal:FREQuency {mod_freq:.6e}")

    # ── burst ─────────────────────────────────────────────────────────────────

    def burst(self, ch: int = 1, cycles: int = 5, period: float = 1e-3):
        """Configure N-cycle burst mode."""
        self.send(f":SOURce{ch}:BURSt:STATe ON")
        self.send(f":SOURce{ch}:BURSt:MODE TRIGgered")
        self.send(f":SOURce{ch}:BURSt:NCYCles {cycles}")
        self.send(f":SOURce{ch}:BURSt:INTernal:PERiod {period:.6e}")

    def burst_off(self, ch: int = 1):
        self.send(f":SOURce{ch}:BURSt:STATe OFF")

    # ── sweep ─────────────────────────────────────────────────────────────────

    def sweep(self, ch: int = 1, start: float = 100.0, stop: float = 1e4,
              time_s: float = 1.0, log: bool = False):
        """Configure a frequency sweep."""
        self.send(f":SOURce{ch}:FREQuency:STARt {start:.6e}")
        self.send(f":SOURce{ch}:FREQuency:STOP {stop:.6e}")
        self.send(f":SOURce{ch}:SWEep:TIME {time_s:.6e}")
        self.send(f":SOURce{ch}:SWEep:SPACing {'LOG' if log else 'LINear'}")
        self.send(f":SOURce{ch}:SWEep:STATe ON")

    def sweep_off(self, ch: int = 1):
        self.send(f":SOURce{ch}:SWEep:STATe OFF")

    # ── query helpers ─────────────────────────────────────────────────────────

    def get_freq(self, ch: int = 1) -> float:
        return float(self.query(f":SOURce{ch}:FREQuency?"))

    def get_amp(self, ch: int = 1) -> float:
        return float(self.query(f":SOURce{ch}:VOLTage?"))

    def get_waveform_type(self, ch: int = 1) -> str:
        return self.query(f":SOURce{ch}:FUNCtion?").strip()
