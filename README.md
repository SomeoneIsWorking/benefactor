# Benefactor

*Benefactor* is a 1994 Amiga puzzle platformer by Digital Illusions, published by Psygnosis. Sixty levels, each with
Merry Men locked in cells: find the keys, work the levers and machines, and bring everyone home. This is the original
game as a program of its own for today's computers and phones. No emulator to set up, no disk swapping, no loading.

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

## Showcase

[![Watch the trailer](docs/screenshots/trailer.webp)](https://youtu.be/pGFvYS_ue38)

*[Watch the trailer](https://youtu.be/pGFvYS_ue38) (41 seconds), or its [upright version](https://youtube.com/shorts/OQQmdjXJkto) for phones.*

![The original motion beside the port's](docs/screenshots/smooth-motion.webp)

*The same run at half speed. On the right (this port) every picture changes; on the left (the original motion) only
every second or third one does.*

| | |
| --- | --- |
| ![Treetops, ultrawide](docs/screenshots/wide.webp) *An ultrawide window shows more of the level* | ![Touch controls](docs/screenshots/touch.webp) *Touch controls on phones* |
| ![The page of save states](docs/screenshots/states.webp) *Save states with pictures* | ![The cheats page](docs/screenshots/cheats.webp) *Cheats, if you want them* |
| ![The caves](docs/screenshots/caves.png) *Caves* | ![Egyptian ruins](docs/screenshots/ruins.png) *Egyptian ruins* |
| ![Treetop huts](docs/screenshots/treetops.png) *Treetops* | ![A dungeon](docs/screenshots/dungeon.png) *A dungeon* |
| ![Ice caverns](docs/screenshots/ice.png) *Ice caverns* | ![A machine complex](docs/screenshots/machines.png) *Machines* |

## How to start

1. Download the [latest release](https://github.com/SomeoneIsWorking/benefactor/releases/latest) for your system, or
   [play in the browser](https://someoneisworking.github.io/benefactor/).
2. Start it and choose your own copies of the game's three disks, or one archive with all three. It asks once.

| System | Download | Needs |
| --- | --- | --- |
| Windows | `Benefactor-windows-x86_64.zip` | 64-bit |
| Linux | `Benefactor-x86_64.AppImage` | glibc 2.35 or newer (Ubuntu 22.04, Fedora 36) |
| macOS | `Benefactor-macos-arm64.zip` | Apple Silicon, macOS 13.3 or newer. The app is not notarized: allow it under Privacy & Security the first time |
| Android | `Benefactor-arm64-v8a-release.apk` | 64-bit ARM, Android 5 or newer |

### The disks

No game files are included. You need your own copies of the game's three disks. Any of these forms works:

- Ordinary `.adf` files.
- `.ipf` files, or extended `.adf` files.
- The `Benefactor_v1.2_0636.lha` package for WHDLoad, or the files `Disk.1`, `Disk.2` and `Disk.3` from a WHDLoad
  install.

They can be loose, in one `.zip`, or in a `.zip` each.

Start the game, press Choose files and pick all three at once, or the one archive. You can also drop them on the window.
The names do not matter: the game knows the disks by their contents, and says what is wrong with any other file.

An ordinary `.adf` cannot hold the disks as they were made, so those files are versions somebody converted. The game
looks for its own data in them, and takes them when all of it is there and unchanged. That holds for the version known
as CLS, with or without a trainer; the trainer's cheats do not come along. If yours is refused, please open an issue
with the name of the version. `.dms` files do not work.

These are the sums of files that work. The first three are also on the setup screen:

| File | CRC-32 | SHA-256 |
| --- | --- | --- |
| WHDLoad `Disk.1` | `97DD4424` | `25416a6e390cbe94e4b2375c9513a2adf3411072fc5b6069ea34a0f3ff697916` |
| WHDLoad `Disk.2` | `B4351245` | `f3649c8db4adfce3c7da5e21cb018be098404771eceeec44741c2528e9071b73` |
| WHDLoad `Disk.3` | `F3C54B24` | `8dd262d02174a6706d5214b25f7bd9fc4bffe94761e16c209b880bc1dd8e7a42` |
| CLS disk 1, `.adf` | `4CED7A74` | `0b7bc60dacc4ab66bb582c51d8fd12181693749f05ac49b7d7acbc31eeee9b71` |
| CLS disk 2, `.adf` | `A94252A6` | `2acbe50c90ad2302d97eaa0d18fa9eb6f8c15548817142676eb3960cb4ecd2be` |
| CLS disk 3, `.adf` | `03F20724` | `afa4b06727dbf7c0d75649d4737bc832dbbb4ff95cf8c0bdd20a37260cb25b2a` |

## Revamped Features

What this port adds to the 1994 game:

- **Widescreen** that shows more of the level, up to ultrawide. The original 4:3 picture is a setting away.
- **Smooth motion** at your screen's refresh rate, with drop shadows and ambient darkness if you like.
- **Save states** with pictures, and **rewind**: hold a key and take the mistake back.
- **Level select** instead of passwords, with your progress kept.
- **Modern controls**, optional: one button to jump, one to pick up and use things. Every key and button can be changed.
- **Platformer jumps**, optional: steer in the air, hold the button to jump higher.
- **Turbo and fast forward**; the music keeps its own speed.
- **Free camera** to look over the level.
- **Cheats**: skip a level, invincible, lighter falls, all levels open.
- **Updates itself** on Windows and Linux, when you say so in the menu.
- **Keyboard, controllers and touch**, and a pause menu wherever you are.

All of it can be switched off, and the game underneath is the original one.

## Controls

| | Keyboard | Controller |
| --- | --- | --- |
| Move, climb, duck | arrow keys | D-pad or left stick |
| Hop | Up | Up |
| Fire: pick up, use; with a direction, jump | Z, Space, Enter or left Ctrl | A or B |
| Rewind (hold) | Backspace | left trigger |
| Fast forward (hold) | Tab | right trigger |
| Quick save / load | S / D | set them in the menu |
| Free camera | C | Back |
| Menu | Esc | Start |

## Known problems

- The Linux download does not start on systems older than the ones named above.
- The newest Windows build has been played on Linux through Wine, not on Windows itself. The newest macOS and Android
  builds were made but not played before release. Please [report](https://github.com/SomeoneIsWorking/benefactor/issues) what you meet.
- The intro's story text scrolls in small steps, as it did on the Amiga, not at your screen's refresh rate. So does
  everything with the Original renderer.
- Merry Men can die, and some levels cannot be won without them. Retry, rewind or skip the level from there.

## For developers

`./run.sh` builds the game from a fresh clone and starts it. How it works, what it is built from and how it is tested:
[docs/development.md](docs/development.md).

## Credits

*Benefactor* was developed by Digital Illusions and published by Psygnosis. This is an unofficial project and holds
only its own code and documentation, under the MIT licence (`LICENSE`). SDL and Lucent keep their own licences.

Built with AI assistance (Claude and other LLMs).
