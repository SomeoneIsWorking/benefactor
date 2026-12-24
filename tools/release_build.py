"""The packages made on the maintainer's own Linux computers: Linux, Windows and the browser copy.

They are built in a clone of the release's own commit, with the shared code at its pins, so
nothing that only lies in a working checkout gets into them. self-update's signing tool runs the
builders of the packages it signs and records what they made.
"""

from __future__ import annotations

import argparse
import json
import os
import shlex
import subprocess
import sys
import tempfile
import zipfile
from collections.abc import Iterator
from pathlib import Path

from tools.build_wasm import EMSCRIPTEN_PATH
from tools.publish_release import ANDROID_PACKAGE, MACOS_PACKAGE, inspect_package
from tools.release_common import ROOT, digest, ensure_disk_free, refuse, replace_directory, run
from tools.shared_checkouts import (
    ANDROID_TREES,
    SDL3,
    TARGET_PLATFORM,
    ensure_shared_checkouts,
    resolve_tree,
    shared_tool,
)

PREFIX = "release"
JOBS = 6
THERE = "agents/benefactor"
"""The build's folder in the home folder of another computer."""
SOURCE = ROOT / "build/release-source/benefactor"
"""Two folders down, so that no shared checkout lies beside it: it fetches the pinned ones."""
APPIMAGE = "Benefactor-x86_64.AppImage"
WINDOWS_PACKAGE = "Benefactor-windows-x86_64.zip"
PACKAGES = {
    APPIMAGE: ["tools.build_appimage"],
    WINDOWS_PACKAGE: ["tools.build_desktop", "--platform", "windows"],
}
ANDROID_KEY = Path("~/.config/port-signing/android/benefactor.json").expanduser()
"""The key of the published app and its passwords, as build_android's variables name them. It is on
no other computer of the maintainer's, so the Android package is always built where `cut` runs."""
WEB = "web"
WEB_NAMES = (
    "index.html",
    "disk_setup.js",
    "isolation.mjs",
    "service-worker.js",
    "benefactor.js",
    "benefactor.wasm",
)

APPIMAGETOOL = (
    "https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage"
)
APPIMAGETOOL_SHA256 = "ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0"


def appimagetool() -> Path:
    """The pinned tool, downloaded once."""
    kept = ROOT / "build/tools" / f"appimagetool-{APPIMAGETOOL_SHA256[:12]}"
    if not kept.is_file():
        kept.parent.mkdir(parents=True, exist_ok=True)
        part = kept.with_suffix(".part")
        run(PREFIX, ["curl", "-fsSL", "--retry", "3", "--output", str(part), APPIMAGETOOL])
        part.rename(kept)
    if digest(kept.read_bytes()) != APPIMAGETOOL_SHA256:
        raise SystemExit(f"release: {kept} is not the pinned appimagetool")
    kept.chmod(0o755)
    return kept


def output(command: list[str]) -> str:
    return subprocess.run(
        command, cwd=ROOT, check=True, capture_output=True, text=True
    ).stdout.strip()


def signing(*words: str) -> None:
    run(PREFIX, [sys.executable, str(shared_tool("self-update", "release_signing.py")), *words])


def clone_script(commit: str, origin: str, received: str, source: str) -> str:
    """Shell lines that leave a checkout of this commit alone in `source`.

    Its origin is the project's own, though the commit is not there until its packages play."""
    quoted = shlex.quote(source)
    return " && ".join(
        [
            f"rm -rf {quoted}",
            f"git clone --quiet --no-checkout {shlex.quote(received)} {quoted}",
            f"git -C {quoted} remote set-url origin {shlex.quote(origin)}",
            f"git -C {quoted} checkout --quiet --detach {commit}",
            f"git -C {quoted} submodule --quiet update --init --recursive",
        ]
    )


def clone_here(commit: str) -> None:
    SOURCE.parent.mkdir(parents=True, exist_ok=True)
    origin = output(["git", "remote", "get-url", "origin"])
    run(PREFIX, ["sh", "-c", clone_script(commit, origin, str(ROOT), str(SOURCE))])


def make_here(folder: Path, *options: str) -> None:
    path = {"PATH": f"{EMSCRIPTEN_PATH}:{os.environ['PATH']}"}
    command = " ".join((make_command(str(folder)), *options))
    run(PREFIX, ["sh", "-c", command], cwd=SOURCE, environment=os.environ | path)


def make_command(folder: str) -> str:
    made = shlex.quote(folder)
    return f"env PYTHONUNBUFFERED=1 uv run --frozen python -m tools.release_build {made}"


def build(commit: str, folder: Path, builder: str = "", through: str = "") -> None:
    """The packages of this commit in `folder`, and the browser copy in its `web`.

    `builder` is another of the maintainer's computers, as ssh knows it; `through` is what starts a
    heavy command there."""
    replace_directory(folder)
    clone_here(commit)
    if builder:
        build_there(commit, folder, builder, through)
    else:
        make_here(folder)
    make_here(folder, "--android")


def build_there(commit: str, folder: Path, builder: str, through: str) -> None:
    origin = output(["git", "remote", "get-url", "origin"])
    there = ["ssh", "-o", "BatchMode=yes", "--", builder]
    received, source, made = f"{THERE}/received.git", f"{THERE}/source/benefactor", f"{THERE}/made"
    run(PREFIX, [*there, f"git init --quiet --bare {received}"])
    pushed = f"{commit}:refs/heads/release"
    run(PREFIX, ["git", "push", "--quiet", "--force", f"{builder}:{received}", pushed])
    run(PREFIX, [*there, clone_script(commit, origin, received, source)])
    run(PREFIX, [*there, f"cd {source} && {through} {make_command('../../made')}"])
    for name in PACKAGES:
        signing("fetch", builder, f"{made}/{name}", str(folder))
        inspect_package(folder / name)
    run(PREFIX, ["rsync", "--archive", f"{builder}:{made}/{WEB}", f"{folder}/"])
    check_web(folder / WEB)


def make(folder: Path) -> None:
    """Build this very checkout, a clone of the release's commit, into `folder`."""
    replace_directory(folder)
    # Before the build is watched: what it fetches itself would look like a change to its sources.
    ensure_shared_checkouts()
    for tree in (TARGET_PLATFORM, SDL3):
        resolve_tree(tree)
    jobs = ["--jobs", str(JOBS)]
    module = [sys.executable, "-m"]
    for name, builder in PACKAGES.items():
        made = str(folder / name)
        tool = ["--appimagetool", str(appimagetool())] if name == APPIMAGE else []
        command = [*module, *builder, *tool, "--release", *jobs, "--output", made]
        signing("build", "--tree", str(ROOT), "--output", made, "--", *command)
        inspect_package(folder / name)
    run(PREFIX, [*module, "tools.build_wasm", *jobs, "--output", str(folder / WEB)])
    check_web(folder / WEB)
    check_anonymous(folder)


def make_android(folder: Path) -> None:
    """The Android package, signed with the published app's key; the others stay in `folder`."""
    if not ANDROID_KEY.is_file() or ANDROID_KEY.stat().st_mode & 0o077:
        refuse(PREFIX, f"{ANDROID_KEY} is missing, or others can read it")
    ensure_shared_checkouts()
    for tree in ANDROID_TREES:
        resolve_tree(tree)
    os.environ.pop("BENEFACTOR_ANDROID_EPHEMERAL_SIGNING", None)
    os.environ.update(json.loads(ANDROID_KEY.read_text(encoding="utf-8")))
    made = folder / ANDROID_PACKAGE
    command = [sys.executable, "-m", "tools.build_android", "--release", "--jobs", "3"]
    signing(
        *("build", "--tree", str(ROOT), "--output", str(made)),
        *("--", *command, "--output", str(made)),
    )
    inspect_package(made)
    check_anonymous(folder)


def contents(package: Path) -> Iterator[tuple[str, bytes]]:
    """Every file a player gets with this package, as it is once unpacked."""
    if package.suffix in (".zip", ".apk"):
        with zipfile.ZipFile(package) as archive:
            for name in archive.namelist():
                yield name, archive.read(name)
        return
    yield package.name, package.read_bytes()
    if package.suffix != ".AppImage":
        return
    with tempfile.TemporaryDirectory() as unpacked:
        package.chmod(0o755)
        extract = [str(package), "--appimage-extract"]
        subprocess.run(extract, cwd=unpacked, check=True, stdout=subprocess.DEVNULL)
        for path in sorted(Path(unpacked).rglob("*")):
            if path.is_file() and not path.is_symlink():
                yield path.name, path.read_bytes()


def check_anonymous(folder: Path) -> None:
    """Refuse packages that tell players whose computer, and which folder, they were built in."""
    private = {str(ROOT).encode(), str(Path.home()).encode(), str(Path.home().resolve()).encode()}
    for package in sorted(path for path in folder.rglob("*") if path.is_file()):
        for name, content in contents(package):
            for place in private:
                at = content.find(place)
                if at >= 0:
                    shown = content[at : at + 120].split(b"\0")[0].decode(errors="replace")
                    refuse(PREFIX, f"{name} in {package.name} names a folder here: {shown}")
    print("release: no package names a folder of this computer")


def make_macos(folder: Path, ssh_key: Path, send: str) -> None:
    """The macOS package, from a clone of the tag on a Mac, sent with the Mac's word on it."""
    replace_directory(folder)
    ensure_shared_checkouts()
    resolve_tree(TARGET_PLATFORM)
    made = folder / MACOS_PACKAGE
    command = [sys.executable, "-m", "tools.build_desktop", "--platform", "macos", "--release"]
    command += ["--output", str(made)]
    signing("build", "--tree", str(ROOT), "--output", str(made), "--", *command)
    inspect_package(made)
    check_anonymous(folder)
    signing("state", str(made), "--ssh-key", str(ssh_key))
    sent = sorted(str(path) for path in folder.iterdir())
    run(PREFIX, ["scp", "-q", *sent, send])


def check_web(web: Path) -> None:
    missing = [name for name in WEB_NAMES if not (web / name).is_file()]
    if missing:
        refuse(PREFIX, "the browser copy lacks " + ", ".join(missing))
    ensure_disk_free(web, PREFIX)


def main() -> int:
    parser = argparse.ArgumentParser(description="Build the packages of this very checkout.")
    parser.add_argument("folder", type=Path)
    parser.add_argument("--android", action="store_true", help="only the Android package")
    parser.add_argument("--macos-key", type=Path, help="on a Mac: the SSH key that signs its word")
    parser.add_argument("--send", help="on a Mac: HOST:FOLDER, where `check` looks for the package")
    options = parser.parse_args()
    if bool(options.macos_key) != bool(options.send):
        parser.error("a Mac needs both --macos-key and --send")
    if options.macos_key:
        make_macos(options.folder.resolve(), options.macos_key.expanduser(), options.send)
    elif options.android:
        make_android(options.folder.resolve())
    else:
        make(options.folder.resolve())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
