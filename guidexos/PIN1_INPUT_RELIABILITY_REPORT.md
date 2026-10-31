# PIN1 — Physical Pac-Man arrow-input stall investigation

**Outcome B — Diagnostic candidate ready; physical cause unresolved.**

The report describes the Native ELF path used by Pac-Man on guideXOS Server. The reported symptom is that Pac-Man stayed near the lower-left junction while ghosts continued moving and the user pressed arrow keys. This is useful evidence of a gameplay/input failure, but it does not identify where the input was lost. The referenced `IMG_2368.mp4` was not present in the attachment directory or Pac-Man checkout; only the user's written description was available, so the video was not inspected.

## Checkout and change record

| Repository | Starting state | Ending state | Changes |
| --- | --- | --- | --- |
| Pac-Man (`D:\dev\pacman`) | `master`, `0e77245912f82571773a200df3209b10a089e370`; pre-existing PIN1 edits and build outputs present | `master`, `73c8ea48e86e211393892cfe9c0d2779ca3eabd5`; PIN1 source/docs committed locally, not pushed | PIN1 source/docs listed below; generated build directories remain untracked |
| Canonical Server (`D:\dev\guideXOSServer`) | `main`, `080928710398ec02f728e573838d76fc0b0bfe49` | Source and HEAD left unchanged | Read-only inspection. Existing unrelated untracked artifacts were left untouched. |
| Isolated Server checkout (`D:\dev\guideXOSServer_INPUT_RELIABILITY`) | `INPUT_RELIABILITY`, `b4a192c6c87cdea9ad4549d4ab5a07d7856d1097` | Source and HEAD left unchanged | Used for isolated Pac-Man package staging; pre-existing and generated output was preserved. Its SIR2 kernel was not used. |

PIN1 was committed locally as `73c8ea48e86e211393892cfe9c0d2779ca3eabd5`; PIN1B's report update is committed separately below. Nothing was pushed. There are no Pac-Man source edits in either Server checkout. The Pac-Man working tree retains untracked `guidexos/build-pin1-tests/`, `guidexos/build-pin1-production/`, and `guidexos/build-pin1-diagnostic/` build directories. Superseded/intermediate package and image artifacts are preserved; for physical testing use only the `final-media` paths in the PIN1B section.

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

## Phase PIN1B — physical-test image

**Packaging result: complete. Boot and runtime validation: pending. The physical input problem remains unresolved; this image does not establish that it is fixed.**

### Image provenance and baseline limits

The exact Server release image previously booted on the user's `AIDA_LPT` could not be identified from the available release manifests or reports. The only exact `AIDA_LPT` mention found in the canonical Server release/audit records concerns conditional Intel I219 physical transmit qualification; it does not name a Pac-Man image. The baseline below is therefore the best documented comparison point, not an exact reproduction of the laptop's earlier image.

The baseline is the frozen `S22R13R5` Server v0.3 PacMan-only candidate, build ID `0eed0ed2-df00-403a-9646-0dffb22be3bb`, profile `ServerV03PacManOnly`. Its ISO is `D:\dev\guideXOSServer\out\release-profile\0eed0ed2-df00-403a-9646-0dffb22be3bb\artifacts\guideXOS-Server-v0.3.0-amd64-pacman-only-candidate.iso`, 90,245,120 bytes, SHA-256 `b6b7b0faeef779a4ac06abb96ad749d2ce906df2e7751c1b9c329dd0a23fc2af`. Its recorded acceptance is guest/QAC evidence from S22R13R5, not physical AIDA_LPT evidence.

The baseline kernel source commit is `ea786e2da4da01a57b1ab00429c8453edc9446ad`; kernel SHA-256 `1bbb1f4ea5f7937fae6b9f6381da3bc8cffcddd2c185b227116fe46e59384fdd`. Its bootloader SHA-256 is `7a42c1c447d12689a0a1fcc2be70183f976a22984c5b4280d7c8e653633cd24b`, ramdisk SHA-256 `27fc2310f78aa38d47a2813f07cbec829dd81cfa4211f90b28e28cb572feb578`, and symbol audit SHA-256 `9f0e95d3ba257f39334bfc1113fc0bffe23bc75f5ce0a9513b33d878337f4991`. The canonical Server checkout was at `main` HEAD `080928710398ec02f728e573838d76fc0b0bfe49`, 15 commits after the candidate's kernel source. The isolated `INPUT_RELIABILITY` checkout was at `b4a192c6c87cdea9ad4549d4ab5a07d7856d1097`, based on that canonical HEAD; its SIR2 change adds five kernel files (439 insertions, 99 deletions) and has staged kernel SHA-256 `2d910f0ee79d01809edb85f9fff68efdd3323c766114ce6ab3830f2f5a928723`. That SIR2 kernel was deliberately excluded. The final image retains the frozen candidate's kernel and bootloader rather than substituting either later Server source tree.

### Final bootable artifacts

Use only files under `E:\guideXOS_PIN1B_Physical_Test_Final\final-media`. Earlier root-level output files and the first-pass directory remain preserved and are superseded.

| Artifact | Exact path | Size | SHA-256 |
| --- | --- | ---: | --- |
| UEFI bootable ISO | `E:\guideXOS_PIN1B_Physical_Test_Final\final-media\guideXOS-Server-v0.3.0-amd64-PIN1B-PacManInputDiagnostic-FINAL.iso` | 134,285,312 bytes | `154a8e2924971d89b9a6c94fafe4e6fefc8f20e4abf84ca26d5a7a17e356ad3e` |
| GPT USB disk image | `E:\guideXOS_PIN1B_Physical_Test_Final\final-media\guideXOS-Server-v0.3.0-amd64-PIN1B-PacManInputDiagnostic-FINAL-USB.img` | 135,283,200 bytes | `69b78f4b357ba934d93b6be82f368b5026866c8be5ed5d3e39bbc492d757ee75` |
| Embedded UEFI FAT32 boot image | `E:\guideXOS_PIN1B_Physical_Test_Final\final-media\guideXOS-Server-v0.3.0-amd64-PIN1B-PacManInputDiagnostic-FINAL-UEFI-BOOT.img` | 134,217,728 bytes | `21e6a2607677f6167d146c3398e0524f996f58c7c7778e7f63b3264b8c8fba6f` |

The release packaging used the Server's `release_esp.py` and `release_iso.py` helpers and the repository's existing PST3 GPT wrapper/UEFI physical boot workflow, with isolated ESP/media staging on E:. Canonical Server source and frozen release artifacts were not modified. The final ISO passed independent UEFI El Torito inspection (platform `0xEF`, no-emulation boot entry); its embedded FAT image hash matches the recorded image hash. FAT32 readback verified all 28 files. The GPT image has an EFI System Partition and passed partition/readback checks. The detailed machine-readable record is `E:\guideXOS_PIN1B_Physical_Test_Final\final-media\provenance.json`; the embedded ESP identity record is `PIN1B-image-identity.txt` (SHA-256 `2e10bd0fa353802ffe78a9c9e405a5000ee100efa94db51e974df906a6b35145`).

### Packages, discovery, and differences

The final ESP preserves the frozen baseline boot files and standard Pac-Man resource assets. Within the baseline ESP, only `Apps\PacMan\app.json` and `Apps\PacMan\bin\amd64\pacman.elf` were replaced. The PIN1 production Pac-Man manifest is 919 bytes with SHA-256 `87299e43781d5c7aa37b99d2f3afe91839e0cf230558ce44d9424fe705e34ade`; its 64,888-byte ELF has SHA-256 `fde40a898f15195dc1e3e4800ef558f28fd3c93043c9b18b4f434f3a193246d5`. The frozen baseline Pac-Man manifest and ELF hashes were `3f3592e6c76053e323f16d48073e98c67d7f5702b8e47f0b507d6bfb3d126449` and `eeb544bbb2e2574eeaed7bb7f0bad61ea24f6945231b7757223a225b30b8e1cc` respectively.

The image adds the separate 11-file `Apps\PacManInputDiagnostic` package: ID `com.guidexos.pacman.input-diagnostic`, display name `Nexgen PacMan Input Diagnostic`, version `0.1.0-diagnostic`, minimum Server version `0.1.0`, Native ELF amd64, ABI `guidexos-c-abi-v1`, entry point `gx_main`. Its 932-byte manifest SHA-256 is `d44704b888741599bf8b1a2cac1df5408e33aba9e49b0673ede67c1265a460f1`; its 91,248-byte `pacman-input-diagnostic.elf` SHA-256 is `6a3f6be71268e51e8c03db036b2c04089f5be7cec3b64a8b1c8007fcd7051704`. The manifest declares nine resource assets, all present in the package. Static Server parser/catalog preflight accepted both compatible manifests and found two distinct package IDs within the kernel's eight-package capacity. Runtime app registration and launch have not been observed because the image was not booted.

Build configuration confirms the ordinary Pac-Man package has diagnostics, input overlay, and performance overlay OFF. The diagnostic package has diagnostics ON and input diagnostic overlay ON, with performance overlay OFF. The overlay is therefore included in the diagnostic ELF, not ordinary Pac-Man. During the initial comparison, run only one Pac-Man instance; close/avoid the ordinary Pac-Man instance before starting `Nexgen PacMan Input Diagnostic` from the application menu.

### USB preparation and physical retest

Use the same raw disk-image writing process documented for PST3/PST4. First verify the selected artifact and copied image SHA-256 against the table above; then write the GPT `.img` to a spare USB device after checking the device identity and capacity. Writing the disk image overwrites that USB device. Do not partition or format it manually. Cancel any host OS prompt to format the imaged USB. Boot with the laptop's one-time UEFI boot menu and select the USB entry; do not change persistent boot order. The ISO is the alternate for the established UEFI optical workflow. This is a live test image, not an installer.

After boot, launch **Nexgen PacMan Input Diagnostic** from the app menu. Run only that one Pac-Man instance for the first comparison. Capture the screen and record:

1. Film the overlay while tapping and holding arrows when Pac-Man stalls at the reported junction.
2. Make sure the recording includes `EV`, last key/action, requested/current direction, `WHY`, `FRAME`, and `SIM`.
3. Try a reversal, then repeat the sequence after death/respawn.
4. Record the other running apps and any focus changes, along with the laptop/image identity and keyboard connection.

Packaging verification is complete; physical boot, runtime catalog registration, diagnostic launch, and keyboard behavior remain unverified. No QEMU launch or QAC admission was performed for PIN1B, and .NET Support retains priority. Neither hosted checks nor packaging establish that the physical input problem is fixed.
