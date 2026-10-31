# PIN1 — Physical Pac-Man arrow-input stall investigation

**Outcome B — Diagnostic candidate ready; physical cause unresolved.**

The report describes the Native ELF path used by Pac-Man on guideXOS Server. The reported symptom is that Pac-Man stayed near the lower-left junction while ghosts continued moving and the user pressed arrow keys. This is useful evidence of a gameplay/input failure, but it does not identify where the input was lost. The referenced `IMG_2368.mp4` was not present in the attachment directory or Pac-Man checkout; only the user's written description was available, so the video was not inspected.

## Checkout and change record

| Repository | Starting state | Ending state | Changes |
| --- | --- | --- | --- |
| Pac-Man (`D:\dev\pacman`) | `master`, `0e77245912f82571773a200df3209b10a089e370`, clean | Same branch and HEAD; task edits are uncommitted | This report, diagnostic overlay/build option, diagnostic manifest, README instructions, and hosted regression coverage (listed below) |
| Canonical Server (`D:\dev\guideXOSServer`) | `main`, `080928710398ec02f728e573838d76fc0b0bfe49` | Source and HEAD left unchanged | Read-only inspection. Existing unrelated untracked artifacts were left untouched. |
| Isolated Server checkout (`D:\dev\guideXOSServer_INPUT_RELIABILITY`) | `INPUT_RELIABILITY`, `b4a192c6c87cdea9ad4549d4ab5a07d7856d1097` | Source and HEAD left unchanged | Used only as a unique package output location; existing untracked output was preserved. |

No commits were made and nothing was pushed. There are no Pac-Man source edits in the Server checkout. The Pac-Man working tree contains untracked `guidexos/build-pin1-tests/`, `guidexos/build-pin1-production/`, and `guidexos/build-pin1-diagnostic/` build directories. An intermediate diagnostic staging package from before the separate app identity was added is also preserved under the isolated Server checkout's candidate output; use the final `PacManInputDiagnostic` path below.

Pac-Man files changed:

- `guidexos/CMakeLists.txt`
- `guidexos/README.md`
- `guidexos/src/main.cpp`
- `guidexos/src/renderer.h`
- `guidexos/src/renderer.cpp`
- `guidexos/tests/game_logic_test.cpp`
- `guidexos/app-input-diagnostic.json` (new)
- `guidexos/PIN1_INPUT_RELIABILITY_REPORT.md` (this report)

No applicable `AGENTS.md` was present in the Pac-Man or Server working trees. The existing `docs/INPUT_RELIABILITY_SIR2.md` in the isolated Server checkout documents earlier FIFO/overflow hosted checks and explicitly lacks QEMU/physical qualification; it is not the canonical Server `main` checkout.

## Production path and intended controls

The production `guidexos` Native ELF loop waits for an event with a 10 ms timeout and drains additional queued events with zero timeout, up to a batch limit of 16 total events. It ignores events for another window, clears steering on focus loss, maps arrow key-down to a direction request and key-up to a release, then advances game logic on fixed 10 ms steps (up to eight catch-up updates per loop). The production path is in `guidexos/src/main.cpp`; event batching is in `guidexos/src/pacman_event_batch.h`.

The existing game control semantics intentionally buffer a requested turn until the player reaches an eligible tile alignment. A brief tap can be released before the next simulation tick without losing an unaccepted turn request. A blocked request remains pending until it can be accepted or replaced. Once a direction is accepted, releasing its key clears active steering. Pac-Man stops updating game logic while the app is unfocused. These semantics are now exercised through the production game logic in the hosted tests; no movement or keyboard behavior was changed for this investigation.

## Findings

### Proven by source inspection or hosted tests

- The app drains multiple events per loop instead of stopping after the first event. The batch cap is 16, including the initial event.
- A down/up tap entirely between game updates preserves an unaccepted turn request. Repeated makes, repeated taps, queued direction changes, releases, blocked-then-legal turns, and pre/aligned/post-junction requests pass hosted tests.
- Arrow scancode translation in the canonical PS/2 decoder handles the Set-2 extended arrow codes and break prefix consistently in the inspected source. Typematic makes can produce repeated events. The physical laptop's actual keyboard backend was not identified.
- The canonical Server has distinct legacy and Native ELF keyboard FIFOs, each declared as a 64-slot ring with one sentinel slot (63 usable events). The enqueue path skips insertion when the ring is full and exposes no drop counter to this app. This confirms the capacity and silent-overflow concern for the current source; it does not show that the user's queue overflowed.
- The Native ELF adapter (`kernel/core/native_elf_baremetal.cpp::host_poll_event`) pulls keyboard events from the global `ps2keyboard::get_event` queue and maps the four arrow codes while preserving key-down/key-up. It is therefore a shared consumer rather than a queue owned by a Pac-Man window. If another Native ELF poller is active, it could consume an event first. No such competing poller was established in the reported run.
- The canonical PS/2 mouse IRQ handler reads and discards a byte when the output-buffer status says it came from the keyboard. This is a source-level keyboard-byte drop path if that branch is reached. Whether IRQ12 received a keyboard byte on the laptop, and whether this caused the stall, were not established.
- Focus loss clears steering. Because the user reports ghosts kept moving, a complete simulation stop is less consistent with the written symptom, but the absent video means that observation could not be checked and does not rule out partial input or rendering issues.
- Pac-Man app code cannot read the Server's keyboard-ring overflow counter because no such counter is exposed through the Native ELF event ABI. The overlay correctly displays `DROP NA` instead of implying a measurement.

### Not reproduced / still hypotheses

- No Pac-Man movement, turn-alignment, timing, release, blocked-request, or respawn defect was reproduced in hosted tests. This is not physical qualification.
- A dropped keyboard byte in the PS/2 IRQ12 path, silent Native FIFO overflow, another app consuming the shared queue, focus/window routing, a laptop-specific keyboard backend issue, or an interaction outside the hosted game model could explain the report. None is confirmed as the physical cause.
- Queue overflow was not induced through Pac-Man's hosted production path because that queue is in the Server kernel and is not accessible to the Pac-Man hosted test harness.

## Diagnostic candidate

An opt-in overlay is compiled only when `PACMAN_ENABLE_DIAGNOSTICS=ON` and `PACMAN_ENABLE_INPUT_DIAGNOSTIC_OVERLAY=ON`. It is disabled by default, cannot be combined with the performance overlay or gameplay test hooks, and has a distinct app ID (`com.guidexos.pacman.input-diagnostic`) and package directory. It draws in the 32-pixel status strip above the maze, not over the maze.

The strip shows a saturating count of arrow transitions received by the app (`EV`), last arrow and down/up action, requested and current directions, player tile and sub-tile position, game state, and a `WHY` movement/focus/request condition. `FRAME` and `SIM` heartbeats help distinguish a live app/render loop from a stalled simulation. The app refreshes the diagnostic view at a bounded 250 ms idle interval and suppresses per-key/per-turn serial log spam in this mode. `DROP NA` explicitly means the server queue drop count is unavailable to the app.

Final staged artifact:

- ELF: `D:\dev\guideXOSServer_INPUT_RELIABILITY\out\pacman-pin1-physical-candidate\diagnostic\Apps\PacManInputDiagnostic\bin\amd64\pacman-input-diagnostic.elf`
- SHA-256: `6A3F6BE71268E51E8C03DB036B2C04089F5BE7CEC3B64A8B1C8007FCD7051704`
- Size: 91,248 bytes; ELF64 little-endian amd64.
- The package contains 11 files and uses the distinct diagnostic manifest at `D:\dev\guideXOSServer_INPUT_RELIABILITY\out\pacman-pin1-physical-candidate\diagnostic\Apps\PacManInputDiagnostic\app.json`.
- This is a staged app package, not a complete ESP or bootable Server image. No release candidate path was overwritten.

The production ELF was also built with the overlay and diagnostics disabled, using the separate production package path `D:\dev\guideXOSServer_INPUT_RELIABILITY\out\pacman-pin1-physical-candidate\production\Apps\PacMan\bin\amd64\pacman.elf` (SHA-256 `FDE40A898F15195DC1E3E4800EF558F28FD3C93043C9B18B4F434F3A193246D5`, 64,888 bytes). Both package variants used the established Pac-Man CMake staging flow and separate output roots.

## Validation and limits

- Production game logic suite, diagnostic configuration: passed, `groups=38 checks=1609`. Includes the overlay check that status-strip pixels are drawn without changing maze pixels.
- Production game logic suite, diagnostics-off configuration: passed, `groups=38 checks=1607`.
- Hosted coverage includes taps fully between ticks; all four arrow directions; held/repeated makes and repeated taps; requests slightly before, exactly at, and slightly after junction alignment; a blocked request followed by a legal replacement; reversals and multiple queued transitions/releases; immediate movement after respawn; and frame intervals of 1, 5, 10, 16, 17, 33, 80, 500, and 5000 ms.
- Endurance suite: passed, `groups=5 checks=85`; simulated 60 minutes / 360,000 steps, longest stationary Pac-Man interval 2 steps, 3 deaths, 2 respawns, 1 game over/restart.
- Production Native ELF target with diagnostics and overlays off: built and staged successfully.
- Diagnostic Native ELF target with diagnostics and input overlay on, performance overlay and test hooks off: built and staged successfully.
- `git diff --check`: no whitespace errors; Git reported only LF-to-CRLF working-copy warnings.
- No QEMU launch, QAC admission, or physical laptop run was performed, as required for PIN1. Hosted tests cannot determine whether the physical Server input queue lost or redirected an event.

## Physical retest

1. Install or stage the separately named `PacManInputDiagnostic` package on the physical Server using its normal app deployment process; retain the current release app unchanged.
2. Reproduce the lower-left junction scenario and film the status strip while tapping, then holding, each arrow direction. Include enough time to see `FRAME` and `SIM` change (or stop) and record the displayed `EV`, last key/action, request/current direction, position, state, `WHY`, and `DROP NA`.
3. Try moving away from the junction and reversing direction. Repeat after death/respawn, including an immediate arrow press after respawn.
4. Record the Server source/image identity, attached physical keyboard or dongle, active apps, and whether focus changed during the attempt. Preserve the video and logs with the test result.

Interpretation: if physical presses do not change `EV`, investigate before or at the app event adapter/queue. If `EV` changes but the requested direction does not persist, inspect app event handling. If the request persists while `WHY` reports a blocked turn/wall, inspect turn eligibility and maze collision at that position. If `FRAME` stops, rendering/event-loop progress stalled; if `FRAME` moves while `SIM` stops, investigate simulation scheduling/focus/state. `DROP NA` cannot distinguish native queue overflow; that requires separate Server-side instrumentation or another observable Server diagnostic.
