#!/usr/bin/env python3
"""Build and package the native desktop product for Windows or macOS.

The Windows build is made on Linux with the compiler and libraries that
target-platform pins. It was made on Windows with MSYS2's GCC until v0.7.1, whose
code for the 68000's registers was wrong (docs/issues/0062).
"""

from __future__ import annotations

import argparse
import os
import plistlib
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

from tools import check_windows_imports, draw_app_icon
from tools.release_common import (
    INSTALL_COMPONENT,
    LAUNCHER_PROFILE,
    ROOT,
    ensure_disk_free,
    replace_directory,
    require_runtime,
    run,
)
from tools.shared_checkouts import TARGET_PLATFORM, resolve_tree

WINDOWS_ICON = ROOT / "platforms/windows/benefactor.ico"
WINDOWS_ICON_FRAME = 256
WINDOWS_LIBRARIES = ("SDL3", "zlib", "freetype")
MACOS_ICON_NAME = "Benefactor.icns"


def check_windows_icon(executable: Path) -> None:
    """A Windows player only ever sees the icon compiled into the executable.

    A resource compiler rebuilds the container around the .ico's frames, so the
    frame's bitmap is what ends up in the executable. The checked artifact is the
    executable this function is handed, not the .rc beside it.
    """
    signature = draw_app_icon.ico_frame_bytes(WINDOWS_ICON, WINDOWS_ICON_FRAME)
    if signature not in executable.read_bytes():
        raise SystemExit(
            f"desktop: {executable.name} carries no icon resource; the build did not "
            f"compile {WINDOWS_ICON.relative_to(ROOT)}"
        )
    print(
        f"desktop: {executable.name} carries the {WINDOWS_ICON_FRAME}x{WINDOWS_ICON_FRAME} "
        f"frame of the {len(draw_app_icon.ico_frames(WINDOWS_ICON))}-size icon"
    )


def check_macos_icon(app: Path) -> None:
    """A .app shows an icon only if the bundle names one and actually holds it."""
    resources = app / "Contents/Resources" / MACOS_ICON_NAME
    if not resources.is_file():
        raise SystemExit(f"desktop: {app.name} has no Contents/Resources/{MACOS_ICON_NAME}")
    info = plistlib.loads((app / "Contents/Info.plist").read_bytes())
    if info.get("CFBundleIconFile") != MACOS_ICON_NAME:
        raise SystemExit(
            f"desktop: {app.name} names {info.get('CFBundleIconFile')!r} as its icon, "
            f"not {MACOS_ICON_NAME}"
        )
    print(
        f"desktop: {app.name} carries {MACOS_ICON_NAME} "
        f"({resources.stat().st_size} B) and names it in its Info.plist"
    )


def sign_macos_bundle(app: Path) -> None:
    """Seal the whole bundle: the linker signs only the executable; macOS calls that damaged."""
    run("desktop", ["codesign", "--force", "--sign", "-", "--timestamp=none", str(app)])
    run("desktop", ["codesign", "--verify", "--strict", "--verbose=2", str(app)])
    print(f"desktop: {app.name} carries an ad-hoc signature sealing its resources")


def windows_definitions() -> list[str]:
    """What CMake is told to build for Windows here: the compiler and the libraries."""
    checkout = resolve_tree(TARGET_PLATFORM)
    provision = [sys.executable, "-m", "target_platform", "provision", "windows"]
    for library in WINDOWS_LIBRARIES:
        provision += ["--library", library]
    provided = subprocess.run(
        provision,
        env=os.environ | {"PYTHONPATH": str(checkout)},
        check=True,
        stdout=subprocess.PIPE,
        text=True,
    )
    return provided.stdout.splitlines()


def windows_objdump(definitions: list[str]) -> Path:
    root = "-DLLVM_MINGW_ROOT="
    return Path(next(d for d in definitions if d.startswith(root)).removeprefix(root)) / (
        "bin/llvm-objdump"
    )


def package_windows(build: Path, output: Path, objdump: Path) -> None:
    install = build / "install"
    executable = next(install.rglob("benefactor-pc.exe"), None)
    if executable is None:
        raise SystemExit(f"desktop: Windows install did not produce {install}/benefactor-pc.exe")
    check_windows_icon(executable)
    check_windows_imports.check(executable, objdump)
    output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED) as archive:
        archive.write(LAUNCHER_PROFILE, LAUNCHER_PROFILE.name)
        for path in sorted(executable.parent.iterdir()):
            archive.write(path, path.name)
    ensure_disk_free(output.parent, "desktop")


def package_macos(build: Path, output: Path) -> None:
    app = next((build / "install").rglob("Benefactor.app"), None)
    if app is None or not app.is_dir():
        raise SystemExit(f"desktop: macOS build did not produce {build}/Benefactor.app")
    check_macos_icon(app)
    sign_macos_bundle(app)
    ensure_disk_free(app, "desktop")
    output.parent.mkdir(parents=True, exist_ok=True)
    if output.suffix == ".zip":
        with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED) as archive:
            archive.write(LAUNCHER_PROFILE, LAUNCHER_PROFILE.name)
            for path in sorted(app.rglob("*")):
                if path.is_file():
                    archive.write(path, path.relative_to(app.parent).as_posix())
    elif output.name == "Benefactor.app":
        if output.exists():
            shutil.rmtree(output)
        shutil.copytree(app, output)
    else:
        raise SystemExit("desktop: macOS output must be Benefactor.app or a .zip archive")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--platform", choices=("windows", "macos"), required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--jobs", type=int, default=os.cpu_count())
    args = parser.parse_args()

    require_runtime("desktop")
    build = ROOT / "build" / args.platform
    replace_directory(build)
    definitions = windows_definitions() if args.platform == "windows" else []
    configure = ["cmake", "-S", str(ROOT), "-B", str(build), "-G", "Ninja"]
    run("desktop", [*configure, "-DCMAKE_BUILD_TYPE=Release", *definitions])
    compile_all = ["cmake", "--build", str(build), "--target", "benefactor_product"]
    run("desktop", [*compile_all, "--parallel", str(args.jobs)])
    install = build / "install"
    replace_directory(install)
    run(
        "desktop",
        ["cmake", "--install", str(build), "--prefix", str(install), *INSTALL_COMPONENT],
    )
    if args.platform == "windows":
        package_windows(build, args.output.resolve(), windows_objdump(definitions))
    else:
        package_macos(build, args.output.resolve())
    print(f"desktop: wrote {args.output.resolve()}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
