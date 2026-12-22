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

from tools.paths import ROOT

PREFIXES = ROOT / "build/wine"
"""One Windows installation per user name, kept between runs: making one takes a minute."""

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


def prepare(user: str) -> None:
    """Make the user's Windows installation, so that games started together do not race to."""
    if shutil.which("wine") is None:
        raise SystemExit("wine: not installed; the Windows build cannot be started here")
    PREFIXES.mkdir(parents=True, exist_ok=True)
    subprocess.run(["wine", "wineboot", "--init"], env=environment(user), check=True)


def stop(user: str) -> None:
    """End what Wine keeps running for this user after the game is gone."""
    subprocess.run(["wineserver", "-k"], env=environment(user), check=False)
