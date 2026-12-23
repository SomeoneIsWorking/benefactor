"""Skip the last level, see the ending through, and check what INVINCIBLE covers.

Winning level 60 closed the game for as long as nothing here ever won it
(docs/issues/0058). This wins it the way a player can, by SKIP LEVEL in the pause
menu, and waits for the ending to run out and the title to come back. The other
runs hurt the player with the cheat off and on: no energy left, a hidden trap as
in level 57, and a pit, which kills either way so that nobody is stuck in one.

    uv run --frozen python -m tools.ending_check
"""

from __future__ import annotations

import argparse
import json
import os
import sys
import urllib.error
from collections.abc import Callable
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from tools.control_port import unshared_port
from tools.game_symbols import address
from tools.menu_soak import Game, GameDied, StepMissed, choose_menu_row, start
from tools.paths import ROOT

ENERGY = address("ram", "energy")
PLAYER_X = address("gameplay", "player_x")
PLAYER_Y = address("gameplay", "player_y")
OVER = address("gameplay", "player_flags")
LEVEL_PHASE = address("gameplay", "level_flags")
"""Bit 7: the level's own loop has started; bit 5: a card or banner has the screen."""

TILE_MAP = address("ram", "special_map")
MAP_ROWS = address("ram", "terrain_rows") + 2
TRAP = 0x16
"""The tile of the hidden traps in levels 57 and 58."""

BOTTOM = 232

ENDING_FRAMES = 25000
"""The whole ending runs for about 17,900."""


def poke_word(game: Game, address: int, value: int) -> None:
    game.poke(address, value >> 8)
    game.poke(address + 1, value & 0xFF)


def playing(game: Game) -> bool:
    return game.byte(LEVEL_PHASE) & 0xA0 == 0x80


def enter(game: Game) -> None:
    for _ in range(30):
        if game.state()["gameplay_active"] and playing(game):
            game.settle(25)
            return
        game.press(fire=1, frames=4)
        game.settle(50)
    raise StepMissed("the level never started")


def dies(game: Game) -> bool:
    for _ in range(12):
        game.settle(12)
        if game.byte(OVER) & 0x80:
            return True
    return False


def no_energy(game: Game) -> None:
    poke_word(game, ENERGY, 0)


def over_a_trap(game: Game) -> None:
    """Lay a trap two tiles to the right, and walk there."""
    row = game.word(MAP_ROWS + game.word(PLAYER_Y) // 16 * 2)
    column = game.word(PLAYER_X) // 16 + 2
    poke_word(game, TILE_MAP + row + column * 2, TRAP)
    game.get("/key?name=right&down=1")
    game.until(
        "crossing the trap",
        lambda _: game.word(PLAYER_X) // 16 > column or game.byte(OVER) & 0x80,
        150,
    )
    game.get("/key?name=right&down=0")


def in_a_pit(game: Game) -> None:
    """The game may be writing the height at the same moment, so make sure it took."""
    for _ in range(10):
        poke_word(game, PLAYER_Y, BOTTOM)
        game.settle(2)
        if game.word(PLAYER_Y) >= BOTTOM or game.byte(OVER) & 0x80:
            return
    raise StepMissed("the player could not be put in the pit")


def hurt(how: Callable[[Game], None], expected: bool) -> Callable[[Game], None]:
    def check(game: Game) -> None:
        enter(game)
        how(game)
        if dies(game) != expected:
            raise StepMissed("the player lived" if expected else "the player died")

    return check


def ending(game: Game) -> None:
    enter(game)
    choose_menu_row(game, "SKIP LEVEL")
    game.until("the ending", lambda state: state["credits_active"], 1500)
    game.get("/key?name=tab&down=1")
    game.until(
        "the title after the ending", lambda state: not state["credits_active"], ENDING_FRAMES
    )
    game.settle(200)
    if game.process.poll() is not None:
        raise GameDied(f"the game died (exit {game.process.returncode}) after the ending")


RUNS: tuple[tuple[str, int, bool, Callable[[Game], None]], ...] = (
    ("ending", 60, False, ending),
    ("no-energy", 3, False, hurt(no_energy, True)),
    ("no-energy-invincible", 3, True, hurt(no_energy, False)),
    ("trap", 3, False, hurt(over_a_trap, True)),
    ("trap-invincible", 3, True, hurt(over_a_trap, False)),
    ("pit-invincible", 3, True, hurt(in_a_pit, True)),
)


def one_run(index: int, options: argparse.Namespace) -> str | None:
    name, level, invincible, check = RUNS[index]
    folder = options.out / name
    folder.mkdir(parents=True, exist_ok=True)
    config = folder / "config.json"
    config.write_text(json.dumps({"invincible": invincible, "states_dir": str(folder)}))
    game = start(
        unshared_port(),
        folder / "crash.log",
        folder / "game.log",
        windowed=False,
        executable=options.exe,
        arguments=("--level", str(level)),
        config=config,
    )
    failure = None
    try:
        check(game)
    except (GameDied, StepMissed, urllib.error.URLError, OSError) as problem:
        failure = f"{name}: {problem} (exit {game.process.poll()}); see {folder}"
    if game.process.poll() is None:
        game.process.kill()
    game.process.wait(timeout=10)
    print(f"{'FAILED' if failure else 'ok':6s} {failure or name}", flush=True)
    return failure


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--jobs", type=int, default=3)
    parser.add_argument("--exe", type=Path, help="a different built game to drive")
    parser.add_argument("--out", type=Path, default=ROOT / "build/ending-check")
    options = parser.parse_args(argv)
    with ThreadPoolExecutor(options.jobs) as pool:
        failures = [x for x in pool.map(lambda i: one_run(i, options), range(len(RUNS))) if x]
    print(f"ending check: {len(RUNS) - len(failures)} of {len(RUNS)} runs passed")
    return 1 if failures else 0


if __name__ == "__main__":
    os.environ.setdefault("BENEFACTOR_UPDATE_CHECK", "false")
    sys.exit(main())
