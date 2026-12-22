"""Refuse a macOS app that only starts on the Mac that built it."""

from __future__ import annotations

import os
import plistlib
import re
import subprocess
from pathlib import Path

SYSTEM_FOLDERS = ("/usr/lib/", "/System/")
IN_THE_APP = ("@rpath/", "@executable_path/", "@loader_path/")
NO_DISKS = "no disks were given and none are set up"
MACH_O = frozenset(
    {b"\xcf\xfa\xed\xfe", b"\xce\xfa\xed\xfe", b"\xca\xfe\xba\xbe", b"\xca\xfe\xba\xbf"}
)
"""How a 64-bit, a 32-bit and a universal program or library start."""


def programs(app: Path) -> list[Path]:
    found = []
    for path in sorted(app.rglob("*")):
        if path.is_file():
            with path.open("rb") as handle:
                if handle.read(4) in MACH_O:
                    found.append(path)
    return found


def foreign_libraries(listing: str, bundled: set[str]) -> list[str]:
    """The libraries in `otool -L`'s listing that neither macOS nor the app brings."""
    needed = re.findall(r"^\s+(\S.*?) \(compatibility version", listing, re.MULTILINE)
    if not needed:
        raise ValueError("otool did not report any libraries")
    return sorted(
        {
            library
            for library in needed
            if not library.startswith(SYSTEM_FOLDERS)
            and not (library.startswith(IN_THE_APP) and Path(library).name in bundled)
        }
    )


def oldest_macos(commands: str) -> str:
    """The oldest macOS that `otool -l`'s listing says the program was built for."""
    found = re.findall(r"^\s+minos (\d+(?:\.\d+)*)$", commands, re.MULTILINE)
    if not found:
        raise ValueError("otool did not report the macOS version")
    return max(found, key=version_key)


def version_key(version: str) -> tuple[int, ...]:
    parts = [int(part) for part in version.split(".")]
    return tuple(parts + [0] * (3 - len(parts)))


def _otool(option: str, path: Path) -> str:
    return subprocess.run(
        ["otool", option, str(path)], check=True, capture_output=True, text=True
    ).stdout


def check(app: Path, promised: str) -> str:
    """Refuse libraries a player's Mac lacks; return the oldest macOS the app runs on."""
    inside = programs(app)
    if not inside:
        raise SystemExit(f"macOS app check: {app.name} holds no program")
    bundled = {path.name for path in inside}
    needs = []
    for path in inside:
        name = path.relative_to(app)
        if foreign := foreign_libraries(_otool("-L", path), bundled):
            raise SystemExit(f"macOS app check: {name} needs {', '.join(foreign)}")
        needs.append(oldest_macos(_otool("-l", path)))
    oldest = max(needs, key=version_key)
    if version_key(oldest) > version_key(promised):
        raise SystemExit(f"macOS app check: it needs macOS {oldest}; we promise {promised}")
    print(f"macOS app check: {len(inside)} program(s), nothing from outside, macOS {oldest}")
    return oldest


def state_oldest_macos(app: Path, version: str) -> None:
    """Have an older macOS say what the app needs instead of failing to start it."""
    path = app / "Contents/Info.plist"
    info = plistlib.loads(path.read_bytes())
    info["LSMinimumSystemVersion"] = version
    path.write_bytes(plistlib.dumps(info))


def check_start(executable: Path, empty: Path) -> None:
    """Start the program where no disks are set up: it must load, say so and end."""
    environment = {k: v for k, v in os.environ.items() if not k.startswith("BENEFACTOR_")}
    environment |= {"RECOMPLAUNCHER": "1", "RECOMPLAUNCHER_DATA": str(empty)}
    ended = subprocess.run(
        [str(executable), "--hidden"],
        env=environment,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        timeout=60,
        check=False,
    )
    if ended.returncode != 1 or NO_DISKS not in ended.stdout:
        raise SystemExit(
            f"macOS app check: started without disks, it ended with {ended.returncode}: "
            + ended.stdout[-2000:]
        )
    print("macOS app check: it starts, and a hidden start without disks ends with the reason")
