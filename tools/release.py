"""Make a release: hold it to the checks, tag it, check its packages, put it on the web.

    python -m tools.release cut 0.6.7 --notes-file NOTES.md   # checks, commit, draft, tag
    python -m tools.release check 0.6.7   # waits for the other packages, signs, publishes
    python -m tools.release web 0.6.7     # browser copy and links in the sibling pages repository

`cut` is the only way a tag is made, so no release exists that skipped the checks.
It builds the AppImage, the Windows package and the browser copy, here or on the computer
--builder names, and plays the two packages here before anything is tagged; those same files
are the ones released.
The release is a draft, made here with its notes before the tag is pushed. The workflow adds
the Android package. A Mac builds its own from the tag and sends it to build/release-packages
(release_build.py --macos-key); `--macos-from github` has the workflow do it when there is no
Mac. `check` adds what was built here, signs all four for the updater and publishes the
release. It is made and published from here because GitHub mails every
watcher about a release its workflow account makes, and because the signing key is on no
other computer.
The Windows package runs under Wine; nothing here runs on Windows itself, and nothing runs
the macOS or Android package.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import time
import urllib.request
import zipfile
from pathlib import Path

from tools import publish_release, release_build, wine
from tools.control_port import unshared_port
from tools.ending_check import enter
from tools.menu_soak import GameDied, StepMissed, start
from tools.paths import DISK_NAMES
from tools.pinned_revisions import require_pinned_revisions
from tools.product_version import VERSION_FILE, VERSION_PATTERN, read_version, version_code
from tools.release_build import APPIMAGE, WEB, WINDOWS_PACKAGE
from tools.release_common import (
    LAUNCHER_PROFILE,
    REPOSITORY,
    ROOT,
    digest,
    is_draft_release,
    refuse,
    replace_directory,
    run,
)
from tools.shared_checkouts import shared_tool, trees_off_their_pins

PREFIX = "release"
WORKFLOW = "release.yml"
PAGES = ROOT.parent / "pages"
LIVE = "https://someoneisworking.github.io/benefactor/"
BUILT_HERE = {"linux-x86_64": APPIMAGE, "windows-x86_64": WINDOWS_PACKAGE}
MACOS = {"macos-arm64": publish_release.MACOS_PACKAGE}
ANDROID = {"android-arm64": publish_release.ANDROID_PACKAGE}
SIGNED_LIST = ("self-update.json", "self-update.json.minisig")
"""What the updater trusts: the packages' sums, signed with a key that is only on this computer."""

SOAK_RUNS = 12
WINDOWS_NAMES = ("René", "Łukasz")
"""User and folder names inside and outside the Western code page. The first closed v0.7.1."""


def output(*command: str, cwd: Path = ROOT) -> str:
    return subprocess.run(command, cwd=cwd, check=True, capture_output=True, text=True).stdout


def play(folder: Path, exe: Path | None = None) -> None:
    built = [] if exe is None else ["--exe", str(exe)]
    soak = ["tools.play_soak", "--runs", str(SOAK_RUNS), "--jobs", "3", "--out", str(folder)]
    run(PREFIX, [sys.executable, "-m", *soak, *built])
    ending = ["tools.ending_check", "--out", str(folder / "ending")]
    run(PREFIX, [sys.executable, "-m", *ending, *built])


def play_under_name(name: str, folder: Path, exe: Path) -> None:
    """A user of this name, with the disks in a folder of this name, gets into a level."""
    disks = folder / name
    disks.mkdir(parents=True)
    for disk in DISK_NAMES:
        shutil.copyfile(ROOT / disk, disks / disk)
    with wine.installation(name):
        game = start(
            unshared_port(),
            disks / "crash.log",
            disks / "game.log",
            windowed=False,
            executable=exe,
            arguments=("--level", "5"),
            disks_in=disks,
            windows_user=name,
        )
        try:
            enter(game)
        except (GameDied, StepMissed, OSError) as problem:
            refuse(PREFIX, f"the Windows build does not play for {name}: {problem}; see {disks}")
        finally:
            game.process.kill()
            game.process.wait(timeout=10)
    print(f"release: the Windows build plays for {name}")


def play_windows(package: Path, folder: Path) -> None:
    replace_directory(folder)
    with zipfile.ZipFile(package) as archive:
        archive.extractall(folder / "program")
    exe = folder / "program/benefactor-pc.exe"
    with wine.installation("player"):
        play(folder / "play", exe)
    for name in WINDOWS_NAMES:
        play_under_name(name, folder, exe)


def built_packages(version: str) -> Path:
    """Where `cut` leaves what it built; `check` and `web` release these files."""
    return ROOT / "build/release-packages" / version


def try_packages(packages: Path, folder: Path) -> None:
    """The finished files, unpacked and played as a player would."""
    replace_directory(folder)
    profile = json.loads(LAUNCHER_PROFILE.read_bytes())
    same_profile(packages / WINDOWS_PACKAGE, profile)
    appimage = packages / APPIMAGE
    appimage.chmod(0o755)
    subprocess.run(
        [str(appimage), "--appimage-extract"], cwd=folder, check=True, stdout=subprocess.DEVNULL
    )
    unpacked = folder / "squashfs-root"
    if json.loads((unpacked / LAUNCHER_PROFILE.name).read_bytes()) != profile:
        refuse(PREFIX, "the AppImage carries another launcher profile")
    check_launcher(unpacked / "AppRun", profile, folder)
    play(folder / "play", unpacked / "AppRun")
    play_windows(packages / WINDOWS_PACKAGE, folder / "windows")


def same_profile(package: Path, profile: dict) -> None:
    with zipfile.ZipFile(package) as archive:
        if archive.testzip() or json.loads(archive.read(LAUNCHER_PROFILE.name)) != profile:
            refuse(PREFIX, f"{package.name} is damaged or carries another launcher profile")


def draft_command(version: str, notes: Path) -> list[str]:
    command = ["gh", "release", "create", f"v{version}", "--repo", REPOSITORY, "--draft"]
    return [*command, "--title", f"Benefactor v{version}", "--notes-file", str(notes)]


def build_android() -> None:
    """The package as players get it, but for its key: a test build skips Android's own checks."""
    command = [sys.executable, "-m", "tools.build_android", "--release", "--jobs", "3"]
    print("release:", " ".join(command[1:]), flush=True)
    environment = os.environ | {"BENEFACTOR_ANDROID_EPHEMERAL_SIGNING": "1"}
    if subprocess.run(command, cwd=ROOT, env=environment, check=False).returncode != 0:
        refuse(PREFIX, "the Android package does not build")


def cut(version: str, notes: Path, trailer: str, builder: str, through: str) -> None:
    if not notes.is_file() or not notes.read_text(encoding="utf-8").strip():
        refuse(PREFIX, f"{notes} holds no release notes")
    if is_draft_release(f"v{version}") is not None:
        refuse(PREFIX, f"GitHub already has a release for v{version}")
    if version_code(version) <= version_code(read_version()):
        refuse(PREFIX, f"{version} is not newer than {read_version()}")
    if output("git", "status", "--porcelain", "--untracked-files=no").strip():
        refuse(PREFIX, "commit or put away the changes in the checkout first")
    if output("git", "branch", "--show-current").strip() != "main":
        refuse(PREFIX, "releases are cut from main")
    run(PREFIX, ["git", "fetch", "--quiet", "origin", "main"])
    if output("git", "rev-list", "HEAD..origin/main").strip():
        refuse(PREFIX, "origin/main has commits this checkout lacks")
    off = trees_off_their_pins()
    if off:
        refuse(
            PREFIX,
            "the checks here would run on other shared code than the release is built from: "
            + ", ".join(off)
            + "; move the pins in .github/workflows, or the checkouts",
        )
    require_pinned_revisions()
    run(PREFIX, ["cmake", "--build", "build/run", "-j3"])
    run(PREFIX, [sys.executable, "-m", "tools.verify"])
    build_android()

    VERSION_FILE.write_text(version + "\n", encoding="utf-8")
    message = ["-m", f"chore(release): {version}"] + (["-m", trailer] if trailer else [])
    run(PREFIX, ["git", "commit", "--quiet", *message, "--", str(VERSION_FILE)])
    commit = output("git", "rev-parse", "HEAD").strip()
    try:
        # Only the newest release's packages are kept here; GitHub has the others.
        packages = built_packages(version)
        replace_directory(packages.parent)
        release_build.build(commit, packages, builder, through)
        try_packages(packages, ROOT / "build/release-try")
        run(PREFIX, ["git", "push", "--quiet", "origin", f"{commit}:main"])
    except BaseException:
        take_back(commit)
        raise
    # The workflow the tag starts fails without the draft.
    run(PREFIX, draft_command(version, notes.resolve()))
    run(PREFIX, ["git", "tag", f"v{version}", commit])
    run(PREFIX, ["git", "push", "--quiet", "origin", f"v{version}"])


def take_back(commit: str) -> None:
    """Undo the version's commit, which nobody else has seen, unless something follows it."""
    if output("git", "rev-parse", "HEAD").strip() != commit:
        print(f"release: {commit[:12]} is not the newest commit any more, so it stays")
        return
    run(PREFIX, ["git", "reset", "--quiet", "--keep", f"{commit}~1"])


def finished_run(version: str, event: str) -> None:
    """Wait until the tag's newest workflow run of this kind has ended well."""
    while True:
        listed = json.loads(
            output(
                *("gh", "run", "list", "--repo", REPOSITORY, "--workflow", WORKFLOW),
                *("--branch", f"v{version}", "--event", event, "--limit", "1"),
                *("--json", "databaseId,status,conclusion"),
            )
        )
        if listed and listed[0]["status"] == "completed":
            if listed[0]["conclusion"] != "success":
                refuse(PREFIX, f"run {listed[0]['databaseId']} ended: {listed[0]['conclusion']}")
            return
        time.sleep(20)


def write_sums(folder: Path) -> None:
    names = sorted((BUILT_HERE | MACOS | ANDROID).values())
    lines = [f"{digest((folder / name).read_bytes())}  {name}\n" for name in names]
    (folder / "SHA256SUMS").write_text("".join(lines), encoding="utf-8")


def check_launcher(program: Path, profile: dict, folder: Path) -> None:
    """RecompLauncher writes the settings where the profile says; the game must read them there."""
    data = folder / "launcher"
    settings = Path(profile["config"][0]["file"][0]["path"].replace("{data}", str(data)))
    settings.parent.mkdir(parents=True)
    settings.write_text('{\n  "skip_intro": true\n}\n', encoding="utf-8")
    dropped = ("BENEFACTOR_CONFIG", "APPIMAGE")
    environment = {key: value for key, value in os.environ.items() if key not in dropped}
    environment |= {"RECOMPLAUNCHER": "1", "RECOMPLAUNCHER_DATA": str(data)}
    environment |= {"APPDIR": str(program.parent)}
    environment |= {"RECOMPLAUNCHER_MODE": "desktop", "SDL_AUDIO_DRIVER": "dummy"}
    disks = [f"--disk{number}={ROOT / f'Disk.{number}'}" for number in (1, 2, 3)]
    log = folder / "launcher.log"
    with log.open("w") as handle:
        game = subprocess.Popen(
            [str(program), *disks, "--hidden"], env=environment, stdout=handle, stderr=handle
        )
        try:
            for _ in range(100):
                if f"loaded {settings}" in log.read_text(encoding="utf-8", errors="replace"):
                    return
                time.sleep(0.2)
        finally:
            game.terminate()
            game.wait(timeout=10)
    refuse(PREFIX, f"the game did not read {settings}; see {log}")


def macos_by_github(version: str) -> None:
    """Have the workflow build the macOS package from the tag, and wait for it."""
    asked = ["gh", "workflow", "run", WORKFLOW, "--repo", REPOSITORY, "--ref", f"v{version}"]
    run(PREFIX, [*asked, "--field", "macos=true"])
    time.sleep(20)  # until GitHub lists the new run
    finished_run(version, "workflow_dispatch")


def check(version: str, macos_from: str) -> None:
    if is_draft_release(f"v{version}") is not True:
        refuse(PREFIX, f"GitHub has no draft of v{version} to finish")
    here, hosted = BUILT_HERE | MACOS, ANDROID
    if macos_from == "github":
        here, hosted = BUILT_HERE, ANDROID | MACOS
        macos_by_github(version)
    elif not (built_packages(version) / publish_release.MACOS_PACKAGE).is_file():
        refuse(PREFIX, "the Mac has not sent its package; or use --macos-from github")
    finished_run(version, "push")
    # Only the newest release's packages are kept here; GitHub has the others.
    replace_directory(ROOT / "build/release-check")
    folder = ROOT / "build/release-check" / version
    packages = folder / "packages"
    packages.mkdir(parents=True)
    download = ["gh", "release", "download", f"v{version}", "--repo", REPOSITORY]
    for name in hosted.values():
        run(PREFIX, [*download, "--pattern", name, "--dir", str(packages)])
    for name in here.values():
        shutil.copy2(built_packages(version) / name, packages / name)
    if macos_from == "mac":
        tool = str(shared_tool("self-update", "release_signing.py"))
        sent = built_packages(version) / publish_release.MACOS_PACKAGE
        run(PREFIX, [sys.executable, tool, "receive", "mac", str(sent)])
    for name in (*MACOS.values(), *ANDROID.values()):
        publish_release.inspect_package(packages / name)
    same_profile(
        packages / publish_release.MACOS_PACKAGE, json.loads(LAUNCHER_PROFILE.read_bytes())
    )
    write_sums(packages)
    commit = output("git", "rev-list", "-n1", f"v{version}").strip()
    run(PREFIX, sign_command(version, commit, packages, here, hosted))
    added = (*here.values(), "SHA256SUMS", *SIGNED_LIST)
    files = tuple(packages / name for name in added)
    run(PREFIX, publish_release.upload_command(f"v{version}", files))
    # What GitHub now holds is what was signed.
    run(PREFIX, [*signing("compare", packages), "--version", version])
    publish = ["gh", "release", "edit", f"v{version}", "--repo", REPOSITORY, "--draft=false"]
    run(PREFIX, publish)
    print(
        f"release: v{version} is public with the Linux and Windows packages that `cut` played, "
        f"the macOS package from {macos_from} and the Android package from github"
    )
    update_the_previous(version, folder)


def signing(step: str, packages: Path) -> list[str]:
    tool = str(shared_tool("self-update", "release_signing.py"))
    return [sys.executable, tool, step, str(packages), "--repository", REPOSITORY]


def sign_command(
    version: str, commit: str, packages: Path, here: dict[str, str], hosted: dict[str, str]
) -> list[str]:
    """Each package is vouched for in the one way named here; the tool never tries the other."""
    command = [*signing("sign", packages), "--product", "Benefactor"]
    command += ["--version", version, "--commit", commit, "--checkout", str(ROOT)]
    command += ["--workflow", f".github/workflows/{WORKFLOW}"]
    command += [f"{system}={name}" for system, name in hosted.items()]
    for system, name in here.items():
        command += ["--built-here", f"{system}={name}"]
    return command


def update_the_previous(version: str, folder: Path) -> None:
    """Players' copies of the last release update themselves to this one."""
    listed = json.loads(
        output("gh", "release", "list", "--repo", REPOSITORY, "--json", "tagName,isDraft")
    )
    public = [release["tagName"] for release in listed if not release["isDraft"]]
    previous = next(tag for tag in public if tag != f"v{version}").removeprefix("v")
    old = folder / "previous"
    download = ["gh", "release", "download", f"v{previous}", "--repo", REPOSITORY]
    run(PREFIX, [*download, "--dir", str(old)])
    if not (old / SIGNED_LIST[0]).is_file():
        print(f"release: v{previous} has no updater, so none is tried")
        return
    for system, name in (("linux", APPIMAGE), ("windows", WINDOWS_PACKAGE)):
        command = [sys.executable, "-m", "tools.update_check", system, "--live", version]
        run(PREFIX, [*command, "--old", str(old / name), "--old-version", previous])


def live_matches(folder: Path, commit: str) -> bool:
    """Whether the public page serves exactly these files, said to come from this commit."""

    def fetch(name: str) -> bytes:
        address = f"{LIVE}{name}?{commit}{time.time_ns()}"
        with urllib.request.urlopen(address, timeout=30) as response:  # noqa: S310
            return response.read()

    try:
        if json.loads(fetch("publication.json"))["sourceCommit"] != commit:
            return False
        return all(
            digest(fetch(path.name)) == digest(path.read_bytes()) for path in folder.iterdir()
        )
    except OSError:
        return False


def relink(text: str, version: str) -> tuple[str, int]:
    """The site's project list with our release entry naming `version`, and how many there were."""
    release = rf"https://github\.com/{re.escape(REPOSITORY)}/releases/tag/"
    entry = re.compile(rf'(label: ")v[\d.]+("[^{{}}]*url: "{release})v[\d.]+(")')
    return entry.subn(rf"\g<1>v{version}\g<2>v{version}\g<3>", text)


def web(version: str, trailer: str) -> None:
    if is_draft_release(f"v{version}") is not False:
        refuse(PREFIX, f"v{version} is not public yet; run check first")
    commit = output("git", "rev-list", "-n1", f"v{version}").strip()
    folder = built_packages(version) / WEB
    if not folder.is_dir():
        refuse(PREFIX, f"{folder} is missing: `cut` builds it")
    if output("git", "status", "--porcelain", "--", "public/benefactor", "src/data", cwd=PAGES):
        refuse(PREFIX, "the pages repository has unfinished changes to these files")
    run(PREFIX, ["git", "pull", "--quiet", "--rebase", "--autostash"], cwd=PAGES)
    run(
        PREFIX,
        ["python3", "tools/import_wasm_release.py", "--slug", "benefactor"]
        + ["--artifact", str(folder), "--source-repo", REPOSITORY]
        + ["--source-sha", commit],
        cwd=PAGES,
    )
    projects = PAGES / "src/data/projects.ts"
    text = projects.read_text(encoding="utf-8")
    text, changed = relink(text, version)
    if changed != 1:
        refuse(PREFIX, f"expected one release link in {projects}, found {changed}")
    projects.write_text(text, encoding="utf-8")
    for command in (["npm", "run", "-s", "lint"], ["npm", "run", "-s", "build"]):
        run(PREFIX, command, cwd=PAGES)
    run(PREFIX, ["python3", "-m", "unittest", "discover", "-s", "tests"], cwd=PAGES)
    message = ["-m", f"Benefactor v{version} (browser build and links)"]
    message += ["-m", trailer] if trailer else []
    run(PREFIX, ["git", "add", "public/benefactor", "src/data"], cwd=PAGES)
    run(PREFIX, ["git", "commit", "--quiet", *message], cwd=PAGES)
    run(PREFIX, ["git", "push", "--quiet"], cwd=PAGES)
    for _ in range(40):
        if live_matches(folder, commit):
            print(f"release: {LIVE} serves v{version}")
            return
        time.sleep(15)
    refuse(PREFIX, f"{LIVE} still does not serve v{version}")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("step", choices=("cut", "check", "web"))
    parser.add_argument("version")
    parser.add_argument("--notes-file", type=Path, help="what players read; cut needs it")
    parser.add_argument("--trailer", default="", help="last paragraph of the commit messages")
    parser.add_argument(
        "--builder", default="", help="cut: a computer of yours, for ssh, to build on"
    )
    parser.add_argument("--macos-from", choices=("mac", "github"), default="mac", help="for check")
    parser.add_argument("--through", default="", help="cut: what starts a heavy command there")
    options = parser.parse_args(argv)
    if VERSION_PATTERN.fullmatch(options.version) is None:
        parser.error("the version is MAJOR.MINOR.PATCH")
    os.environ.setdefault("BENEFACTOR_UPDATE_CHECK", "false")
    if options.step == "cut":
        if options.notes_file is None:
            parser.error("cut needs --notes-file")
        cut(
            options.version,
            options.notes_file,
            options.trailer,
            options.builder,
            options.through,
        )
    elif options.step == "check":
        check(options.version, options.macos_from)
    else:
        web(options.version, options.trailer)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
