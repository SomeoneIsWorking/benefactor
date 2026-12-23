#!/usr/bin/env python3
"""Build and stage the browser product without bundling player disks."""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
from pathlib import Path

from tools.paths import BESIDE
from tools.release_common import (
    ROOT,
    ensure_disk_free,
    refuse,
    replace_directory,
    require_runtime,
    run,
)
from tools.shared_checkouts import SDL3, resolve_tree

EMSCRIPTEN = "4.0.16"
EMSCRIPTEN_PATH = BESIDE / "emsdk/upstream/emscripten"
"""Where the compiler is when PATH does not name one."""


def require_emscripten() -> None:
    """The browser copy that was tried and the one that is published come from one compiler."""
    if shutil.which("emcc") is None:
        os.environ["PATH"] = f"{EMSCRIPTEN_PATH}:{os.environ['PATH']}"
    if shutil.which("emcc") is None:
        refuse("wasm", f"Emscripten {EMSCRIPTEN} is neither on PATH nor in {EMSCRIPTEN_PATH}")
    said = subprocess.run(["emcc", "--version"], check=True, capture_output=True, text=True).stdout
    found = re.search(r"\b\d+\.\d+\.\d+\b", said)
    if found is None or found.group() != EMSCRIPTEN:
        refuse("wasm", f"this needs Emscripten {EMSCRIPTEN}: {said.splitlines()[0]}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--jobs", type=int, default=os.cpu_count())
    args = parser.parse_args()

    shared = require_runtime("wasm")
    require_emscripten()
    shared.append(f"-DBENEFACTOR_SDL3_DIR={resolve_tree(SDL3)}")
    output = args.output.resolve()
    build = ROOT / "build" / "wasm"
    replace_directory(build)
    run(
        "wasm",
        [
            "emcmake",
            "cmake",
            "-S",
            str(ROOT),
            "-B",
            str(build),
            "-G",
            "Ninja",
            "-DCMAKE_BUILD_TYPE=Release",
            "-DBENEFACTOR_WEB=ON",
            *shared,
        ],
    )
    compile_all = ["cmake", "--build", str(build), "--target", "benefactor_web"]
    run("wasm", [*compile_all, "--parallel", str(args.jobs)])
    replace_directory(output)
    for name in ("benefactor.js", "benefactor.wasm"):
        source = build / name
        if not source.is_file():
            raise SystemExit(f"wasm: required build output is missing: {source}")
        shutil.copy2(source, output / name)
    # The page and its bridges to what only a browser can do: the file
    # chooser and lasting storage.
    for name in (
        "index.html",
        "icon.svg",
        "disk_setup.js",
        "saved_files.js",
        "isolation.mjs",
        "service-worker.js",
    ):
        shutil.copy2(ROOT / "platforms/web" / name, output / name)
    ensure_disk_free(output, "wasm")
    print(f"wasm: staged {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
