---
id: 71
title: A trailer of the port's features on the SomeoneIsWorking YouTube channel
status: done
created: 2026-12-23
---

## What is wanted

Asked on 2026-12-23: trailers for the ports on the SomeoneIsWorking channel, this one first. It mostly shows what the
port adds, such as touch controls, widescreen and drop shadows, and may go up without being watched by the user first.

- 30 to 45 seconds in landscape, and a portrait Short from the same footage.
- One shot for each feature, plain without reading, the strongest first, with a short caption.
- Filmed from v0.8.3 with its own sound and music. Nothing the release cannot do, no claim that was not checked.
- An end card: the name, the address, the platforms, and that the player's own copy of the game is needed.
- Uploaded unlisted; public only if YouTube's copyright check is clean, because the channel also holds another
  product's store trailer.

## Shots

| Feature | How it is shown | Where it is in the game |
| --- | --- | --- |
| Widescreen and ultrawide | The window grows from 4:3 while the level goes on | ASPECT RATIO: AUTO |
| Smooth motion | The same steps slowed down, beside the original renderer | HARDWARE renderer |
| Touch controls | Fingers on the buttons of the Android layout | `src/port/touch_controls.cpp` |
| Rewind | A mistake taken back | Backspace, left trigger, touch |
| Save states | The page with its pictures | SAVE STATE, LOAD STATE |
| Drop shadows | The same moment without and with them | GRAPHICS |
| Platformer jumps | Steering in the air | JUMP PHYSICS |
| Free camera | Over the level while it waits | C, Back, touch |
| Cheats | The page being used | CHEATS |
| Level select | Moving through the worlds | LEVEL SELECT |
| Changing keys | A key being set | KEYBOARD BINDINGS |

Left out: moving the touch buttons, which the game cannot do, and ambient darkness, too faint to see in a short shot.

## How it is made

- re-harness `tools/film_sdl3.py` films the published Linux program from the inside: its clock moves only when it
  sleeps, keys and touches come from a script at exact frames, and nothing is shown or played aloud. The same script
  gives the same film.
- The touch shot comes from a Linux build of the same source with `BENEFACTOR_TOUCH_CONTROLS`, the Android layout.
- re-harness `tools/trailer_cut.py` cuts the shots to the music.
- The end card's picture and name are the game's own title screen; the music is its intro tune.

## Published (2026-12-23)

- Landscape, public: https://youtu.be/pGFvYS_ue38 ("Benefactor - Trailer (Amiga classic on PC, Mac and Android)").
- Portrait Short, public: https://youtu.be/OQQmdjXJkto.
- Both were unlisted until YouTube's check reported no copyrighted content. The recordings are not kept:
  `python -m tools.trailer OUT` and `OUT --cut` make them again.
- Three earlier uploads were replaced and deleted. The first had the game's own music under the trailer's. The second had
  sound effects that did not belong to its pictures: its takes were filmed with `mute_music`, which also stops the level
  at GET READY. Takes are filmed with `audio_sfx_only` now, which leaves out the music alone. The third had the name on
  its end card cut out as a rectangle.
- The name in stone has no right end anywhere in the game: it runs off the title screen. On the card it runs off the
  edge in the same way.
- The README's Showcase links the trailer through its own picture, `docs/screenshots/trailer.webp`. The
  video's thumbnail on YouTube is the same end card without the play button.
