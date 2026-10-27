# PST4R1 — Pac-Man launch recovery and live qualification

## Outcome

**Outcome C — blocked by the current guideXOS Server VFS / Native ELF launch
path.** Pac-Man's package and discovery path are valid, but the current
Server guest reports no matching mount when the Native ELF loader opens the
discovered executable. No Pac-Man code or frame runs on the current Server
candidate. See [PST4R1_SERVER_VFS_DEFECT_REPORT.md](PST4R1_SERVER_VFS_DEFECT_REPORT.md).

The current Pac-Man revision completed a 15-minute QEMU comparison on the
preserved PST3 Server boot pair. That confirms the game's live path and
responsiveness on that older pair; it does not repair or qualify the current
Server image. The exact production ISO was booted read-only as a UEFI DVD in
QEMU. Firmware selected it and the bootloader started, but serial output
stopped in ramdisk loading before kernel entry, the desktop, or Pac-Man.

## Scope and repository state

- Pac-Man repository: D:\dev\pacman, branch master.
- Starting HEAD: 5f3d07bd5a14f9d951876bd7feb487a74c6faae3; the initial
  worktree was clean and master was one commit ahead of origin/master.
- Starting .phase markers: absent at the Pac-Man root and the guidexos
  project root. No branch or worktree operation was used.
- Server workspace was inspected read-only: D:\dev\guideXOSServer, branch
  main, HEAD 080928710398ec02f728e573838d76fc0b0bfe49. No Server file or
  Git state was changed.
- No production Pac-Man source or runner changes were needed. Changes in this
  repository are this report, the Server defect report, and documentation
  updates to the existing PST4 responsiveness and physical-test documents.
- QEMU instances were started only by this task's isolated runs and exited
  through QMP. No physical storage device was written.
- The report/documentation commit is local; its SHA is included in the task
  completion summary.

## Launch-pipeline findings

| Stage | Evidence | Result |
| --- | --- | --- |
| Pac-Man build | Current source built both a diagnostic gameplay ELF and a separate production ELF. The production build has diagnostics, performance overlay, and test hooks disabled. | Both builds succeeded. |
| Package and manifest | Manifest is 919 bytes, SHA-256 87299E43781D5C7AA37B99D2F3AFE91839E0CF230558CE44D9424FE705E34ADE. It names bin/amd64/pacman.elf, entry gx_main, ABI guidexos-c-abi-v1. | Correct application path and manifest. |
| Package staging | Current Server run-private ESP contains /Apps/PacMan/bin/amd64/pacman.elf, a 89,208-byte diagnostic ELF, SHA-256 5A3FA2BCB7B6736F7A2F7087E93ECEDF84E2FED652F61D2F9CF5A27ECF628433. All listed level, sprite, and audio resources were staged and hashed by the runner. | Executable was present at the exact requested path. |
| Production package | Production ELF is 64,760 bytes, SHA-256 556E2AB108ED4F3F0CCAEF0B9CD266F0BEFAF9D47D8B4B45C553D5F9BFFD662C. ISO provenance and FAT32 verification show it at Apps/PacMan/bin/amd64/pacman.elf. | Production package is present and verified; this exact release ELF did not reach a guest loader during the current-image run. |
| UEFI boot and filesystem discovery | The current-ESP QEMU run reaches the guideXOS desktop. Serial records FAT32 mounted at /, followed by successful DeveloperStudio and Pac-Man manifest reads. | UEFI and filesystem discovery succeeded on the current ESP. |
| Application discovery and launch | F12 dispatches Nexgen PacMan through the normal NativeElfApp discovery path. The guest logs the expected package-relative manifest path before attempting the executable. | Normal application discovery works. |
| Executable open | On launch the guest logs: No mount point for path: /Apps/PacMan/bin/amd64/pacman.elf, followed by load FAIL=elf-header-read. | Failure is at VFS mount resolution during executable open. |
| Loader/content validation | Read-only Server source traces load_image → read_file_exact → read_at → vfs::open → find_mount_for_path. vfs::open returns when the lookup is null. | The failure occurs before FAT directory lookup for the executable, file-content read, and ELF-header validation. |

The error is not evidence of a missing or incorrectly capitalized Pac-Man
file, malformed manifest, unreadable FAT entry, invalid ELF header, or failed
initial filesystem discovery. The earlier root mount and manifest reads
establish those preceding stages. At the executable-open call there is no
matching active mount. The remaining Server-side question is why that mount
is absent from that lookup context: for example, whether the registry changed
or the Native ELF launch worker sees different mount state. The reproduction
identifies the failure point but cannot distinguish those internal causes
without Server instrumentation.

The current Server ESP's build identity is internally inconsistent. Its
marker claims kernel SHA-256
BEEE561AB105AE274ED02F683618A06A76B598584672022D80AEC6A0198C6823, but the
actual kernel copied into QEMU is SHA-256
F5AA964DA871DEAD7259D766DBAA4F67BE5485AF9DF3AFCD7812FE559ECA9AEF.
Current actual boot inputs were:

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| EFI/BOOT/BOOTX64.EFI | 56,832 | F93DDAA55AD52CA719EA8B925CC7CDA3FFB2251C57DB8B757B0A92DD6FB15AC8 |
| kernel.elf | 2,771,240 | F5AA964DA871DEAD7259D766DBAA4F67BE5485AF9DF3AFCD7812FE559ECA9AEF |
| ramdisk.img | 67,108,864 | 5C9B3C5302E72F845448688A4C57DA91FD95F111946F5FCA4C30E452449555FD |
| UEFI code | 3,653,632 | 33090CC07675BAA5190D9F1E84BF5176B33BCBFA9BACAC522961150CDB6DBB2A |

The inspected current Server source contains S22R11 discovery tracing, but
the current-image run did not emit those trace records. Along with the stale
identity marker, this prevents certifying which source revision produced the
tested kernel. The artifacts are identified by their measured hashes; the
Server source-to-binary provenance remains unresolved.

## PST3 comparison and controlled reproduction

The preserved successful PST3 run used this Server boot pair:

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| EFI/BOOT/BOOTX64.EFI | 56,832 | E2FDB6AD78E0416AF250BEBBC6541640E3CCDC7DD9A14453C08143B7F4DA48AA |
| kernel.elf | 2,677,184 | 1C0FA4325B1DA9D8220F08E16E404B70C6D8F6CA414ACD1E053D53747388D086 |
| ramdisk.img | 67,108,864 | 5C9B3C5302E72F845448688A4C57DA91FD95F111946F5FCA4C30E452449555FD |
| UEFI code | 3,653,632 | 33090CC07675BAA5190D9F1E84BF5176B33BCBFA9BACAC522961150CDB6DBB2A |

The current Pac-Man source and current diagnostic gameplay package were run
against a private copy of that preserved pair, with the same normal F12
application discovery and no test hooks. QEMU 11.0 used WHPX, x86-64 UEFI,
two vCPUs, 1,536 MiB, a private FAT directory backend, no network, and a
read-only firmware-code copy. The run completed with QEMU_PASS.

- Runner summary: C:\Users\guideX\AppData\Local\PacManHostedSoak\20261027-012000-267-fe118bfc31\run-summary.json
- Serial, input, health, ghost, and validation evidence: C:\Users\guideX\AppData\Local\PacManHostedSoak\20261027-012000-267-fe118bfc31\logs\
- Start and final gameplay captures: C:\Users\guideX\AppData\Local\PacManHostedSoak\20261027-012000-267-fe118bfc31\screenshots\game-start.png and C:\Users\guideX\AppData\Local\PacManHostedSoak\20261027-012000-267-fe118bfc31\screenshots\gameplay-15min-final.png
- The copied PST3 reference fixture was moved out of the checkout after the run and retained at C:\Users\guideX\AppData\Local\PacManHostedSoak\pst4r1-private\pst3-reference-server\.

The corresponding current-Server test was run as
20261027-011609-448-c3a92ba24f. It booted to the desktop, failed on the
same VFS error at F12 launch, and recorded zero gameplay seconds, input
events, or gameplay frames. Both runs built Pac-Man and executed all three
regression suites.

This comparison narrows the reproducible difference to the tested Server
boot-pair/configuration: the current Pac-Man source launches on the recorded
PST3 boot pair and fails on the current ESP. Both the bootloader and kernel
changed, so the runs do not isolate one Server binary as the cause. They do
rule out the Pac-Man package path or current game source as a sufficient
explanation for the current no-mount error.

## Live gameplay and responsiveness

The comparison run recorded 900.452 seconds of health-sampled active gameplay;
the runner summary records 901.162 wall-clock gameplay seconds against the
900-second minimum. Its automated QMP steering route used variable 180–280 ms
direction taps, 200–370 ms gaps, short four-turn bursts, two 1.5-second
corridor sweeps, and automatic Space restarts. It was an active, non-periodic
interactive route, not a human-operated physical-keyboard test.

- 863 directional input attempts and 863 observed events; zero delivery
  failures.
- 339 legal buffered turns, 78 deaths, 26 Game Over transitions and restarts,
  four power pills, 16 frightened-state transitions, and 15 tunnel wraps.
- All four ghosts showed recent progress when movement was expected; zero
  possible-stall faults and zero dropped simulation time. Transient simulation
  backlog peaked at 960 ms and was zero in the final sample.
- Host input-start to guest serial-log observation was 486.129 ms average,
  649.719 ms p95, and 1,186.261 ms p99. This is an upper bound including QMP,
  guest dispatch/logging, and host log observation, not a physical input
  latency.
- Guest request-to-legal-turn was 170 ms average and 1,550 ms maximum over
  accepted pending requests. Legal intersection travel is included. Latest
  one-minute window: 147 ms average, 670 ms maximum.

The guest frame metrics are presentation-call instrumentation, not display
refresh or physical scanout. PST3 first/final five-minute values below come
from its preserved successful QEMU run. PST4R1 values use the current Pac-Man
source on the PST3 Server pair:

| Measure | PST3 first / final five minutes | PST4R1 comparison first / final five minutes |
| --- | ---: | ---: |
| Guest presentation calls per guest-clock second | 15.046 / 17.182 | 12.517 / 13.444 |
| Host-observed frame calls per second | 12.672 / 14.057 | 12.477 / 13.054 |
| Guest elapsed clock over host wall-time span | 80.430% / 81.798% | 99.253% / 97.126% |
| Composition plus present call | 26.071 / 23.744 ms | 30.756 / 29.915 ms |
| Present stage | 25.333 / 23.200 ms | 29.500 / 28.600 ms |
| Guest-clock call-start interval average | 66.333 / 57.800 ms | 79.500 / 73.800 ms |
| Call interval p95 / p99 | 160 / 500; 102 / 490 ms | 252.5 / 502.5; 168 / 498 ms |
| Request to legal turn, window average | 120.667 / 96 ms | 188.250 / 159 ms |
| Legal turn to next present call | 28 / 26 ms | 35.500 / 34 ms |
| Dropped simulation time | 0 / 0 ms | 0 / 0 ms |

The comparison's final-five-minute guest-call average improved slightly over
its first-five-minute value, but remained below both PST3 values. Composition
and presentation costs were higher than PST3. Input schedule and run details
differ, so the turn averages are directional context rather than a controlled
PST3/PST4 input-latency experiment. The live diagnostic reported event-batch
sizes averaging one per first-minute window and at most three; later windows
averaged and peaked at one. The 16-event cap was therefore not exercised by
this route. Automated queue-burst regression covers the cap and event order.
There was no live simulation starvation, but these runs do not establish a
measured live benefit from batching. The original choppiness is not considered
resolved.

QEMU CPU averaged 39.301% of two vCPUs in the first five minutes and 48.635%
in the final five. Working set was 1,598.4/1,598.6 MiB and private bytes
1,632.74/1,632.70 MiB. These QEMU process totals include the preallocated
1.5-GiB guest and are not Pac-Man heap measurements.

## Regression and build gates

The regression suites passed on both run attempts; the current-image QEMU
launch itself remained blocked:

| Suite | Groups | Checks |
| --- | ---: | ---: |
| Gameplay | 38 | 1,563 |
| Audio | 6 | 42 |
| Endurance | 5 | 85 |
| **Total** | **49** | **1,690** |

The 10 ms fixed timestep and gameplay rules were not changed. The production
Native ELF build succeeded with diagnostics, performance overlay, and gameplay
test hooks disabled: 64,760 bytes, SHA-256
556E2AB108ED4F3F0CCAEF0B9CD266F0BEFAF9D47D8B4B45C553D5F9BFFD662C.
The live comparison used the 89,208-byte diagnostic ELF with diagnostics on
and all test hooks off, SHA-256
5A3FA2BCB7B6736F7A2F7087E93ECEDF84E2FED652F61D2F9CF5A27ECF628433.
The production ELF was packaged and verified, but neither it nor the
diagnostic ELF launched on the current Server candidate because the current
VFS failure precedes ELF-header reading. The diagnostic ELF did run through
normal application discovery on the PST3 comparison pair.

## ISO and physical qualification status

The existing candidate was not rebuilt because its verified Pac-Man production
package already matches the current production ELF. Artifacts are under
D:\dev\pacman\guidexos\artifacts\pst3-baremetal\PST4-GuideXOS-PacMan-UEFI-x64-final-20261026\.

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| UEFI El Torito ISO | 134,285,312 | 294D72513916CCF6A271A5405D8296DC51CE9D0838EAC10E5A9C5DF56A40864E |
| FAT32 UEFI boot image | 134,217,728 | 9EE3487BE3A2851899FBB737567CF80912FF83C57F79891864B2EEE1B5D28BEC |
| GPT disk image | 135,283,200 | D6E31C7908456BDB39F02701DE1FCF3FAE4AEC6B7643506B8C8CD80B4B2E4913 |

Format verification confirms UEFI El Torito platform 0xEF, no-emulation boot
image at LBA 32, and the expected 18-file FAT32 image. The QEMU optical smoke
used the exact ISO hash above as a read-only CD-ROM, the same read-only UEFI
code, WHPX, two vCPUs, 1,536 MiB, no network, display disabled, and a private
QMP endpoint. Firmware selected UEFI QEMU DVD-ROM; the loader read the boot
image and loaded kernel segments, then serial stopped after
Ramdisk size: 67108864 bytes. It did not print a ramdisk loaded address, enter
the kernel, reach the desktop, or launch Pac-Man. This optical smoke is
incomplete and does not override the separate direct-ESP VFS reproduction.

- QEMU command and serial/debug logs:
  C:\Users\guideX\AppData\Local\PacManHostedSoak\20261027-014200-iso-cdrom-retry\logs\
- Initial firmware attempt and checksum:
  C:\Users\guideX\AppData\Local\PacManHostedSoak\20261027-013739-iso-boot-smoke\
- No physical machine was booted, no USB imaging was done, and no physical
  launch, keyboard, frame-rate, audio, or display-scanout result is claimed.
  The updated non-destructive runbook remains
  [PST4_PHYSICAL_TEST.md](PST4_PHYSICAL_TEST.md).

## Remaining Server action

The Server owner should rebuild the ESP cleanly and make the identity marker
hashes match the exact bootloader, kernel, and ramdisk copied into the test
image. At the normal Native ELF launch boundary, record the active mount table
and evaluate get_mount("/") and
get_mount("/Apps/PacMan/bin/amd64/pacman.elf") in the same task/context that
calls load_image. Then open the discovered manifest and executable
consecutively with vfs::open, and add a regression that covers the package's
executable open after normal /Apps discovery. The full isolated reproduction,
expected/actual behavior, and ownership boundary are in the Server defect
report. Until that Server issue is resolved and the current image launches
Pac-Man for 15 minutes, PST4R1 remains blocked.

## Evidence indexes

- Current Server failure:
  C:\Users\guideX\AppData\Local\PacManHostedSoak\20261027-011609-448-c3a92ba24f\
- PST3 Server-pair live comparison:
  C:\Users\guideX\AppData\Local\PacManHostedSoak\20261027-012000-267-fe118bfc31\
- ISO optical smoke:
  C:\Users\guideX\AppData\Local\PacManHostedSoak\20261027-014200-iso-cdrom-retry\
- ISO provenance and format-verification reports are in the candidate artifact
  directory listed above.
