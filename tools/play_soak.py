"""Play many levels with random buttons, in every control scheme, and see if the game lives.

v0.6.0 shipped a crash that any player would meet within minutes: letting go of
fire early in a long jump. The checks before it stood still or walked, so none
of them jumped. This presses everything a player can press, in no sensible
order, at five times the speed.

    uv run --frozen python -m tools.play_soak

Each run is one level, one scheme (original or modern controls, original or
platformer jumps) and one seed. A failure names all of them, so
`--level N --scheme NAME --seed S` plays it again. Exits non-zero if a game dies
or stops advancing.
"""

from __future__ import annotations

import argparse
import json
import os
import random
import sys
import time
import urllib.error
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from tools.control_port import choose_port
from tools.menu_soak import Game, start
from tools.paths import ROOT

SCHEMES = {
    "original": {},
    "modern": {"modern_controls": True},
    "platformer": {"platformer_physics": True},
    "modern-platformer": {"modern_controls": True, "platformer_physics": True},
}
BINDINGS = {"bind_fire": "Space", "bind_interact": "Z", "bind_roll": "P"}
KEYS = ("left", "right", "up", "down", "space", "z", "p")
WEIGHTS = (5, 5, 2, 2, 5, 2, 1)
RARE_KEYS = ("s", "d", "backspace")
"""Save, load and rewind: each lands in the middle of whatever the player is doing."""

STALL_SECONDS = 10


def play(game: Game, choose: random.Random, seconds: float) -> str | None:
    """Press at random until the time is up; say what went wrong, if anything did."""
    held: set[str] = set()
    game.get("/key?name=tab&down=1")
    end = time.monotonic() + seconds
    frame, moved = -1, time.monotonic()
    while time.monotonic() < end:
        name = choose.choices(KEYS, WEIGHTS)[0]
        if choose.random() < 0.01:
            name = choose.choice(RARE_KEYS)
        held ^= {name}
        game.get(f"/key?name={name}&down={int(name in held)}")
        if name in RARE_KEYS or len(held) > 3:
            released = name if name in RARE_KEYS else choose.choice(sorted(held))
            held.discard(released)
            time.sleep(0.05)
            game.get(f"/key?name={released}&down=0")
        time.sleep(choose.choice((0.005, 0.01, 0.02, 0.05, 0.1)))
        now = game.state()["frame"]
        if now != frame:
            frame, moved = now, time.monotonic()
        elif time.monotonic() - moved > STALL_SECONDS:
            return f"stopped advancing at frame {frame}"
    return None


def one_run(level: int, scheme: str, seed: int, seconds: float, options) -> str | None:
    name = f"level {level} {scheme} seed {seed}"
    folder = options.out / f"{level}-{scheme}-{seed}"
    folder.mkdir(parents=True, exist_ok=True)
    config = folder / "config.json"
    config.write_text(json.dumps(BINDINGS | SCHEMES[scheme] | {"states_dir": str(folder)}))
    game = start(
        choose_port(9700 + seed % 1000),
        folder / "crash.log",
        folder / "game.log",
        windowed=False,
        executable=options.exe,
        arguments=("--level", str(level)),
        config=config,
    )
    try:
        failure = play(game, random.Random(seed), seconds)
    except (urllib.error.URLError, OSError) as problem:
        time.sleep(0.5)
        failure = f"died (exit {game.process.poll()}): {problem}"
    if game.process.poll() is None:
        game.process.kill()
    game.process.wait(timeout=10)
    print(f"{'FAILED' if failure else 'ok':6s} {name} {failure or ''}", flush=True)
    return f"{name}: {failure}; see {folder}" if failure else None


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--runs", type=int, default=24)
    parser.add_argument("--seconds", type=float, default=12, help="per run")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--level", type=int, help="only this level")
    parser.add_argument("--scheme", choices=SCHEMES, help="only this control scheme")
    parser.add_argument("--exe", type=Path, help="a different built game to drive")
    parser.add_argument("--out", type=Path, default=ROOT / "build/play-soak")
    options = parser.parse_args(argv)

    schemes = [options.scheme] if options.scheme else list(SCHEMES)
    choose = random.Random(options.seed)
    runs = [
        (
            options.level or choose.randint(1, 60),
            schemes[index % len(schemes)],
            options.seed + index,
        )
        for index in range(options.runs)
    ]
    with ThreadPoolExecutor(options.jobs) as pool:
        results = pool.map(lambda run: one_run(*run, options.seconds, options), runs)
        failures = [result for result in results if result]
    for failure in failures:
        print(failure, file=sys.stderr)
    print(f"play soak: {len(runs) - len(failures)} of {len(runs)} runs passed")
    return 1 if failures else 0


if __name__ == "__main__":
    os.environ.setdefault("BENEFACTOR_UPDATE_CHECK", "false")
    sys.exit(main())
