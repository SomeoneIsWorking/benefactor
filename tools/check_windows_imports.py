"""Reject a Windows release executable with unbundled DLL dependencies."""

from __future__ import annotations

import subprocess
from pathlib import Path

SYSTEM_DLLS = frozenset(
    {
        "advapi32.dll",
        "gdi32.dll",
        "imm32.dll",
        "iphlpapi.dll",
        "kernel32.dll",
        "ole32.dll",
        "oleaut32.dll",
        "setupapi.dll",
        "shell32.dll",
        "user32.dll",
        "version.dll",
        "winhttp.dll",
        "winmm.dll",
        "ws2_32.dll",
    }
)
#: DLLs that ship with Windows and are therefore allowed above. `winhttp.dll` is
#: here because the update check asks it directly instead of parsing a URL in the
#: port; it has been a system component since Windows 2000, so the package still
#: runs on a stock machine. A DLL that a player would have to install never
#: belongs in this set.

#: The Universal C Runtime, a part of Windows since version 10, is imported by the
#: names of its API sets.
UCRT_PREFIX = "api-ms-win-crt-"


def unbundled_imports(import_table: str, packaged_dlls: set[str]) -> list[str]:
    """List PE imports that are neither Windows system DLLs nor in the package."""
    imports = {
        line.partition("DLL Name:")[2].strip().lower()
        for line in import_table.splitlines()
        if "DLL Name:" in line
    }
    if not imports:
        raise ValueError("objdump did not report any PE DLL imports")
    provided = SYSTEM_DLLS | {name.lower() for name in packaged_dlls}
    return sorted(name for name in imports - provided if not name.startswith(UCRT_PREFIX))


def check(executable: Path, objdump: Path) -> None:
    """Refuse an executable that needs a DLL its package does not bring."""
    inspected = subprocess.run(
        [str(objdump), "-p", str(executable)], check=True, capture_output=True, text=True
    )
    packaged = {path.name for path in executable.parent.glob("*.dll")}
    missing = unbundled_imports(inspected.stdout, packaged)
    if missing:
        raise SystemExit("Windows import check: unbundled DLLs: " + ", ".join(missing))
    print("Windows import check: all non-system DLL imports are bundled")
