# PST4 Pac-Man responsiveness and control report

## Result

**Outcome C — the Pac-Man changes and regression suites pass, but gameplay
requalification is blocked by the separate guideXOS Server VFS launch path.
Physical play on the HP laptop has not been tested.** The original video is
not available in this workspace as a measurable capture, so no physical input
latency or visible frame rate is claimed.

PST4 fixes one Pac-Man-side input backlog: after the normal timed event poll,
the main loop now drains up to 15 additional queued events without waiting,
for a maximum batch of 16. This lets a queued key-down/key-up pair and rapid
turn sequence reach the existing game input callbacks together, before the
next simulation pass. The cap keeps a continuing event stream from starving
the 10 ms fixed-step simulation. Movement speed, gameplay rules, ghost logic,
and collision semantics did not change.

This is a focused steering improvement, not a complete animation repair. PST3
measurements identified the separate Server presentation call as the dominant
frame cost. PST4 could not gather comparable after-change gameplay timings:
the guest booted, but Server VFS could not open Pac-Man's Native ELF.

## Starting state and environment

- Pac-Man checkout: `D:\dev\pacman`, branch `master`, clean starting worktree.
- Starting HEAD: `8fc2aedd603ddc57e492bdc02c99442bb165109b`.
- No `.phase` marker was present. No branch or worktree operation was used.
- The machine running this task is an HP ProDesk 600 G6 Microtower, Intel
  Core i5-10500, Intel UHD Graphics 630, BIOS `S02 Ver. 02.26.00`, Windows 11
  Pro build `26300`, and a 1920×1200 Windows display. Windows reports an
  `Enhanced (101- or 102-key)` keyboard. This is the development host, not the
  HP laptop in the user's video and not a guideXOS bare-metal boot.
- The QEMU runs used a private x86-64 UEFI guest, two vCPUs, 1.5 GiB RAM,
  WHPX, no network, and `-display none`. Pac-Man's application frame is
  480×640. Those runs do not measure a monitor's scanout or a physical
  keyboard path.
- The copied Server ESP identifies itself as
  `GXOS-LARGE-FILE-PASTE-TRACE-V1`, probe `GXOS-LFPASTE-20260726-02`. Its
  embedded kernel hash (`BEEE561A…`) does not match the copied
  `kernel.elf` hash (`F5AA964D…`), so that marker does not provide consistent
  edition/build provenance. The actual ESP inputs are recorded in the QEMU
  run's `inputs.json`.
- The Native ELF compiler remains `clang++ --target=x86_64-unknown-elf` with
  `-ffreestanding -fno-exceptions -fno-rtti -fno-stack-protector
  -mno-red-zone`; no optimization level is supplied. Broad `-O2` remains
  excluded because prior PST3 builds faulted in the loader/runtime.

The current Server input path observed in source is PS/2: `host_poll_event`
calls `ps2keyboard::get_event`, maps its result to `GX_EVENT_KEY`, and writes a
synchronous serial record for each key event. Pac-Man can measure from its
`poll_event` call through direction handling, accepted turn, and completed
`gx_present_frame` call. It cannot time the physical keyboard/controller
before Server dispatch or prove the pixel reached a display. USB HID keyboard
support is not enabled in the inspected Server Native ELF path. The keyboard
and input-driver path on the HP laptop remain unknown.

## Pac-Man changes

- Added `pacman_drain_event_batch` in `src/pacman_event_batch.h`. It processes
  the already-returned event, then uses zero-timeout polls to drain queued
  events, stopping at the 16-event cap, a host timeout, or a handler stop.
- Refactored the main-loop event handler to preserve close, Escape, focus,
  paint, restart, key-down, and key-up behavior while draining a batch.
- Added development timing counters for `poll_event` duration and batch size.
  The optional overlay is controlled by
  `PACMAN_ENABLE_PERFORMANCE_OVERLAY=ON`, requires
  `PACMAN_ENABLE_DIAGNOSTICS=ON`, and displays integer guest-clock FPS, update
  duration, scene draw duration, the previous present duration, the directional
  input-event count from the preceding roughly one-second window, and the
  pending direction. Both options default off in production.
- Added mock host-queue tests for short taps, down/up ordering, rapid bursts,
  bounded draining, and preserving events for the next pass; added game tests
  for rapid direction changes, released buffered turns, and repeated held
  turns.
- No source change was made in `D:\dev\guideXOSServer`.

The new tests confirm event order and input-state behavior; they do not produce
wall-clock latency measurements. Event batch duration and turn latency for a
live game remain unmeasured in PST4 because the Native ELF did not load.

## Regression and build results

The clean PST3 starting revision passed 1,675 checks across 47 groups. After
PST4, all suites passed 1,690 checks across 49 groups:

| Suite | Groups | Checks |
| --- | ---: | ---: |
| Gameplay | 38 | 1,563 |
| Audio | 6 | 42 |
| Endurance | 5 | 85 |
| **Total** | **49** | **1,690** |

The 15 added checks are in the gameplay suite. The 60 simulated-minute
endurance result still reports zero dropped simulation time and a replay
prefix hash of `12471308413738552599`.

Production Native ELF, diagnostics and gameplay test hooks off:

- Size: 64,760 bytes.
- SHA-256: `556E2AB108ED4F3F0CCAEF0B9CD266F0BEFAF9D47D8B4B45C553D5F9BFFD662C`.
- Build/package: `guidexos/artifacts/pst3-baremetal/PST4-build-20261026/`.

Development overlay Native ELF, diagnostics and overlay on:

- Size: 90,800 bytes.
- SHA-256: `1AF7997E4BEE14E2B35737E8A78CFEFE93E898F030E167A8CA0063A1FD536061`.
- Build/package: `guidexos/artifacts/pst4/overlay-build-20261026/`.

## QEMU results and input latency

The existing soak runner built the diagnostic package, the production package,
and all three regression suites. The first run
(`20261026-232342-286-33ae8cf17b`) failed before boot because its unique QMP
endpoint never became available; QEMU stdout, stderr, debug, and serial logs
were empty. The runner stopped only its verified run-owned QEMU process.

The retry (`20261026-232817-129-17ff9c9b3c`) reached the guideXOS kernel main
loop and captured a desktop screenshot. On Pac-Man launch, the guest logged
that `/Apps/PacMan/app.json` had been discovered, then reported:

```text
[VFS] ERROR: No mount point for path: /Apps/PacMan/bin/amd64/pacman.elf
[NATIVE-ELF] runtime=... app=Nexgen PacMan load FAIL=elf-header-read
```

The ELF existed at that path in the run-owned ESP copy (89,096 bytes, the
diagnostic build). The guest had earlier logged a FAT32 mount at `/`, and it
had just read the Pac-Man manifest. The executable load failed in Server's
`vfs::open` / `find_mount_for_path` path before Pac-Man reached `gx_main`.
There were zero gameplay seconds, inputs, frames, turn samples, or ghost
observations. The run result was `QEMU_PARTIAL`; it is not a Pac-Man runtime
pass or a measured zero-FPS result. The Server source tree and its ESP were not
modified.

After routing every drained nonblocking poll through the timing wrapper, the
final-source retry (`20261026-233802-521-f977402384`) rebuilt diagnostic and
production packages and again passed all three regression suites. UEFI boot
reached the kernel main loop and captured the desktop. Pac-Man failed to
render its initial frame because the serial log again records
`No mount point for path: /Apps/PacMan/bin/amd64/pacman.elf`, followed by
`load FAIL=elf-header-read`. The run summary is `QEMU_PARTIAL`,
`setup-failed`, with zero gameplay seconds, key events, input attempts, or
frames. Logs and captures are in
`%LOCALAPPDATA%\PacManHostedSoak\20261026-233802-521-f977402384\`; the raw
serial log and `run-summary.json` are retained there. This confirms the Server
launch blocker, not Pac-Man responsiveness.

PST3 remains the separate last successful QEMU gameplay baseline. It used
display-none WHPX and reported:

| Measure | First five minutes | Final five minutes |
| --- | ---: | ---: |
| Guest present calls per guest-clock second | 15.046 | 17.182 |
| Host-observed frame-call rate | 12.672/s | 14.057/s |
| Scene composition plus present call | 26.071 ms | 23.744 ms |
| Present ABI stage | 25.333 ms | 23.200 ms |
| Request to legal turn | 120.667 ms avg. in first window | 96 ms avg. in final window |
| Legal turn to next present call | 28 ms avg. | 26 ms avg. |
| Dropped simulation time | 0 ms | 0 ms |

The turn metric includes travel to the next legal maze alignment. A completed
present call is not pixel scanout. PST4 after-change FPS, event-to-callback
latency, legal-turn latency, and turn-to-visible-pixel latency are unavailable.

## Root cause and Server proposal

PST3 measured nearly all frame-call time in Server's synchronous presentation
stage. Read-only source inspection still shows the same work in
`kernel/core/native_elf_baremetal.cpp`:

- `NativeWindowOwner::present` releases the previous pixel allocation,
  allocates a new `uint32_t[]`, then copies every frame byte in a scalar loop.
- `host_present_frame` writes synchronous `frame copy begin`, `frame copy
  complete`, and `frame PASS` serial records for each successful presentation
  and calls `pump_desktop` before returning.
- `host_poll_event` pumps the desktop on every poll and fetches at most one
  PS/2 key event per call, logging each key synchronously.

Actionable Server work for its owner:

1. Reproduce the VFS failure by opening the discovered manifest and executable
   from the same app-launch path. Verify the root mount remains visible to
   `find_mount_for_path` after package discovery and when the Native ELF worker
   starts; add a regression for opening
   `/Apps/PacMan/bin/amd64/pacman.elf` at that boundary.
2. Keep a correctly sized retained frame buffer per window and reuse it for
   present calls. Avoid the per-frame `release_pixels`/`new[]` cycle and use a
   verified row-copy routine that preserves frame bounds and guards.
3. Remove or rate-limit success-path serial logging in `host_present_frame`;
   keep sampled timing counters outside the per-frame path. Decouple desktop
   pumping from a synchronous full-frame copy where the app lifecycle allows.
4. Drain queued keyboard events in one bounded kernel poll, or expose a
   lightweight queue-pop path that does not pump the compositor for every
   event. Keep hardware capture and event-queue timing separate from the
   application's callback timing.

PST4 did not attempt to fix these Server-owned paths.

## Physical qualification

No guideXOS bare-metal system was booted and no physical media was written.
The available HP ProDesk was running Windows 11; it is not evidence about the
HP laptop in the video. The exact ISO passed FAT32, UEFI El Torito, and GPT
format verification and was later attached read-only as a QEMU UEFI DVD. That
smoke reached the bootloader and kernel-image load, then stopped during
ramdisk loading before the kernel main loop or desktop. It did not launch
Pac-Man. The PST4R1 report records the run. Use
[PST4_PHYSICAL_TEST.md](PST4_PHYSICAL_TEST.md) for the reproducible build and
non-destructive physical test. Record any hardware run separately from QEMU
and do not combine its frame or input measurements with PST3.

Final-source prepared production media (format-verified; QEMU optical smoke
incomplete; no physical test):

| Artifact | Size | SHA-256 |
| --- | ---: | --- |
| `PST3-GuideXOS-PacMan-UEFI-x64.iso` | 134,285,312 bytes | `294D72513916CCF6A271A5405D8296DC51CE9D0838EAC10E5A9C5DF56A40864E` |
| `PST3-GuideXOS-PacMan-UEFI-x64.img` | 135,283,200 bytes | `D6E31C7908456BDB39F02701DE1FCF3FAE4AEC6B7643506B8C8CD80B4B2E4913` |
| `PST3-GuideXOS-PacMan-UEFI-BOOT.img` | 134,217,728 bytes | `9EE3487BE3A2851899FBB737567CF80912FF83C57F79891864B2EEE1B5D28BEC` |

Artifact directory:
`guidexos/artifacts/pst3-baremetal/PST4-GuideXOS-PacMan-UEFI-x64-final-20261026/`.
