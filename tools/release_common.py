from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

from tools.launcher import runtime_blocker
from tools.shared_checkouts import cmake_arguments, ensure_shared_checkouts

ROOT = Path(__file__).resolve().parents[1]
REPOSITORY = "SomeoneIsWorking/benefactor"


def refuse(prefix: str, message: str) -> None:
    # stdout is block-buffered in a pipe; flush it so the refusal follows the progress lines
    sys.stdout.flush()
    raise SystemExit(f"{prefix}: {message}")


def require_runtime(prefix: str) -> list[str]:
    """The shared trees the build consumes, fetched when missing, as CMake definitions."""
    try:
        shared = ensure_shared_checkouts()
    except RuntimeError as error:
        refuse(prefix, f"shared checkouts: {error}")
    blocker = runtime_blocker()
    if blocker:
        refuse(prefix, f"Benefactor gameplay product unavailable: {blocker}")
    return cmake_arguments(shared)


def add_package_options(parser: argparse.ArgumentParser) -> None:
    """What the packages' builders have in common."""
    parser.add_argument("--jobs", type=int, default=os.cpu_count())
    parser.add_argument(
        "--release",
        action="store_true",
        help="a package of the release page, which looks for newer ones and replaces itself",
    )
    parser.add_argument("--keep-build", action="store_true", help="compile only what changed")
    parser.add_argument("--test-version", default="", help="the version to claim")
    parser.add_argument("--test-key", default="", help="the only key whose updates it takes")


def package_definitions(options: argparse.Namespace) -> list[str]:
    definitions = [f"-DBENEFACTOR_RELEASE_BUILD={'ON' if options.release else 'OFF'}"]
    # Unset by name: a kept build folder remembers an earlier test's key and version.
    for name, value in (
        ("BENEFACTOR_TEST_VERSION", options.test_version),
        ("BENEFACTOR_UPDATE_KEYS", options.test_key),
    ):
        definitions.append(f"-D{name}={value}" if value else f"-U{name}")
    return definitions


def run(
    prefix: str,
    command: list[str],
    *,
    cwd: Path = ROOT,
    environment: dict[str, str] | None = None,
) -> None:
    print(prefix + ":", " ".join(command))
    subprocess.run(command, cwd=cwd, env=environment, check=True)


def is_draft_release(tag: str) -> bool | None:
    """Whether GitHub's release for this tag is still a draft; None when it has no release."""
    command = ["gh", "release", "view", tag, "--repo", REPOSITORY, "--json", "isDraft"]
    answer = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    if answer.returncode == 0:
        return json.loads(answer.stdout)["isDraft"]
    if "release not found" in answer.stderr:
        return None
    raise SystemExit(f"release: could not look up {tag}: {answer.stderr.strip()}")


def digest(content: bytes) -> str:
    return hashlib.sha256(content).hexdigest()


def replace_directory(path: Path) -> None:
    if path.exists():
        shutil.rmtree(path)
    path.mkdir(parents=True)


LAUNCHER_PROFILE = ROOT / "recomplauncher.json"
"""Tells RecompLauncher how to set the game up; it is only read from a download."""

INSTALL_COMPONENT = ("--component", "benefactor")
"""What `cmake --install` is limited to: the game, not the libraries it is built with."""


def ensure_disk_free(root: Path, prefix: str) -> None:
    forbidden = sorted(
        path.relative_to(root).as_posix()
        for path in root.rglob("*")
        if path.is_file()
        and path.name.lower()
        in {
            "disk.1",
            "disk.2",
            "disk.3",
            "kick40068.a1200",
            "benefactor.slave",
            "whdload.hdf",
            "whdsaves.hdf",
        }
    )
    if forbidden:
        refuse(prefix, "artifact staging contains player-owned files: " + ", ".join(forbidden))
