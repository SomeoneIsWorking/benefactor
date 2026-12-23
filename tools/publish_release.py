#!/usr/bin/env python3
"""Check this workflow's packages and add them to the draft release waiting for them.

`tools.release cut` makes the draft and `tools.release check` publishes it, both as the
maintainer. This never makes or publishes a release.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import re
import subprocess
import zipfile
from pathlib import Path, PurePosixPath

from tools.paths import ROOT
from tools.pinned_revisions import require_pinned_revisions
from tools.product_version import release_tag
from tools.release_common import (
    LAUNCHER_PROFILE,
    REPOSITORY,
    ensure_disk_free,
    is_draft_release,
)

PACKAGE_NAMES = (
    "Benefactor-windows-x86_64.zip",
    "Benefactor-macos-arm64.zip",
    "Benefactor-x86_64.AppImage",
    "Benefactor-arm64-v8a-release.apk",
)
WEB_NAMES = (
    "index.html",
    "disk_setup.js",
    "isolation.mjs",
    "service-worker.js",
    "benefactor.js",
    "benefactor.wasm",
)
FORBIDDEN_FILENAMES = {
    "disk.1",
    "disk.2",
    "disk.3",
    "benefactor.slave",
    "kick40068.a1200",
    "whdload.hdf",
    "whdsaves.hdf",
}


def inspect_archive(path: Path) -> None:
    with zipfile.ZipFile(path) as archive:
        names = archive.namelist()
        if len(names) != len(set(names)):
            raise SystemExit(f"release: duplicate archive entries in {path.name}")
        for name in names:
            member = PurePosixPath(name)
            if (
                member.is_absolute()
                or ".." in member.parts
                or "\\" in name
                or member.name.lower() in FORBIDDEN_FILENAMES
            ):
                raise SystemExit(f"release: unsafe or player-owned entry in {path.name}: {name}")
        if archive.testzip() is not None:
            raise SystemExit(f"release: corrupt archive member in {path.name}")
        if path.name == "Benefactor-windows-x86_64.zip":
            valid = any(name.lower().endswith("benefactor-pc.exe") for name in names)
        elif path.name == "Benefactor-macos-arm64.zip":
            valid = {"Benefactor.app/", "Benefactor.app/Contents/MacOS/Benefactor"} <= set(names)
        else:
            valid = "lib/arm64-v8a/libmain.so" in names and "resources.arsc" in names
        if path.suffix == ".zip":
            if LAUNCHER_PROFILE.name not in names:
                raise SystemExit(f"release: {path.name} lacks {LAUNCHER_PROFILE.name} at its top")
            developer = [name for name in names if name.startswith(("include/", "lib/"))]
            if developer:
                raise SystemExit(f"release: developer files in {path.name}: {developer[0]}")
        if not valid:
            raise SystemExit(f"release: {path.name} lacks its expected product entry")


def stage_assets(root: Path) -> tuple[Path, ...]:
    if not root.is_dir():
        raise SystemExit(f"release: downloaded artifacts are missing: {root}")
    ensure_disk_free(root, "release")
    packages = tuple(root / name for name in PACKAGE_NAMES)
    missing = [path.name for path in packages if not path.is_file() or path.stat().st_size == 0]
    missing += [name for name in WEB_NAMES if not (root / name).is_file()]
    if missing:
        raise SystemExit("release: required package output is missing: " + ", ".join(missing))
    for path in packages:
        if path.suffix in (".zip", ".apk"):
            inspect_archive(path)
        else:
            with path.open("rb") as stream:
                if stream.read(4) != b"\x7fELF":
                    raise SystemExit("release: Linux package is not an ELF AppImage")
    checksums = root / "SHA256SUMS"
    lines = []
    for path in packages:
        with path.open("rb") as stream:
            digest = hashlib.file_digest(stream, "sha256").hexdigest()
        lines.append(f"{digest}  {path.name}\n")
    checksums.write_text("".join(lines), encoding="utf-8")
    return (*packages, checksums)


def upload_command(tag: str, assets: tuple[Path, ...]) -> list[str]:
    files = [str(path) for path in assets]
    return ["gh", "release", "upload", tag, *files, "--repo", REPOSITORY, "--clobber"]


def require_draft(tag: str) -> None:
    """GitHub mails every watcher about a release the workflow's account makes or publishes."""
    draft = is_draft_release(tag)
    if draft is None:
        raise SystemExit(
            f"release: {tag} has no draft; `tools.release cut` makes it before the tag"
        )
    if not draft:
        raise SystemExit(f"release: {tag} is already public; its packages are not replaced")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--tag", required=True)
    parser.add_argument("--artifacts", type=Path, required=True)
    args = parser.parse_args()
    if re.fullmatch(r"v\d+\.\d+\.\d+", args.tag) is None:
        raise SystemExit("release: tag must be a stable vMAJOR.MINOR.PATCH version")
    expected_tag = release_tag()
    if args.tag != expected_tag:
        raise SystemExit(
            f"release: tag {args.tag} does not match version.txt ({expected_tag}); "
            "bump version.txt, commit it, and tag that commit"
        )
    if os.environ.get("GITHUB_REF") != f"refs/tags/{args.tag}":
        raise SystemExit("release: the upload requires the matching pushed tag ref")
    if not os.environ.get("GH_TOKEN"):
        raise SystemExit("release: GH_TOKEN is required for the upload")
    head = subprocess.run(
        ["git", "rev-parse", "HEAD"], cwd=ROOT, text=True, capture_output=True, check=True
    ).stdout.strip()
    event_sha = os.environ.get("GITHUB_SHA")
    if not event_sha:
        raise SystemExit("release: GITHUB_SHA is required for the upload")
    event_commit = subprocess.run(
        ["git", "rev-parse", f"{event_sha}^{{commit}}"],
        cwd=ROOT,
        text=True,
        capture_output=True,
        check=True,
    ).stdout.strip()
    if head != event_commit:
        raise SystemExit("release: checked-out commit does not match the workflow commit")
    require_draft(args.tag)
    # A pin naming an unpushed commit builds here and fails in CI, so refuse
    # before the packages are attached rather than after.
    require_pinned_revisions()
    assets = stage_assets(args.artifacts.resolve())
    subprocess.run(upload_command(args.tag, assets), cwd=ROOT, check=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
