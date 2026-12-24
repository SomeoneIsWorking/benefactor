# Benefactor port — codemap

This map owns responsibility and placement only. Capability state belongs in
`docs/project-state.md`, product intent in `docs/project-goals.md`, execution
order in `docs/migration.md`, and evidence in the issue and RE-frontier records.

## Architecture

```text
player-owned Disk.1-Disk.3
          |
disk/image owner: identity, load, relocation, generation token
          |
Benefactor executor adapter --------> shared/amigaport 68000 interpreter
      |                                      |
      |                                      +-- maintained CPU execution owner
      +-- image-aware interception
          |                 |
          |                 +-- native override owners
          +-- OCS/CIA, frame, disk, interrupt service owners
                                  |
             render | audio | input | UI | platform/package

separate diagnostic target: same state/memory seam + independent PUAE oracle
```

The current modules are migration inputs. Intended framework/adapter locations
below describe ownership without asserting implementation state.

## Ownership table

| Subsystem | Responsibility | Current/target location | Entry point | Deep doc |
| --- | --- | --- | --- | --- |
| Product composition | Construct configuration, disk/image, host subsystems, overrides, and one gameplay executor | target app composition module | future product entry point | `docs/migration.md` |
| Typed configuration | Own environment, JSON, test-session, and default precedence; expose typed accessors so consumers never read environment variables | `src/port/config.c`, `src/port/config.h` | `pc_config_load`, `pc_cfg_int`, `pc_cfg_bool`, `pc_cfg_string` | `AGENTS.md` |
| Project paths | Discover the checkout and resolve typed project-local scratch roots without machine-specific paths | `src/port/project_paths.c`, `src/port/project_paths.h`, `tools/paths.py` | `pc_project_path`, typed Python path constants | `instructions/harness.md` |
| Process logging | One configurable sink/filter/format boundary, with global `log_level`, category thresholds, thread-local test capture, and a narrow C sink for future Lucent composition | `src/common/log.c`, `src/common/log.h` | `benefactor_log_configure`, `benefactor_log_write` | `AGENTS.md` |
| Disk and image ownership | Validate disks; load/decompress/relocate main, title, gameplay, and credits; assign generation identity | `src/engine/disk_boot.c`, `src/engine/overlay_load.c` | `overlay_load_main`, `overlay_load_title`, `overlay_load_gameplay`, `overlay_load_credits` | `docs/migration.md` |
| Gameplay level-data dispatch | Reset per-level native presentation state, then run the retail stream dispatcher and its callback setup through the interpreter | `src/port/overrides/level_load.c`, `src/runtime/guest_runtime.cpp` | `native_level_load` → `rt_call` | `instructions/gameplay-engine-map.md` |
| Gameplay hand-off low-memory init | Reconstruct the retail `$150` loader body's low-memory setup (`$3e`/`$184` card sentinels, `$1E.w` mode/difficulty word) that every `$577000` entry path depends on | `src/engine/gameplay_handoff.c`, `src/engine/gameplay_handoff.h` | `gameplay_handoff_prepare_low_memory` from the `$150` override, direct-to-gameplay, and restart-reinit | `instructions/gameplay-engine-map.md` |
| Benefactor executor adapter | Connect complete `amigaport` CPU state to title memory, services, overrides, exits, and invalidation | `src/runtime/guest_runtime.cpp`, `src/runtime/guest_runtime.h` | image-qualified execute/call interface | `docs/migration.md` |
| 68000 interpreter | Full PC/SR/exception/cycle state and a maintained CPU execution owner behind typed memory/service callbacks | intended sibling `shared/amigaport` repository | `amigaport` product API | `docs/migration.md` |
| Guest execution diagnostics | Turn the interpreter's retired-instruction ring into log dumps and debug-server listings | `src/port/guest_trace.c`, `src/port/guest_trace.h`, `src/port/control/` | `rt_insn_ring_*` / `rt_recent_snapshot` | `docs/issues/0007-interpreter-boundaries-and-beam-time.md` |
| Guest memory and Amiga devices | Checked runtime-memory access plus OCS/CIA registers, blitter, audio channels, frame and interrupt services | target Benefactor executor adapter, `src/engine/hw.c`, `src/engine/hw_audio.c`, `src/engine/hw_blitter.c` | adapter memory and service callbacks | `docs/hardware-layer.md` |
| Runtime interception | Validate active image tokens; classify self-original versus host-owned subroutine calls, apply scoped suppression, service callbacks, and bounded exits | `src/runtime/guest_runtime.cpp`, `src/runtime/guest_call_policy.*`, plus `src/port/overrides/` | executor dispatch callback and `rt_call` | `docs/issues/0014-title-owned-interpreter-call-policy.md` |
| LEVEL COMPLETE banner skip | A fresh fire press ends the banner's jingle and time count early, with the full score | `src/port/overrides/level_complete.c` | `level_complete_register` | `docs/issues/0040-space-does-not-skip-the-level-complete-banner.md` |
| Cheats | What makes the game easier: skip a level, invincible, fall damage, unlock all; their page in the options | `src/port/cheats.c`, `src/port/overrides/invincible.c` | `pc_cheat_*`, `pc_level_skip`, `pc_cheats_page_*` | `docs/plans/0060-cheats.md` |
| Player commands | What the buttons ask of the game after its stick decode: the Roll button, and the hop kept apart from Up with modern controls | `src/port/overrides/player_command.c` | `player_command_register` | `docs/plans/0052-hop-jump-and-climb-apart.md` |
| Native game behavior | Deliberate title replacements and enhancements grouped by subject | `src/port/overrides/` | `src/port/overrides/register.c` | `docs/re-frontier.md` |
| Game lifecycle | Title/gameplay state transitions, frame coordination, interrupt delivery, pause and save/load orchestration | `src/port/game_loop.c`, `src/port/port.h` | port lifecycle API | `docs/re-frontier.md` |
| RecompLauncher | What the launcher that started the game says: its folder for everything written, no update check, full screen; and the profile it sets the game up from | `src/port/launcher_host.*`, `src/port/save_import.*` (the first copy of the player's saves), `recomplauncher.json` | `pc_launcher_adopt`, `pc_launcher_active` | `docs/plans/0057-recomplauncher.md` |
| The player's files | Where settings, progress and saved states are kept, writing them without holding up the game, and a browser's lasting storage | `src/port/user_files.*`, `src/port/file_writer.*`, `platforms/web/saved_files.js` | `pc_user_file`, `pc_user_file_save`, `pc_user_files_written` | `docs/issues/0048-settings-and-saves-can-be-lost-with-the-place-the-game-starts-in.md` |
| Save states and rewind | What a state holds and when one can be taken (`state_image`, `common/state_parts`), the patch format, the save file with its picture, the rewind history, and the slots, keys and requests over them | `src/port/save_states.*`, `src/port/state_*`, `src/common/state_parts.*` | `pc_state_request_save/load`, `pc_save_states_tick`, `STATE_PART` for a native owner's statics | `docs/plans/0046-save-states-and-rewind.md` |
| Frame accounting | Where a frame's guest time went, split by owner (game flow / vblank vector / timer vector) with peaks, plus wait and delivery counts; the source of `/state`'s numbers and the watchdog's report | `src/port/frame_accounting.cpp`, `src/port/frame_accounting.h` | `benefactor::diag::FrameAccounting`, `pc_account_owner`, `pc_frame_accounting` | `CLAUDE.md` (Debugging the interpreter) |
| Guest vector table | Name the 68000 exception vectors the frame loop reads, and do the big-endian read once | `src/port/guest_vectors.c`, `src/port/guest_vectors.h` | `guest_vector_handler`, `GuestVector` | `docs/issues/0008-reference-product-differential.md` |
| Level and world geometry | How many levels each world has, level ↔ (world, level-in-world), the level-name table, which banner is on screen | `src/port/level_layout.c`, `src/port/level_layout.h` | `pc_level_split`, `pc_levels_in_world`, `pc_is_title_card_displayed` | — |
| Guest debugger | Breakpoints that stop the guest at an address and hold the game there so its state can be read | `src/port/debug/debugger.cpp`, `src/port/debug/debugger.h` | `pc_debug_breakpoint_reached`, `rt_set_breakpoint` | `CLAUDE.md` (Debugging the interpreter) |
| Interactive control channel | Play the game over HTTP: buttons, timed presses, pause/step, CPU registers, framebuffer | `src/port/control/control_server.cpp`, `src/port/control/input_script.cpp` | `pc_control_server_start`, `pc_control_frame` | `CLAUDE.md` (Debugging the interpreter) |
| Static-recompiler oracle | The retired translator product, kept as the reference the interpreter is measured against | `tools/oracle_diff.py`, branch `oracle` | `oracle_diff --setup` / `--play` | `docs/oracle.md` |
| Pacing and in-between pictures | Tick deadlines at the asked-for speed, display flips, a picture for every flip, where each record is between two ticks | `src/engine/frame_pacer.*`, `src/engine/flip_clock.*`, `src/render/scene_motion.*` | `pc_pace_show_until_next`, `pc_pace_frame_wait`, `scene_track` | `docs/plans/0043-steady-motion-at-the-exact-speed.md` |
| Guest beam waits | Charge recognized native and guest waits to the interpreter's cycle clock; yield at a completed game-flow wait | `src/engine/hw_beam.c`, `src/engine/hw_private.h` | `hw_vblank_wait`, `hw_beam_wait_below/_above/_scanline` | `docs/issues/0008` |
| Guest busy-waits | Recognising a custom-register poll in the player's own image and giving it a native owner, so the frame ends where the guest asks to wait | `src/port/wait_idiom.h`, `src/port/overrides/wait_idioms.c` | `pc_wait_idiom_at`, `pc_register_wait_idioms` | `docs/issues/0008` |
| Frame-by-frame lockstep | Drive both products a frame at a time, compare guest memory and the audio/video registers each frame, and stop on the FIRST disagreement with both parked | `tools/lockstep.py`, `src/port/lockstep.c`, `src/port/lockstep_digest.h` | `lockstep --play`, `pc_lockstep_frame` | `docs/oracle.md` |
| Rendering | Faithful/native scene construction, SDL presentation (Vulkan driver first), drop shadow and ambient darkness (`vignette.c`), effects, engine-view boundary | `src/render/` | `native_renderer.h`, `present_backend.h` | `instructions/rendering-overhaul-plan.md` |
| Window probe | Read back what the window really holds, scaling included, and resize it, for the control channel | `src/render/window_probe.c`, `src/render/window_probe.h` | `window_probe_capture`, `window_probe_resize` | `docs/issues/0039-a-one-pixel-seam-line-crosses-the-screen.md` |
| Input and actions | Keyboard/controller action mapping and device lifecycle | `src/port/input.c`, `src/port/input.h` | logical action API | `AGENTS.md` |
| Host UI | Pause, options, level selector, HUD, and touch presentation; edits config but does not own it | `src/port/pause_menu.c` (+ `pause_menu_draw.c`, `slot_page.c`, `update_page.c`), `src/port/level_select_ui.c`, `src/port/hud_icons.c`, `src/port/touch_controls.cpp` | port UI calls | `README.md` |
| Release version identity | One version string for the whole product: the build's banner, the pause panel, the Android package, and the tag a release is published under | `version.txt` (source of truth), `src/common/version.{h,c}`, `CMakeLists.txt`, `platforms/android/app/build.gradle`, `tools/publish_release.py` | `pc_version`, `read_version` | `README.md` |
| Updates as the menus see them | State, sentence, notes, reason it cannot be installed, and the player's presses | `src/port/update.h` | `pc_update_tick`, `pc_update_state`, `pc_update_install` | `docs/plans/0073-the-game-updates-itself.md` |
| Update hosts | Everywhere but in the browser over the shared self-update module, with this game's names and keys; the browser has none | `src/platform/game_update.{h,cpp}`, `src/platform/web_update.cpp` | `game_update_startup`, `game_update_finish` | `docs/plans/0073-the-game-updates-itself.md` |
| App icon | Author the product's mark once and emit every platform's form of it: desktop SVG, browser favicon, Android adaptive layers plus the pre-26 tile and a monochrome layer, Windows `.ico` and its resource statement, macOS `.icns` | `tools/draw_app_icon.py` (generator), `platforms/icons/benefactor.svg` (the mark) | `python -m tools.draw_app_icon --write` / `--check` / `--sheet` / `--android-preview` | `docs/project-state.md` |
| Platform integration | Android JNI/activity handoff and package metadata | `src/platform/`, `platforms/` | platform bridge | `README.md` |
| Setup screen flow | Drive the shared in-app setup screen, apply the platform's picker result, and turn an accepted set into the disks the product boots with; the same state machine is stepped once per frame by the browser host | `src/platform/setup_flow.{h,cpp}` | `benefactor::platform::run_setup_flow`, `benefactor::platform::SetupFlow::{open,step,deliver}`, `committed_disks` | `docs/project-state.md` |
| Browser setup host | Own the WASM entry: step the shared setup flow on the browser's animation frame, answer one pick from the page's chooser bridge, then hand the accepted disks to the runtime | `src/platform/web_setup.cpp` | `benefactor_web_pick_begin`, `benefactor_web_pick_add`, `benefactor_web_pick_end`, `benefactorWebPickFiles` | `docs/project-state.md` |
| Picker report translation | Turn the private directory and document names a platform picker reports into the candidate paths the staged-set resolver validates | `src/platform/selection_report.{h,cpp}` | `benefactor::platform::selection_report_paths` | `docs/project-state.md` |
| Staged-set resolution | Recognise a disk image by its contents, say what a refused file is, and resolve three images or one bounded ZIP into the store's all-or-nothing publication | `src/platform/staged_disks.{h,cpp}`, `src/platform/disk_identity.{h,cpp}` | `benefactor::platform::validate_staged_disks`, `identify_disk`, `validate_set` | `docs/project-state.md` |
| Android application policy | Benefactor disk identity and promotion, picker-result hand-off, touch-action meaning, orientation, and package resources; shared Activity lifecycle, SAF staging, and touch contacts belong to `shared/android-port` | `platforms/android/` consuming the sibling `shared/android-port` runtime | `BenefactorActivity` and Gradle package | `README.md` |
| Desktop disk setup | Native first-run picker behind the shared in-app setup screen, then exact identity validation | `src/platform/desktop_setup.cpp` | `desktop_setup_disks` | `docs/project-goals.md` |
| Desktop disk-selection storage | Read the last committed paths, prepare ZIP imports in an inactive slot, and publish a complete set without losing the previous selection on failure | `src/platform/disk_selection_store.*` | `benefactor::platform::DiskSelectionStore` | `docs/project-state.md` |
| Browser chooser bridge | Open the browser's own file chooser, move the chosen documents into the module's filesystem, and answer the native pick exactly once; identity, archives, and the screen stay in the product | `platforms/web/disk_setup.js` | `benefactorWebPickFiles`, `benefactorWebStatus` | `docs/project-state.md` |
| Differential oracle | PUAE comparison, input driving, state/frame capture, trace, first-divergence reporting, and its single stable scratch activity | `src/harness/`, `vendor/libretro-uae/` | harness executable, REPL, `harness_artifact_path` | `instructions/harness.md` |
| Standalone PUAE observation | Independently build the libretro core and record test-only video/audio/chip-memory frame traces without linking the game product | `src/harness/puae_oracle.cpp`, `src/harness/puae_options.*`, `tools/build_puae_oracle.py`, `vendor/libretro-uae/` | `tools.build_puae_oracle` → `build/puae-oracle/puae_oracle` | `instructions/harness.md` |
| Build, launch, packaging | Locked provisioning/build policy, slim launcher, AppImage and Android assembly | `CMakeLists.txt`, `bootstrap.py`, `tools/`, `platforms/` | `run.sh` -> `bootstrap.py` | `docs/migration.md` |
| Source policy | Scan all retained first-party product/test source and reject retired static paths/interfaces/vocabulary, direct diagnostic-harness product coupling, process-stream output outside logging, environment reads outside configuration, shell tooling, new oversized modules, and growth of frozen monoliths | `tools/source_policy.py`, `tests/test_source_policy.py` | `tools/source_policy.py` | `AGENTS.md` |
| Asset-free CI | Run the retained-source verifier from a clean full-history checkout without game disks or runtime inputs | `.github/workflows/source-policy.yml` | GitHub Actions -> `uv run --frozen python -m tools.verify` | `docs/project-state.md` |
| Packages built on the maintainer's computers | The AppImage, the Windows package, the browser copy, the Android package and a Mac's own, from a fresh clone of one commit with pinned shared code; the pinned appimagetool; the build records the signing tool asks for | `tools/release_build.py`, `tools/build_appimage.py`, `tools/build_desktop.py`, `tools/build_wasm.py`, `tools/check_windows_imports.py` | `release_build.build` | `docs/plans/0075-releases-are-built-on-the-user-s-own-computers.md` |
| Hosted macOS build | Build and attest the macOS package on a tag when no Mac is to be had, and add it to the draft GitHub Release; the list of pins | `.github/workflows/release.yml`, `tools/build_desktop.py`, `tools/check_macos_app.py`, `tools/publish_release.py` | `tools.release check --macos-from github` | `docs/plans/0075-releases-are-built-on-the-user-s-own-computers.md` |
| Making a release | The only way a version is tagged and published: the checks it must pass, trying the finished packages, the draft release with its notes, signing, publishing the release and the browser copy | `tools/release.py` | `python -m tools.release cut`, `check`, `web` | `AGENTS.md` |
| Trailer | Film the port's features with scripted keys, and cut them to the game's own music | `tools/trailer.py` (takes), `tools/trailer_shots.json` (the cut); re-harness `film_sdl3.py`, `trailer_cut.py` | `python -m tools.trailer OUT`, then `OUT --cut` | `docs/plans/0071` |
| Windows under Wine | Start the Windows build here as a named Windows user: the installation per user, the environment | `tools/wine.py` | `wine.environment`, `wine.installation` | `docs/issues/0062` |
| Pinned shared revisions | Every shared checkout the release workflow pins must name a pushed commit, because the local build resolves a sibling tree and CI authenticates the pin | `.github/workflows/release.yml` (single list of pins), `tools/pinned_revisions.py` | `require_pinned_revisions`, `python -m tools.pinned_revisions` | `AGENTS.md` |
| Disk identity | Validate the exact three player-owned images without extracting content | `tools/disk_identity.py`, `tools/verify_disks.py` | `validate_disk_set` | `README.md` |
| Disk forms | Turn whatever form the player's disks come in (ADF, IPF, extended ADF, ZIP, LHA) into the three known images | `src/platform/disk_forms.cpp`, `adf_disks.cpp` (the game's blocks in ordinary ADFs), `raw_disk.cpp` (raw tracks), `lha_archive.cpp` | `read_disk`, `DiskCollection` | `docs/plans/0063`, `docs/plans/0065` |
| Reverse engineering | The game's images, symbol map, notes and RE frontier, in a repository of their own; a finding is committed there first | `vendor/benefactor-decomp/` (submodule `benefactor-decomp`) | `tools/split.py` there | `vendor/benefactor-decomp/docs/re-frontier.md` |
| Named addresses | One generated C header for each image of the game (`GAMEPLAY_…`, `TITLE_…`, `RAM_…`), from the decomp's symbol maps | `vendor/symbol-constants/` (shared submodule), `CMakeLists.txt` target `benefactor_symbols`, `tools/game_symbols.py` for the tools | `#include "gameplay_symbols.h"`, `address("gameplay", "player_x")` | `docs/plans/0069` |

## Where does new work go?

| Change | Owner |
| --- | --- |
| 68000 registers, SR/flags, exceptions, instruction semantics, or execution core | `shared/amigaport` |
| Benefactor memory/image conversion, interception, bounded calls, or invalidation notification | Benefactor executor adapter |
| Disk identity, loader behavior, or image generation | disk/image owner |
| Title address, image-qualified override, or scoped original-call registration | native override registry |
| OCS/CIA, blitter, audio-device, or frame-service behavior | existing engine hardware owner |
| Scene construction, widescreen, renderer effects, or presentation | `src/render/` |
| Persistent option or environment/CLI precedence | typed configuration owner |
| Project-local recurring scratch path or harness artifact | project path owner plus `src/harness/artifacts.c` |
| Settings presentation for an existing option | host UI owner |
| How a new version is checked, downloaded or installed | shared/self-update; here only its names, keys and words (`game_update.cpp`) |
| Diagnostic output routing | Lucent-backed logging owner |
| Repeatable runtime scenario or differential comparison | `src/harness/` and its driving tools |
| Binary-derived fact, named address or native replacement grounding | `vendor/benefactor-decomp` first, then the submodule moves here with the change that uses it; a problem in the port is an issue |

## Source tree

```text
benefactor/
├── src/
│   ├── main.c        preserved host composition input; not a current product
│   ├── runtime/      image-qualified Benefactor/amigaport adapter contract
│   ├── engine/       memory, disk/image, OCS/CIA, blitter, audio
│   ├── port/         lifecycle, input, UI, configuration, native overrides
│   ├── render/       scene construction and SDL presentation
│   ├── platform/     Android/platform bridge, first-run setup, update hosts
│   ├── common/       shared public value contracts
│   └── harness/      PUAE differential and interactive diagnostics
├── platforms/        package/platform composition
├── tools/            modular Python launch, identity, policy, package, and RE tooling
├── tests/            focused Python tests for shipping tooling and policy
├── instructions/     plans and dated evidence of the port; pointers to the decomp's notes
├── docs/             intent, state, ownership, migration, issues, and RE frontier
└── vendor/           the decomp (`benefactor-decomp`), `symbol-constants` and the oracle's source
```
