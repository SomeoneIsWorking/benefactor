"""The compilers and libraries target-platform pins, for the packages made on Linux."""

from __future__ import annotations

import os
import subprocess
import sys
from pathlib import Path

from tools.shared_checkouts import TARGET_PLATFORM, resolve_tree


def definitions(platform: str, libraries: tuple[str, ...]) -> list[str]:
    """What CMake is told to build for `platform`: built or downloaded first when missing."""
    checkout = resolve_tree(TARGET_PLATFORM)
    provision = [sys.executable, "-m", "target_platform", "provision", platform]
    for library in libraries:
        provision += ["--library", library]
    provided = subprocess.run(
        provision,
        env=os.environ | {"PYTHONPATH": str(checkout)},
        check=True,
        stdout=subprocess.PIPE,
        text=True,
    )
    return provided.stdout.splitlines()


def _named(defined: list[str], variable: str) -> Path:
    start = f"-D{variable}="
    return Path(next(entry for entry in defined if entry.startswith(start)).removeprefix(start))


def prefix(defined: list[str]) -> Path:
    """Where the libraries `definitions` named are installed."""
    return _named(defined, "CMAKE_PREFIX_PATH")


def objdump(defined: list[str]) -> Path:
    """The object reader that comes with the compiler `definitions` named."""
    return _named(defined, "LLVM_MINGW_ROOT") / "bin/llvm-objdump"
