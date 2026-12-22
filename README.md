# Benefactor

*Benefactor* is a 1994 Amiga puzzle platformer by Digital Illusions, published by Psygnosis. Sixty levels, each with
Merry Men locked in cells: find the keys, work the levers and machines, and bring everyone home. This is the original
game as a program of its own for today's computers and phones. No emulator to set up, no disk swapping, no loading.

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

![The caves in widescreen](screenshots/caves.png)

| | |
| --- | --- |
| ![Egyptian ruins](screenshots/ruins.png) | ![Treetop huts](screenshots/treetops.png) |
| ![A dungeon](screenshots/dungeon.png) | ![Ice caverns](screenshots/ice.png) |
| ![A machine complex](screenshots/machines.png) | ![The cheats page](screenshots/cheats.png) |

## How to start

1. Download the [latest release](https://github.com/SomeoneIsWorking/benefactor/releases/latest) for your system, or
   [play in the browser](https://someoneisworking.github.io/benefactor/).
2. Start it and choose your own copies of the game's three disks, or one archive with all three. It asks once.

| System | Download | Needs |
| --- | --- | --- |
| Windows | `Benefactor-windows-x86_64.zip` | 64-bit |
| Linux | `Benefactor-x86_64.AppImage` | glibc 2.35 or newer (Ubuntu 22.04, Fedora 36) |
| macOS | `Benefactor-macos-arm64.zip` | Apple Silicon. The app is not notarized: allow it under Privacy & Security the first time |
| Android | `Benefactor-arm64-v8a-release.apk` | 64-bit ARM, Android 5 or newer |

### The disks

No game files are included. You need copies of the game's three original disks. Any of these forms works:

- `.ipf` files, or extended `.adf` files, which keep a disk exactly as it is.
- The files `Disk.1`, `Disk.2` and `Disk.3` that WHDLoad's installer makes, 1,003,520 bytes each.
- One `.zip` or `.lha` with all three.

Start the game, press Choose files and pick all three, or the one archive. You can also drop them on the window. The
names do not matter: the game knows the disks by their contents, and says what is wrong with any other file.

These do not work: ordinary `.adf` files (901,120 bytes), `.dms`, and cracked or altered versions. The disks have their
own format, which an ordinary disk copier cannot read.

To make the files from your own disks, use the Amiga program WHDLoad, which runs disk games from a hard disk:

1. On an Amiga with a hard disk and WHDLoad, start WHDLoad's installer for Benefactor.
2. Insert the three original disks when it asks.
3. Copy `Disk.1`, `Disk.2` and `Disk.3` from the folder it made to your computer or phone.

To check files of the second kind, compare these. The CRC is also shown on the setup screen:

| Disk | CRC-32 | SHA-256 |
| --- | --- | --- |
| `Disk.1` | `97DD4424` | `25416a6e390cbe94e4b2375c9513a2adf3411072fc5b6069ea34a0f3ff697916` |
| `Disk.2` | `B4351245` | `f3649c8db4adfce3c7da5e21cb018be098404771eceeec44741c2528e9071b73` |
| `Disk.3` | `F3C54B24` | `8dd262d02174a6706d5214b25f7bd9fc4bffe94761e16c209b880bc1dd8e7a42` |

## What it adds

- **Widescreen** that shows more of the level, up to ultrawide. The original 4:3 picture is a setting away.
- **Smooth motion** at your screen's refresh rate, with drop shadows and ambient darkness if you like.
- **Save states** with pictures, and **rewind**: hold a key and take the mistake back.
- **Level select** instead of passwords, with your progress kept.
- **Modern controls**, optional: one button to jump, one to pick up and use things. Every key and button can be changed.
- **Platformer jumps**, optional: steer in the air, hold the button to jump higher.
- **Turbo and fast forward**; the music keeps its own speed.
- **Free camera** to look over the level.
- **Cheats**: skip a level, invincible, lighter falls, all levels open.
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
  builds have not been played by us. Please [report](https://github.com/SomeoneIsWorking/benefactor/issues) what you meet.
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
