"""The game's addresses by name, from the symbol maps of benefactor-decomp."""

from __future__ import annotations

import re
from functools import cache

from tools.paths import ROOT

SYMBOLS = ROOT / "vendor/benefactor-decomp/config/symbols"
ENTRY = re.compile(r"^(\w+) = 0x([0-9A-Fa-f]+);", re.MULTILINE)


@cache
def _image(image: str) -> dict[str, int]:
    text = (SYMBOLS / f"{image}.txt").read_text(encoding="utf-8")
    return {name: int(address, 16) for name, address in ENTRY.findall(text)}


def address(image: str, name: str) -> int:
    """Where `name` is while `image` runs; `ram` is the memory outside every image."""
    return _image(image)[name]
