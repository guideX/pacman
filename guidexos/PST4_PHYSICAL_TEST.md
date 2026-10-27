# PST4 physical gameplay test

## Current status

No physical guideXOS gameplay run was available for this repair. The task host
is an HP ProDesk 600 G6 Microtower running Windows 11, not the HP laptop shown
in the user's video. The prepared image passed FAT32, UEFI El Torito, and GPT
format checks. On 2026-10-27 the exact ISO was attached read-only as a QEMU
UEFI DVD. Firmware selected the optical boot entry and the bootloader started,
loaded the kernel image, and began ramdisk loading; serial output stopped at
the 67,108,864-byte ramdisk-size message, before the kernel main loop, desktop,
or Pac-Man. This is an incomplete QEMU boot smoke, not a gameplay or physical
qualification pass. The separate current-ESP QEMU run reaches the desktop but
still fails at the Server VFS executable-open boundary. Treat launch as
unresolved until Pac-Man starts through normal discovery.

The exact-ISO smoke evidence is in
C:\Users\guideX\AppData\Local\PacManHostedSoak\20261027-014200-iso-cdrom-retry\logs\
(QEMU command line, raw serial, debug, and stderr logs). The ISO was read-only;
the run did not write a guest disk image or host physical media.

The prepared production image is:

`D:\dev\pacman\guidexos\artifacts\pst3-baremetal\PST4-GuideXOS-PacMan-UEFI-x64-final-20261026\PST3-GuideXOS-PacMan-UEFI-x64.iso`

SHA-256: `294D72513916CCF6A271A5405D8296DC51CE9D0838EAC10E5A9C5DF56A40864E`.
This image packages the Pac-Man ELF with SHA-256
`556E2AB108ED4F3F0CCAEF0B9CD266F0BEFAF9D47D8B4B45C553D5F9BFFD662C`.
Its production build has diagnostics and test hooks disabled. The package
uses the existing guideXOS Server ESP, whose build provenance is inconsistent
as described in `PST4_RESPONSIVENESS_REPORT.md` and
`PST4R1_RECOVERY_REPORT.md`. The final-source QEMU run booted the desktop but
Pac-Man failed before its initial frame because Server VFS could not open the
ELF; physical launch is therefore an unverified check.

## Rebuild to a fresh artifact directory

Run these commands in PowerShell. Choose new unique values for `$RunId` and
`$ArtifactName` if the example directories already exist. The packaging
script refuses to overwrite an existing artifact directory. It reads the
Server ESP and release helpers but writes all build and image outputs under
the Pac-Man repository's ignored artifact tree.

```powershell
$RepoRoot = 'D:\dev\pacman'
$ServerRoot = 'D:\dev\guideXOSServer'
$RunId = '20261026-physical-repro-01'
$BuildRoot = Join-Path $RepoRoot "guidexos\artifacts\pst4\$RunId\build-production"
$PackageRoot = Join-Path $RepoRoot "guidexos\artifacts\pst4\$RunId\packages"
$NativeRoot = Join-Path $RepoRoot "guidexos\artifacts\pst4\$RunId\native-production"
$ArtifactName = "PST4-GuideXOS-PacMan-UEFI-x64-$RunId"

cmake -S (Join-Path $RepoRoot 'guidexos') -B $BuildRoot -G Ninja `
  "-DGUIDEXOS_SERVER_ROOT:PATH=$ServerRoot" `
  "-DGUIDEXOS_PACKAGE_ROOT:PATH=$PackageRoot" `
  "-DGUIDEXOS_LOCAL_BIN_DIR:PATH=$NativeRoot" `
  -DPACMAN_ENABLE_DIAGNOSTICS:BOOL=OFF `
  -DPACMAN_ENABLE_PERFORMANCE_OVERLAY:BOOL=OFF
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }

cmake --build $BuildRoot --target pacman-native
if ($LASTEXITCODE -ne 0) { throw 'Pac-Man Native ELF build failed' }

powershell.exe -NoProfile -ExecutionPolicy Bypass `
  -File (Join-Path $RepoRoot 'guidexos\tools\prepare_pst3_baremetal.ps1') `
  -ServerRoot $ServerRoot `
  -ProductionPackagePath (Join-Path $PackageRoot 'PacMan') `
  -ArtifactName $ArtifactName
if ($LASTEXITCODE -ne 0) { throw 'UEFI image packaging failed' }
```

The resulting ISO is under
`guidexos\artifacts\pst3-baremetal\$ArtifactName\`. Use the generated
`provenance.json` and `iso-verification.json`, and record the ISO SHA-256:

```powershell
$Image = Join-Path $RepoRoot "guidexos\artifacts\pst3-baremetal\$ArtifactName\PST3-GuideXOS-PacMan-UEFI-x64.iso"
Get-FileHash -LiteralPath $Image -Algorithm SHA256
Get-Content (Join-Path (Split-Path $Image) 'provenance.json') -Raw
Get-Content (Join-Path (Split-Path $Image) 'iso-verification.json') -Raw
```

The helper uses the historic PST3 filename prefix internally. The artifact
directory and provenance identify this as the PST4 build. Format verification
does not establish that this guideXOS Server build will launch Pac-Man; the
QEMU VFS failure remains an open qualification blocker. PST4R1 attached the
exact ISO read-only as a UEFI DVD in QEMU: the firmware selected the disc and
the bootloader loaded the kernel image, but serial output stopped during
ramdisk loading before the desktop. The run record and limits are in
`PST4R1_RECOVERY_REPORT.md`.

## Non-destructive boot

1. Verify the image hash and retain the full artifact directory. Prefer UEFI
   optical media. If using a USB device, write the GPT `.img` only to a spare
   device whose identity and capacity you have checked. Imaging a device
   overwrites it; back up anything needed first.
2. Use the firmware's one-time boot menu and select the UEFI optical or USB
   entry. Do not change persistent boot order. On the ProDesk, use the firmware
   one-time boot menu; key labels vary by model and firmware.
3. This is a live gameplay qualification. Do not start an installer, partition
   editor, format utility, or storage manager. Cancel any host prompt asking to
   format the test USB.
4. If firmware rejects the unsigned bootloader because Secure Boot is enabled,
   record the setting and follow the machine owner's firmware process. Restore
   the original setting after testing.
5. Record the computer make/model, CPU, graphics adapter, firmware and Secure
   Boot state, physical keyboard connection/port, display connection and
   resolution, and audio output. Record whether the bootloader, kernel,
   desktop, application discovery, and Pac-Man launch each succeed. Photograph
   visible error messages.
6. Launch **Nexgen PacMan** from the guideXOS application menu. Preserve a
   short video of active play and the original files; do not edit the video
   before archiving it. The default game window is 480×640.

Stop and record the exact error if the app is discovered but fails to launch.
The expected Native ELF path in the package is
`/Apps/PacMan/bin/amd64/pacman.elf`. Do not interpret a visible desktop or
app-menu entry as successful gameplay.

## Gameplay and observations

Play for at least 15 minutes after the game becomes active; 30 minutes is
preferred. At startup and around 5, 10, 15, and 30 minutes, repeat the same
sequence and record local wall-clock time:

1. Press and release Up, Right, Down, and Left separately. Note whether each
   request turns Pac-Man at the next legal maze alignment.
2. Tap a direction before an intersection and note the time of the tap and
   the first visible direction change. Separate the legal wait for an
   intersection from a dropped or delayed request.
3. Hold a direction through several corners, then release it in a corridor.
   Check whether movement continues only as allowed by the maze/game state.
4. Rapidly alternate two directions, then tap three or four directions in a
   burst. Check for a missed tap, turn the character did not reach, stale held
   input, or repeated turn.
5. Exercise turns after tunnel travel. Observe all four ghosts during chase,
   scatter, frightened, eaten/returning, death/respawn, and restart states as
   they occur. Note visible stalls and whether behavior worsens over time.
6. If practical, complete a maze and record the level transition.

This production image has the development overlay, diagnostics, and automated
test hooks disabled. It does not report instrumented FPS or key-event timing.
Use video timestamps for observational comparisons and label them as such.
Do not infer physical keyboard capture-to-dispatch latency or display scanout
from Pac-Man's own timing. A visible frame cadence estimate from video is also
not the same measurement as an instrumented presentation rate.

## Evidence to retain

- Exact image filename, SHA-256, `provenance.json`, and verification reports.
- Test date and local timezone; computer model, CPU, memory, graphics, BIOS,
  relevant firmware settings, keyboard type/port, display and resolution, and
  audio device.
- Whether UEFI, kernel, display, desktop, app discovery, and game launch
  succeeded; preserve visible failure text and photographs.
- Total active play time and the 5/10/15/30-minute observations; input
  sequence results, legal-turn waits, missed/repeated/stale input, ghost
  states, restarts, progression, and any stalls or deterioration.
- Original unedited photos/video and raw serial capture if available. Hash
  retained files when practical. Keep human-observed timing separate from
  instrumented values.

Compare these observations to the separate PST3 QEMU baseline in
`PST4_RESPONSIVENESS_REPORT.md`. Do not combine them into one FPS or latency
average. Physical acceptance is pending until a target machine launches the
game and demonstrates responsive control and stable gameplay for at least 15
minutes.
