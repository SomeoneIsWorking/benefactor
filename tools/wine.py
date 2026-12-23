"""Run the Windows build on this machine, under Wine, as a named Windows user.

Every Windows release up to v0.7.1 closed before its first picture, and nothing
here had ever started one (docs/issues/0062). The release checks start it now.

The game sees this machine's files on drive Z:, which is also the drive it is
started on, so a path like `/home/...` in a setting or an argument reaches the
same file it names here.
"""

from __future__ import annotations

import os
import shutil
import subprocess
from collections.abc import Iterator
from contextlib import contextmanager

from tools.paths import ROOT

PREFIXES = ROOT / "build/wine"
"""One Windows installation per user name, there while a check uses it: each takes 1.7 GB."""

NOT_NEEDED = "winemenubuilder.exe=d;mscoree=d;mshtml=d"
"""Wine's own menu entries and its offers to download .NET and a browser."""


def environment(user: str) -> dict[str, str]:
    """This process's environment, for a program run by the Windows user `user`."""
    values = dict(os.environ)
    # Without a display Wine opens nothing on the desktop, not even an error box.
    for display in ("DISPLAY", "WAYLAND_DISPLAY"):
        values.pop(display, None)
    values |= {"WINEPREFIX": str(PREFIXES / user), "USER": user, "LOGNAME": user}
    # A new installation links Documents, Downloads and the like to the folders in HOME, and a
    # test that tidies up there would delete the files of whoever runs it.
    home = PREFIXES / "home"
    home.mkdir(parents=True, exist_ok=True)
    values["HOME"] = str(home)
    values |= {"LANG": "en_US.UTF-8", "WINEDEBUG": "-all", "WINEDLLOVERRIDES": NOT_NEEDED}
    return values


def remove(user: str) -> None:
    """Links in the installation (drive Z: is /) are not followed."""
    if (PREFIXES / user).exists():
        shutil.rmtree(PREFIXES / user)


@contextmanager
def installation(user: str) -> Iterator[None]:
    """The user's Windows installation: made before games start together, removed after them."""
    if shutil.which("wine") is None:
        raise SystemExit("wine: not installed; the Windows build cannot be started here")
    PREFIXES.mkdir(parents=True, exist_ok=True)
    remove(user)  # what a check that was killed left behind
    try:
        subprocess.run(["wine", "wineboot", "--init"], env=environment(user), check=True)
        yield
    finally:
        # Wine keeps a server and services running after the game is gone. Nothing may
        # still be writing when the folder goes.
        for step in ("-k", "-w"):
            subprocess.run(["wineserver", step], env=environment(user), check=False)
        remove(user)
