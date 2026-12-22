# Development

A native port of *Benefactor*: the disk, hardware, picture, sound, input and menu code is ours, and every part of the
game not replaced by it runs on demand in the 68000 interpreter of `shared/amigaport`. What works is in
`docs/project-state.md`, where code goes in `docs/codemap.md`, and the way here from the retired 68000-to-C product in
`docs/migration.md`.

No game disk, Kickstart ROM, WHDLoad file, generated guest code or reconstructable game asset belongs in the repository
or its packages.

## Build and run

`./run.sh` is the fresh-clone interface and delegates to a locked Python
initializer. It checks out the shared trees the build consumes — the 68000
runtime, the logging and control library, the setup screen and its renderer —
at the revisions the release workflow pins, validates the player's three disks,
builds the native product, and launches it; `./run.sh --browse` opens a desktop
file picker for selecting the disk set. Tests and oracle runs remain separate
commands.

## Runtime

Benefactor loads four executable image generations that reuse guest addresses:
main/intro, title/menu, gameplay, and credits. The product therefore keys active
execution and native overrides by image generation plus address. A
native override can make a scoped original call through the interpreter owner.
For this Amiga-class title, that interpreter may be the default shipping CPU.
Only representative interactive gameplay can prove it: x86-64 desktop, Apple
Silicon macOS, and Android arm64-v8a each need correctness and sustained
performance evidence; boot, menus, and FMV-like output are insufficient.

The existing native owners remain valuable:

- disk reads, ATN decompression, overlay relocation, and instant loading;
- chip RAM, OCS/CIA service boundaries, blitter, and Paula audio;
- faithful/native/Vulkan rendering and deterministic widescreen;
- logical input, controller/touch policies, pause/options, and level selection;
- native game-flow, interaction, physics, camera, effects, cheats, and
  accessibility behavior; and
- PUAE differential driving, state/frame inspection, and runtime probes.

Architecture and responsibility placement are in `docs/codemap.md`. Recovered
gameplay and audio facts remain in `instructions/gameplay-engine-map.md` and
`instructions/audio-engine.md`.

## Comparing with the original

PUAE development comparisons additionally use player-supplied files under
`harness/`:

```text
Benefactor.slave       7ee0edba0e0f3eb8da38fb3aaccead4324e7aa12a6d99ad81a9c15ecf33d4670  1084 bytes
kick40068.A1200        6d43840d4099a74170ea0f0425b6257c3891ebcaa39c4d1840075a9ab22b5707  524288 bytes
```

The intended standalone product does not require Kickstart, WHDLoad, PUAE, or
Ghidra.

PUAE (libretro-uae, under its own licence) is a development oracle, not part of the game.
