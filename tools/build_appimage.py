#!/usr/bin/env python3
"""Stage and verify a disk-free Benefactor AppImage.

It is built against Ubuntu 22.04's libraries, so it starts on any system with
glibc 2.35 or newer whatever the machine that built it has.
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
from pathlib import Path

from tools import target_platform
from tools.release_common import (
    INSTALL_COMPONENT,
    LAUNCHER_PROFILE,
    ROOT,
    add_package_options,
    ensure_disk_free,
    package_definitions,
    refuse,
    replace_directory,
    require_runtime,
    run,
)

DESKTOP_NAME = "io.github.SomeoneIsWorking.benefactor"
DESKTOP_FILE = ROOT / f"platforms/freedesktop/{DESKTOP_NAME}.desktop"
#: The one authored icon; every other platform's form is generated from it.
ICON_SVG = ROOT / "platforms/icons/benefactor.svg"

LIBRARIES = ("SDL3", "freetype")
BESIDE_THE_PROGRAM = "-DCMAKE_INSTALL_RPATH=$ORIGIN/../lib"
OLDEST_GLIBC = (2, 35)
BUNDLED = ("libSDL3.so.0",)
SYSTEM = frozenset({"libc.so.6", "libm.so.6", "libz.so.1", "libgcc_s.so.1", "ld-linux-x86-64.so.2"})
"""What every system that can run an AppImage has."""


def check_glibc(executable: Path, objdump: Path) -> None:
    """Refuse a program that systems older than the README promises cannot start."""
    symbols = subprocess.run(
        [str(objdump), "-T", str(executable)], check=True, capture_output=True, text=True
    ).stdout
    versions = [tuple(map(int, found)) for found in re.findall(r"GLIBC_(\d+)\.(\d+)", symbols)]
    if not versions:
        refuse("appimage", f"no glibc symbols read from {executable}")
    if max(versions) > OLDEST_GLIBC:
        refuse("appimage", f"{executable.name} needs glibc {'.'.join(map(str, max(versions)))}")
    print(f"appimage: {executable.name} needs glibc {'.'.join(map(str, max(versions)))}")


def check_libraries(executable: Path, objdump: Path) -> None:
    """Refuse a program that needs a library neither in the package nor on every system."""
    headers = subprocess.run(
        [str(objdump), "-p", str(executable)], check=True, capture_output=True, text=True
    ).stdout
    needed = set(re.findall(r"NEEDED\s+(\S+)", headers))
    if not needed:
        refuse("appimage", f"no needed libraries read from {executable}")
    if missing := needed - SYSTEM - set(BUNDLED):
        refuse("appimage", f"{executable.name} needs {', '.join(sorted(missing))}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build/linux")
    parser.add_argument("--appimagetool", type=Path)
    parser.add_argument(
        "--output", type=Path, default=ROOT / "build/release/Benefactor-x86_64.AppImage"
    )
    add_package_options(parser)
    parser.add_argument("--stage-only", action="store_true")
    args = parser.parse_args()
    shared = require_runtime("appimage")
    build = args.build_dir.resolve()
    if not args.keep_build:
        replace_directory(build)
    definitions = target_platform.definitions("linux-release", LIBRARIES)
    configure = ["cmake", "-S", str(ROOT), "-B", str(build), "-G", "Ninja"]
    configure += ["-DCMAKE_BUILD_TYPE=Release", BESIDE_THE_PROGRAM, *shared, *definitions]
    configure += package_definitions(args)
    run("appimage", configure)
    compile_all = ["cmake", "--build", str(build), "--target", "benefactor_product"]
    run("appimage", [*compile_all, "--parallel", str(args.jobs)])
    if not (build / "benefactor-pc").is_file():
        refuse("appimage", f"{build}/benefactor-pc is missing after the native build")
    objdump = target_platform.objdump(definitions)
    check_libraries(build / "benefactor-pc", objdump)
    appdir = ROOT / "build/appimage/Benefactor.AppDir"
    replace_directory(appdir)
    environment = dict(os.environ)
    environment["DESTDIR"] = str(appdir)
    run(
        "appimage",
        ["cmake", "--install", str(build), "--prefix", "/usr", *INSTALL_COMPONENT],
        environment=environment,
    )
    libraries = appdir / "usr/lib"
    libraries.mkdir()
    for name in BUNDLED:
        shutil.copy2(target_platform.prefix(definitions) / "lib" / name, libraries / name)
    for binary in (appdir / "usr/bin/benefactor-pc", *libraries.iterdir()):
        check_glibc(binary, objdump)
    (appdir / "AppRun").symlink_to("usr/bin/benefactor-pc")
    shutil.copy2(LAUNCHER_PROFILE, appdir / LAUNCHER_PROFILE.name)
    shutil.copy2(DESKTOP_FILE, appdir / DESKTOP_FILE.name)
    # appimagetool looks for an icon named after the desktop entry's Icon key, so
    # the generated artwork is staged under that name rather than its own.
    shutil.copy2(ICON_SVG, appdir / ".DirIcon")
    shutil.copy2(ICON_SVG, appdir / f"{DESKTOP_NAME}.svg")
    ensure_disk_free(appdir, "appimage")
    if args.stage_only:
        print(f"appimage: staged {appdir}")
        return 0
    if not args.appimagetool or not args.appimagetool.is_file():
        refuse("appimage", "--appimagetool must name a verified appimagetool executable")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    run("appimage", [str(args.appimagetool.resolve()), str(appdir), str(args.output.resolve())])
    if not args.output.is_file():
        refuse("appimage", "appimagetool reported success but did not create an artifact")
    ensure_disk_free(appdir, "appimage")
    print(f"appimage: wrote {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
