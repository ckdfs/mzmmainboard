"""
tools/instruments/__init__.py

Convenience imports for the instruments package.

    from tools.instruments import DHO924, DG852

Requires: pip install pyvisa pyvisa-py
"""

from .dho924 import DHO924
from .dg852 import DG852

__all__ = ["DHO924", "DG852"]
