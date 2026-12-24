"""Update a finished package to another one, the way a player does from the menu.

    uv run --frozen python -m tools.update_check linux --appimagetool FILE
    uv run --frozen python -m tools.update_check windows
    uv run --frozen python -m tools.update_check macos        # on a Mac, in its desktop session
    uv run --frozen python -m tools.update_check linux --live 0.9.1 \\
        --old PACKAGE --old-version 0.9.0

It builds two versions that take a test key of its own, starts the older one, presses its
UPDATE row, and waits for the newer one to run in its place with the player's settings kept.
The release comes from this computer (shared/self-update, tools/local_release.py). The Windows
package runs under Wine. Pictures of the menu are kept in build/update-check.

With --live the older package is one from the release page (or built with --test-version) and
the newer one is the release that is public now, with its real signature.
"""

from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
import time
import urllib.error
import urllib.request
import zipfile
from pathlib import Path

from tools import wine
from tools.control_port import unshared_port
from tools.menu_soak import Game, GameDied, choose_menu_row, reach_main_menu, start
from tools.paths import ROOT
from tools.release_common import REPOSITORY, refuse, replace_directory, run
from tools.shared_checkouts import shared_tool

PREFIX = "update"
OLD, NEW = "1.0.0", "1.1.0"
NOTES = """**A version to try the updater with.**

- The game can now update itself: Options, Updates.
- The previous version is kept until the new one has started.

## Downloads

| System | File |
"""
PACKAGES = {
    "linux": ("linux-x86_64", "Benefactor-x86_64.AppImage"),
    "windows": ("windows-x86_64", "Benefactor-windows-x86_64.zip"),
    "macos": ("macos-arm64", "Benefactor-macos-arm64.zip"),
}
FOLDER = ROOT / "build/update-check"
WINDOWS_USER = "player"
UPDATE_SECONDS = 180


def build(system: str, version: str, key: str, options: argparse.Namespace) -> Path:
    package = FOLDER / system / version / PACKAGES[system][1]
    package.parent.mkdir(parents=True)
    command = [sys.executable, "-m"]
    if system == "linux":
        command += ["tools.build_appimage", "--appimagetool", str(options.appimagetool)]
    else:
        command += ["tools.build_desktop", "--platform", system]
    command += ["--release", "--keep-build", "--test-version", version, "--test-key", key]
    run(PREFIX, [*command, "--jobs", str(options.jobs), "--output", str(package)])
    return package


def install(system: str, package: Path, folder: Path) -> Path:
    """The program a player would start."""
    folder.mkdir()
    if system == "linux":
        program = folder / "Benefactor game.AppImage"
        shutil.copyfile(package, program)
        program.chmod(0o750)
        return program
    with zipfile.ZipFile(package) as archive:
        archive.extractall(folder)
    if system == "macos":
        program = folder / "Benefactor.app/Contents/MacOS/Benefactor"
        program.chmod(0o755)
        return program
    return folder / "benefactor-pc.exe"


def picture(game: Game, name: str) -> None:
    with urllib.request.urlopen(f"http://127.0.0.1:{game.port}/fb.ppm", timeout=30) as answer:  # noqa: S310
        (FOLDER / f"{name}.ppm").write_bytes(answer.read())


def wait_for(what: str, ready, seconds: float = UPDATE_SECONDS) -> None:
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        try:
            if ready():
                return
        except (urllib.error.URLError, OSError, json.JSONDecodeError):
            pass  # between the two versions nothing answers
        time.sleep(0.1)
    refuse(PREFIX, f"{what} did not happen within {seconds:.0f} s")


def action(game: Game) -> str:
    return game.menu()["rows"][0]["label"]


class StrangerGame:
    """Not a child of the game that was started, as on Windows and macOS: it answers or is gone."""

    returncode = 0

    def __init__(self, port: int) -> None:
        self.port = port

    def poll(self) -> int | None:
        try:
            Game(self.port, self).state()
        except (urllib.error.URLError, OSError):
            return 0
        return None


def update(system: str, program: Path, old: str, new: str, api: str) -> None:
    config = FOLDER / system / "config.json"
    config.write_text(json.dumps({"skip_intro": True, "update_check": True, "game_speed": "turbo"}))
    before = config.read_bytes()
    log = FOLDER / system / "game.log"
    os.environ |= {
        "HOME": str(FOLDER / system / "home"),
        "XDG_CONFIG_HOME": str(FOLDER / system / "home/config"),
    }
    os.environ.pop("BENEFACTOR_UPDATE_CHECK", None)
    if api:
        os.environ["BENEFACTOR_UPDATE_API"] = api
    (FOLDER / system / "home/config").mkdir(parents=True)
    crash = FOLDER / system / "crash.log"
    port = unshared_port()
    # Wine has no screen here.
    windowed = system != "windows"
    game = start(port, crash, log, windowed=windowed, executable=program, config=config)
    started = game.process
    try:
        # 0.9.0 and before do not say which version they are.
        if game.state().get("version", old) != old:
            refuse(PREFIX, f"the game to update is {game.state()['version']}, not {old}")
        reach_main_menu(game)
        game.settle(100)
        picture(game, f"{system}-title")
        choose_menu_row(game, "UPDATES")
        game.settle(10)
        picture(game, f"{system}-updates")
        if action(game) != f"UPDATE TO {new}":
            refuse(PREFIX, f"the menu offers {action(game)}")
        game.menu("select")
        wait_for("the newer version", lambda: game.state().get("version") == new)
        old_crash = crash.read_bytes() if crash.is_file() else b""
        wait_for("the newer version's title", lambda: game.state()["frame"] > 100)
        if system != "linux":
            game.process = StrangerGame(port)
        if config.read_bytes() != before:
            refuse(PREFIX, "the player's settings changed")
        wait_for("the previous version's removal", lambda: not previous_kept(program), 30)
        reach_main_menu(game)
        game.settle(100)
        choose_menu_row(game, "UPDATES")
        game.menu("select")
        wait_for("the answer of the newer version", lambda: action(game) == "CHECK NOW", 30)
        game.settle(10)
        picture(game, f"{system}-updated")
        game.menu("back")
        choose_menu_row(game, "QUIT TO DESKTOP")
        wait_for("the end of the game", lambda: game.process.poll() is not None)
    except GameDied as problem:
        refuse(PREFIX, f"{problem}; see {log}")
    finally:
        started.kill()
        started.wait(timeout=10)
    if crash.is_file() and crash.read_bytes() != old_crash:
        refuse(PREFIX, f"{new} crashed; see {crash}")
    if old_crash and api:
        refuse(PREFIX, f"{old} crashed as it closed; see {crash}")
    if old_crash:
        # A public version stays as it is. 0.9.0 does this with the control channel on (plan 0073).
        print(f"{PREFIX}: {old} crashed as it closed, after it had handed over; see {crash}")
    if game.process.returncode != 0:
        refuse(PREFIX, f"the game ended with {game.process.returncode}")


def previous_kept(program: Path) -> bool:
    """On Windows the emptied working folder itself goes with the next start."""
    app = next((folder for folder in program.parents if folder.suffix == ".app"), program)
    return any(app.parent.glob(".*/previous")) or any(app.parent.glob(".*/record.json"))


def same_files(system: str, package: Path, program: Path) -> bool:
    if system == "linux":
        return program.read_bytes() == package.read_bytes()
    folder = program.parent if system == "windows" else program.parents[3]
    with zipfile.ZipFile(package) as archive:
        return all(
            (folder / name).read_bytes() == archive.read(name)
            for name in archive.namelist()
            # The launcher's profile lies beside the app, which is all that is replaced there.
            if not name.endswith("/") and (system == "windows" or name.startswith("Benefactor.app"))
        )


def update_installed(system: str, program: Path, old: str, new: str, api: str) -> None:
    if system == "windows":
        with wine.installation(WINDOWS_USER):
            update(system, program, old, new, api)
    else:
        update(system, program, old, new, api)
    if system == "linux" and program.stat().st_mode & 0o777 != 0o750:
        refuse(PREFIX, "the file's mode changed")
    print(f"update: the {system} package replaced its {old} with {new} and started it")


def check_live(system: str, version: str, package: Path, old: str) -> None:
    replace_directory(FOLDER / system)
    program = install(system, package, FOLDER / system / "Spiele ż")
    run(PREFIX, [sys.executable, str(shared_tool("self-update", "github_limit.py"))])
    update_installed(system, program, old, version, "")


def check(system: str, options: argparse.Namespace) -> None:
    replace_directory(FOLDER / system)
    server_tool = [sys.executable, str(shared_tool("self-update", "local_release.py"))]
    keys = str(FOLDER / system / "keys")
    made = subprocess.run(
        [*server_tool, "key", keys, "working"], check=True, capture_output=True, text=True
    )
    key = made.stdout.strip()
    old = build(system, OLD, key, options)
    new = build(system, NEW, key, options)
    program = install(system, old, FOLDER / system / "Spiele ż")
    notes = FOLDER / system / "notes.md"
    notes.write_text(NOTES, encoding="utf-8")
    serve = [*server_tool, "serve", keys, "--key", "working", "--repository", REPOSITORY]
    serve += ["--product", "Benefactor", "--version", NEW, "--notes", str(notes)]
    server = subprocess.Popen(
        [*serve, f"{PACKAGES[system][0]}={new}"], stdout=subprocess.PIPE, text=True
    )
    try:
        assert server.stdout is not None
        address = server.stdout.readline().strip()
        update_installed(system, program, OLD, NEW, address)
    finally:
        server.kill()
        server.wait(timeout=10)
    if not same_files(system, new, program):
        refuse(PREFIX, f"{program} is not the newer package's")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("system", choices=tuple(PACKAGES))
    parser.add_argument("--appimagetool", type=Path)
    parser.add_argument("--jobs", type=int, default=3)
    parser.add_argument("--live", default="", metavar="VERSION")
    parser.add_argument("--old", type=Path, metavar="PACKAGE")
    parser.add_argument("--old-version", default="")
    options = parser.parse_args()
    if options.live:
        if options.old is None or not options.old_version:
            parser.error("--live needs --old and --old-version")
        check_live(options.system, options.live, options.old, options.old_version)
        return 0
    if options.system == "linux" and options.appimagetool is None:
        parser.error("linux needs --appimagetool")
    check(options.system, options)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
