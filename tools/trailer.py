"""Film the trailer's shots (docs/plans/0071): the published game, played by scripted keys.

    uv run --frozen python -m tools.trailer OUT [TAKE ...] [--draft]
    uv run --frozen python -m tools.trailer OUT --cut

re-harness `film_sdl3.py` does the filming. A take's keys are at exact film frames, 60 a second
from the program's start: filming it again gives the same shot. `--cut` makes the shots that show
two takes at once and the end cards, and re-harness `trailer_cut.py` puts them all to the music
as `trailer_shots.json` says.
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
from dataclasses import dataclass, field
from pathlib import Path

from tools.paths import DISK_NAMES, ROOT
from tools.product_version import read_version

SHARED = ROOT.parent / "shared/re-harness/tools"
sys.path.insert(0, str(SHARED))
import build_turn  # noqa: E402
import trailer_cut  # noqa: E402

RECORDER = SHARED / "film_sdl3.py"
CUTTER = SHARED / "trailer_cut.py"
SHOTS = Path(__file__).with_name("trailer_shots.json")
RELEASED = ROOT / "build/release-check" / read_version() / "squashfs-root/AppRun"
"""The published program, as `tools.release check` unpacked it."""
TOUCH = ROOT / "build/touch/benefactor-pc"
"""The same source with the Android layout: cmake -DBENEFACTOR_TOUCH_CONTROLS=ON."""

PLAYING = 540
"""A level started by START has the player on their feet at this frame."""


def tap(at: int, name: str, length: int = 6) -> str:
    return f"{at} key {name} down\n{at + length} key {name} up\n"


def hold(name: str, first: int, last: int) -> str:
    return tap(first, name, last - first)


def touch(first: int, last: int, x: float, y: float, finger: int = 1) -> str:
    return f"{first} finger {finger} down {x} {y}\n{last} finger {finger} up {x} {y}\n"


def grow(first: int, last: int, start: tuple[int, int], end: tuple[int, int]) -> str:
    """The window's size from one to the other, eased."""
    lines = []
    for frame in range(first, last + 1):
        part = (frame - first) / (last - first)
        part = part * part * (3 - 2 * part)
        width, height = (
            round((a + (b - a) * part) / 2) * 2 for a, b in zip(start, end, strict=True)
        )
        lines.append(f"{frame} window {width} {height}\n")
    return "".join(lines)


START = tap(200, "Space", 10)


@dataclass(frozen=True)
class Take:
    keys: str
    first: int
    last: int
    level: int | None = None
    config: dict[str, object] = field(default_factory=dict)
    size: tuple[int, int] = (1920, 1080)
    scale: int = 1
    """Film frames for each sixtieth of a second: 4 is slow motion. Keys stay in sixtieths."""
    program: Path = RELEASED
    states: bool = False
    """Uses the saved states the other takes made. A take of no length only plays, to make one."""


def page(at: int, *rows: int, step: int = 14) -> str:
    """From the closed pause menu, the page reached by so many rows down, page by page."""
    keys = tap(at, "Escape")
    for rows_down in rows:
        for _ in range(rows_down):
            at += step
            keys += tap(at, "Down")
        at += step + 8
        keys += tap(at, "Space")
    return keys


CHEATS = (3, 5)
GRAPHICS = (3, 0)
CONTROLS = (3, 4)
ORIGINAL = {"renderer": "vanilla", "widescreen_mode": 0}

RUN_RIGHT = START + hold("Right", 555, 1200)

TAKES: dict[str, Take] = {
    "wide": Take(
        "1 window 1440 1080\n"
        + RUN_RIGHT
        + grow(590, 650, (1440, 1080), (1920, 1080))
        + grow(710, 770, (1920, 1080), (1920, 810)),
        540,
        900,
        level=23,
    ),
    "smooth-original": Take(RUN_RIGHT, 640, 720, level=22, config=ORIGINAL, scale=4),
    "smooth-port": Take(RUN_RIGHT, 640, 720, level=22, config={"widescreen_mode": 0}, scale=4),
    "touch": Take(
        START
        + touch(560, 640, 0.27, 0.69)
        + touch(655, 667, 0.81, 0.55, 2)
        + touch(700, 850, 0.27, 0.69)
        + touch(745, 760, 0.173, 0.52, 2),
        530,
        860,
        level=22,
        program=TOUCH,
    ),
    "rewind": Take(
        START
        + hold("Right", 555, 725)
        + hold("Backspace", 725, 775)
        + hold("Right", 790, 1000)
        + tap(836, "Space", 30),
        540,
        960,
        level=19,
    ),
    **{
        f"slot{slot}": Take(
            START
            + hold("Right", 555, 555 + walk)
            + page(720, 1)
            + "".join(tap(780 + i * 14, "Right") for i in range(slot))
            + tap(910, "Space"),
            990,
            990,
            level=level,
            states=True,
        )
        for slot, level, walk in (
            (0, 23, 130),
            (1, 13, 40),
            (2, 37, 100),
            (3, 27, 40),
            (4, 59, 110),
            (5, 10, 90),
            (6, 53, 60),
            (7, 41, 40),
            (8, 31, 80),
        )
    },
    "states": Take(
        START
        + hold("Right", 555, 620)
        + page(640, 2)
        + tap(730, "Right")
        + tap(748, "Right")
        + tap(766, "Down")
        + tap(784, "Left")
        + tap(810, "Space")
        + hold("Right", 830, 1000),
        540,
        960,
        level=43,
        states=True,
    ),
    "cheats": Take(
        START
        + page(560, *CHEATS)
        + tap(724, "Down")
        + tap(748, "Space")
        + tap(782, "Up")
        + tap(806, "Space"),
        540,
        1000,
        level=57,
    ),
    "keys": Take(
        START
        + page(560, *CONTROLS, 3)
        + tap(780, "Down")
        + tap(794, "Down")
        + tap(808, "Down")
        + tap(822, "Down")
        + tap(840, "Space")
        + tap(880, "X")
        + tap(902, "Down")
        + tap(922, "Space")
        + tap(956, "V"),
        540,
        1060,
        level=59,
    ),
    "camera": Take(START + tap(560, "C") + hold("Right", 590, 800), 540, 860, level=37),
    "jump": Take(
        START
        + hold("Right", 555, 640)
        + tap(610, "Space", 30)
        + hold("Left", 640, 700)
        + hold("Right", 700, 800)
        + tap(750, "Space", 30)
        + hold("Right", 830, 850)
        + tap(832, "Space", 30)
        + hold("Left", 850, 885),
        540,
        1000,
        level=10,
        config={"platformer_physics": True, "invincible": True},
    ),
    "shadow-off": Take(
        START + hold("Right", 555, 612), 540, 860, level=41, config={"fx_shadow": False}
    ),
    "shadow-on": Take(START + hold("Right", 555, 612), 540, 860, level=41),
    "select": Take(
        tap(300, "Space")
        + tap(420, "Down")
        + tap(450, "Space")
        + "".join(tap(500 + i * 22, "Right") for i in range(5))
        + "".join(tap(620 + i * 16, "Down") for i in range(6)),
        400,
        800,
    ),
    # At this size one of the game's pixels is exactly 4 by 4 of the film's.
    "poster": Take("", 0, 300, size=(2008, 1128)),
    "music": Take(
        "", 0, 7200, size=(320, 180), config={"skip_intro": False, "audio_sfx_only": False}
    ),
}


def slowed(keys: str, scale: int) -> str:
    lines = (line.split(" ", 1) for line in keys.splitlines())
    return "".join(f"{int(frame) * scale} {rest}\n" for frame, rest in lines)


def film(name: str, take: Take, out: Path, draft: bool) -> None:
    folder = out / name
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "config.json").write_text(
        json.dumps(
            {
                "states_dir": str(out / "states" if take.states else folder / "states"),
                "skip_intro": True,
                "update_check": False,
                "audio_sfx_only": True,  # the trailer has its own music
            }
            | take.config
        )
    )
    (folder / "events").write_text(slowed(take.keys, take.scale))
    size = "960x540" if draft and "window" not in take.keys else "{}x{}".format(*take.size)
    level = ["--level", str(take.level)] if take.level else []
    environment = os.environ | {
        "BENEFACTOR_CONFIG": str(folder / "config.json"),
        "BENEFACTOR_PROFILE": str(folder / "profile.json"),
        "BENEFACTOR_CRASH_LOG": str(folder / "crash.log"),
        "BENEFACTOR_UNLOCK_ALL_LEVELS": "1",
    }
    frames = f"{take.first * take.scale}:{take.last * take.scale}"
    film_to = str(out / f"{name}.mov") if take.last > take.first else "-"
    recorder = [sys.executable, str(RECORDER), film_to, "--frames", frames]
    recorder += ["--size", size, "--fps", str(60 * take.scale), "--events", str(folder / "events")]
    recorder += ["--fingers"] if "finger" in take.keys else []
    disks = [str(ROOT / disk) for disk in DISK_NAMES]
    command = [str(take.program), *level, "--disk", *disks]
    subprocess.run([*recorder, "--", *command], env=environment, check=True)
    print(f"trailer: {name}: frames {take.first} to {take.last}", flush=True)


FONT = "Adwaita-Sans-Black"
GOLD = "#ffd34a"
ENCODE = [*trailer_cut.X264, "-crf", "10", "-pix_fmt", "yuv444p", "-r", "60", "-c:a", "pcm_s16le"]


def ffmpeg(*args: str | Path) -> None:
    trailer_cut.ffmpeg(*map(str, args))


def side_by_side(out: Path) -> None:
    """The original renderer and the port's, the same moment, each around the player."""
    label = out / "smooth-labels.png"
    names: list[str] = []
    for x, name in ((480, "ORIGINAL"), (1440, "THIS PORT")):
        names += ["-fill", "#10142c", "-draw", f"rectangle {x - 210},24 {x + 210},104"]
        names += ["-fill", "white", "-annotate", f"{x - 960:+d}+42", name]
    names += ["-fill", "#f0c23c", "-draw", "rectangle 957,0 962,1080"]
    blank = ["magick", "-size", "1920x1080", "xc:none", "-font", FONT, "-pointsize", "52"]
    subprocess.run([*blank, "-gravity", "north", *names, str(label)], check=True)
    half = "crop=480:540:{}:50,scale=960:1080:flags=neighbor,setpts=N/(60*TB)"
    ffmpeg(
        *("-i", out / "smooth-original.mov", "-i", out / "smooth-port.mov", "-i", label),
        "-filter_complex",
        f"[0:v]{half.format(672)}[a];[1:v]{half.format(720)}[b];[a][b]hstack[c];"
        "[c][2:v]overlay[v];anullsrc=r=48000:cl=stereo[s]",
        *("-map", "[v]", "-map", "[s]", *ENCODE, "-shortest", out / "smooth.mov"),
    )


def wiped(out: Path, first: int, last: int) -> None:
    """The take without shadows, wiped to the one with them between these frames."""
    near = "crop=640:360:760:530,scale=1920:1080:flags=neighbor,format=gbrp"
    edge = f"clip((n-{first})/{last - first},0,1)*1928-8"
    ffmpeg(
        *("-i", out / "shadow-off.mov", "-i", out / "shadow-on.mov"),
        "-filter_complex",
        f"[0:v]{near}[a];[1:v]{near}[b];"
        f"[a][b]blend=all_expr='if(lt(X,clip((N-{first})/{last - first},0,1)*W),B,A)'[c];"
        f"color=c=0xf0c23c:s=8x1080:r=60[l];[c][l]overlay=x='{edge}':shortest=1[v]",
        *("-map", "[v]", "-map", "1:a", *ENCODE, out / "shadows.mov"),
    )


def title_art(out: Path) -> tuple[Path, Path]:
    """The title's picture and name in stone, four times the game's own pixels, clear around them.

    The stone runs off the top of the game's screen and has no end there, so it has to run off the
    card as well. Its shaded side fades to black: the outline is that of the lit side, mirrored."""
    title, art, stone = (out / f"{name}.png" for name in ("title", "art", "stone"))
    ffmpeg("-i", out / "poster.mov", "-vf", "select=eq(n\\,290)", "-frames:v", "1", title)
    pixels = ["magick", str(title), "-scale", "25%", "-posterize", "16"]
    corners = [f"color {x},{y} floodfill" for x in (0, 200) for y in (0, 255)]
    cleared = [word for corner in corners for word in ("-draw", corner)]
    grown = ["-scale", "400%"]
    picture = ["-crop", "201x256+81+17", "+repage", "-alpha", "set", "-fill", "none", *cleared]
    subprocess.run([*pixels, *picture, *grown, str(art)], check=True)
    outside = ["-fill", "red", "-draw", "color 0,253 floodfill"]
    half = ["-fill", "white", "+opaque", "red", "-fill", "black", "-opaque", "red"]
    half += ["-crop", "24x254+0+0", "+repage"]
    outline = ["(", "+clone", *outside, *half, "(", "+clone", "-flop", ")", "+append", ")"]
    name = ["-crop", "48x254+337+17", "+repage", *outline, "-alpha", "off"]
    name += ["-compose", "copy-opacity", "-composite", "-rotate", "90"]
    subprocess.run([*pixels, *name, *grown, str(stone)], check=True)
    return art, stone


def cards(out: Path) -> None:
    """The end card in both shapes, its picture and name from the game's own title."""
    art, stone = title_art(out)
    lines = (
        (GOLD, 46, "Windows, Linux, macOS, Android"),
        (GOLD, 46, "and in the browser"),
        ("white", 40, "github.com/SomeoneIsWorking/benefactor"),
        ("#b9c0dc", 34, "Bring your own copy of the original game"),
    )
    for shape, size, art_at, name_at, middle, top, steps in (
        ("landscape", (1920, 1080), "+50+28", "+904+215", 1400, 535, (0, 62, 160, 270)),
        ("portrait", (1080, 1920), "+138+110", "+64+1190", 540, 1450, (0, 62, 160, 250)),
    ):
        picture = out / f"card-{shape}.png"
        command = ["magick", "-size", "{}x{}".format(*size), "xc:#10142c"]
        command += [str(art), "-geometry", art_at, "-composite"]
        command += [str(stone), "-geometry", name_at, "-composite"]
        command += ["-font", FONT, "-gravity", "north"]
        for (colour, points, text), down in zip(lines, steps, strict=True):
            place = f"{middle - size[0] // 2:+d}+{top + down}"
            command += ["-pointsize", str(points), "-fill", colour, "-annotate", place, text]
        subprocess.run([*command, str(picture)], check=True)
        ffmpeg(
            *("-loop", "1", "-framerate", "60", "-i", picture),
            *("-f", "lavfi", "-i", "anullsrc=r=48000:cl=stereo", "-t", "6", *ENCODE),
            out / f"card-{shape}.mov",
        )


def cut(out: Path) -> None:
    side_by_side(out)
    wiped(out, 100, 150)
    cards(out)
    spec = json.loads(SHOTS.read_text())
    spec["music"] = str(out / spec["music"])
    for shot in spec["shots"]:
        shot["src"] = str(out / shot["src"])
    for shape in ("landscape", "portrait"):
        spec["card"][shape] = str(out / spec["card"][shape])
    (out / "shots.json").write_text(json.dumps(spec, indent=1))
    subprocess.run([sys.executable, CUTTER, out / "shots.json", out / "cut"], check=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("takes", nargs="*", help="every take by default")
    parser.add_argument("--draft", action="store_true", help="a small picture, to find the keys")
    parser.add_argument("--cut", action="store_true", help="make the trailers from the takes")
    options = parser.parse_args()
    if options.cut:
        again = [sys.executable, "-m", "tools.trailer", *sys.argv[1:]]
        status = build_turn.own_turn(trailer_cut.JOBS, trailer_cut.MEMORY_MB, again)
        if status is not None:
            return status
        cut(options.out.resolve())
        return 0
    unknown = set(options.takes) - set(TAKES)
    if unknown:
        parser.error(f"no take called {', '.join(sorted(unknown))}")
    for name in options.takes or TAKES:
        film(name, TAKES[name], options.out.resolve(), options.draft)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
