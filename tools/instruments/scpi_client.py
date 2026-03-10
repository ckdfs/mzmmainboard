"""
tools/instruments/scpi_client.py — Low-level SCPI over TCP/LAN transport

Most Rigol bench instruments expose a raw SCPI socket on TCP port 5555.
This module provides a thin wrapper that:
  - Connects via socket (no NI-VISA or proprietary driver needed)
  - Sends commands and reads responses
  - Handles query / binary block read

Usage:
    from tools.instruments.scpi_client import ScpiClient
    inst = ScpiClient("192.168.1.100")
    inst.connect()
    print(inst.query("*IDN?"))
    inst.close()

Or as a context manager:
    with ScpiClient("192.168.1.100") as inst:
        print(inst.query("*IDN?"))
"""

import socket
import time


SCPI_PORT    = 5555
RECV_BUF     = 4096
TIMEOUT_S    = 5.0
CONNECT_TIMEOUT_S = 3.0


class ScpiError(Exception):
    pass


class ScpiClient:
    def __init__(self, host: str, port: int = SCPI_PORT, timeout: float = TIMEOUT_S):
        self.host    = host
        self.port    = port
        self.timeout = timeout
        self._sock: socket.socket | None = None

    # ── connection ────────────────────────────────────────────────────────────

    def connect(self):
        self._sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self._sock.settimeout(CONNECT_TIMEOUT_S)
        try:
            self._sock.connect((self.host, self.port))
        except (socket.timeout, ConnectionRefusedError, OSError) as e:
            self._sock = None
            raise ScpiError(f"Cannot connect to {self.host}:{self.port} — {e}") from e
        self._sock.settimeout(self.timeout)
        return self

    def close(self):
        if self._sock:
            try:
                self._sock.close()
            except OSError:
                pass
            self._sock = None

    def __enter__(self):
        return self.connect()

    def __exit__(self, *_):
        self.close()

    def _check(self):
        if self._sock is None:
            raise ScpiError("Not connected. Call connect() first.")

    # ── send / receive ────────────────────────────────────────────────────────

    def send(self, cmd: str):
        """Send a SCPI command (no response expected)."""
        self._check()
        msg = (cmd.strip() + "\n").encode()
        self._sock.sendall(msg)

    def read(self) -> str:
        """Read a line response."""
        self._check()
        buf = b""
        while not buf.endswith(b"\n"):
            chunk = self._sock.recv(RECV_BUF)
            if not chunk:
                break
            buf += chunk
        return buf.decode().strip()

    def query(self, cmd: str) -> str:
        """Send a command and return the response string."""
        self.send(cmd)
        return self.read()

    def read_binary(self) -> bytes:
        """
        Read an IEEE 488.2 definite-length binary block (#NXXXXXXX...).
        Used for waveform data transfers.
        """
        self._check()
        # Read '#'
        header = b""
        while len(header) < 2:
            header += self._sock.recv(2 - len(header))
        assert header[0:1] == b"#", f"Expected '#', got {header!r}"
        n_digits = int(header[1:2])
        length_bytes = b""
        remaining = n_digits
        while remaining > 0:
            chunk = self._sock.recv(remaining)
            length_bytes += chunk
            remaining -= len(chunk)
        data_len = int(length_bytes)
        data = b""
        while len(data) < data_len:
            chunk = self._sock.recv(min(RECV_BUF, data_len - len(data)))
            if not chunk:
                break
            data += chunk
        # consume trailing newline
        self._sock.recv(1)
        return data

    # ── utility ───────────────────────────────────────────────────────────────

    def idn(self) -> str:
        return self.query("*IDN?")

    def reset(self):
        self.send("*RST")
        time.sleep(2.0)

    def clear(self):
        self.send("*CLS")

    def opc(self) -> bool:
        return self.query("*OPC?").strip() == "1"

    def wait_opc(self, timeout: float = 10.0):
        """Block until the instrument reports operation complete."""
        deadline = time.monotonic() + timeout
        self.send("*OPC")
        while time.monotonic() < deadline:
            if self.query("*OPC?").strip() == "1":
                return
            time.sleep(0.1)
        raise ScpiError("Timeout waiting for OPC")
