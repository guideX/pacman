# PST4R1 Server defect report: Native ELF open loses VFS mount resolution

## Status

**Blocked in the guideXOS Server VFS / Native ELF launch boundary.** The
current Pac-Man source builds and packages normally. The guest discovers the
application and reads its manifest, then the Native ELF loader cannot resolve
the executable path to any active VFS mount. No Pac-Man gameplay code runs.

This report describes the Server behavior from a Pac-Man-owned reproduction.
No Server source, ESP, or build artifact was modified by the reproduction.

## Reproduction environment

- Pac-Man repository: `D:\dev\pacman`, branch `master`, HEAD
  `5f3d07bd5a14f9d951876bd7feb487a74c6faae3`.
- Current Server workspace inspected read-only: `D:\dev\guideXOSServer`,
  branch `main`, HEAD `080928710398ec02f728e573838d76fc0b0bfe49`.
- QEMU run: `20261027-011609-448-c3a92ba24f`, in
  `%LOCALAPPDATA%\PacManHostedSoak\20261027-011609-448-c3a92ba24f\`.
- QEMU: 11.0.0, WHPX, x86-64 UEFI, two vCPUs, 1,536 MiB RAM, no network,
  display disabled. UEFI code was a run-private read-only copy. The ESP was a
  run-private copy exposed through QEMU's writable FAT directory backend.
- Current Server ESP inputs recorded by the runner:
  - `EFI/BOOT/BOOTX64.EFI`: 56,832 bytes,
    `F93DDAA55AD52CA719EA8B925CC7CDA3FFB2251C57DB8B757B0A92DD6FB15AC8`.
  - `kernel.elf`: 2,771,240 bytes,
    `F5AA964DA871DEAD7259D766DBAA4F67BE5485AF9DF3AFCD7812FE559ECA9AEF`.
  - `ramdisk.img`: 67,108,864 bytes,
    `5C9B3C5302E72F845448688A4C57DA91FD95F111946F5FCA4C30E452449555FD`.
  - UEFI code: 3,653,632 bytes,
    `33090CC07675BAA5190D9F1E84BF5176B33BCBFA9BACAC522961150CDB6DBB2A`.

The ESP's `build-identity.txt` is stale relative to the actual kernel file: it
claims kernel SHA-256 `BEEE561AB105AE274ED02F683618A06A76B598584672022D80AEC6A0198C6823`,
while the exact kernel copied to QEMU hashes to `F5AA964D…`. Therefore the
artifact hashes above identify the tested inputs, but the marker cannot
identify which Server source revision produced that kernel.

## Pac-Man package evidence

The current-revision runner configured a normal gameplay ELF with diagnostics
enabled and all test hooks disabled, plus a separate production build with
diagnostics and hooks disabled.

- Manifest staged at `/Apps/PacMan/app.json`: 919 bytes,
  SHA-256 `87299E43781D5C7AA37B99D2F3AFE91839E0CF230558CE44D9424FE705E34ADE`.
- Discovered manifest entry: `bin/amd64/pacman.elf`, entry point `gx_main`,
  ABI `guidexos-c-abi-v1`.
- The run-private ESP contains that executable at the exact resolved guest
  path `/Apps/PacMan/bin/amd64/pacman.elf`: 89,208 bytes, SHA-256
  `5A3FA2BCB7B6736F7A2F7087E93ECEDF84E2FED652F61D2F9CF5A27ECF628433`.
- The separately built release-mode production ELF is 64,760 bytes, SHA-256
  `556E2AB108ED4F3F0CCAEF0B9CD266F0BEFAF9D47D8B4B45C553D5F9BFFD662C`.
- The packaged level and sprite resources and all seven audio resources were
  present in the staged package and recorded with size and SHA-256 in the
  run's validation log.

The diagnostic ELF was used for the serial-instrumented QEMU run; the
production ELF itself did not reach the Server loader. Both packages use the
same manifest and executable path.

## Actual and expected behavior

The serial log shows FAT32 mounted at `/`, followed by package reads for
`/Apps/DeveloperStudio/app.json` and `/Apps/PacMan/app.json`. Native ELF
discovery then reports Pac-Man with the expected relative executable path.
The normal desktop shortcut is triggered with F12 and dispatches
`Nexgen PacMan` through `NativeElfApp` discovery.

At launch, the guest reports:

```text
[NATIVE-ELF] runtime=0000000000000001 app=Nexgen PacMan launch begin path=package-relative runtime=native-elf abi=guidexos-c-abi-v1
[VFS] ERROR: No mount point for path: /Apps/PacMan/bin/amd64/pacman.elf
[NATIVE-ELF] runtime=0000000000000001 app=Nexgen PacMan load FAIL=elf-header-read
```

Expected: the root FAT32 mount remains registered and visible to the Native
ELF loader, so the package-relative path resolves to the already-discovered
file and the loader can read its ELF header.

Actual: the VFS open for that path has no matching active mount. In the
read-only Server source, `kernel/core/native_elf_baremetal.cpp::load_image`
calls `read_file_exact` → `read_at` → `vfs::open`; `vfs::open` calls
`find_mount_for_path` and returns immediately when it gets null. The reported
error therefore occurs before FAT directory lookup, file-content reading, or
ELF-header validation.

This is distinct from a missing executable in a mounted filesystem, an
unreadable FAT file, a malformed manifest, or invalid ELF bytes. Those failure
stages are not reached. The manifest's earlier successful read also shows
that mount timing was sufficient for package discovery; the defect is at the
later executable-open boundary or in the state/context presented there.

## Reproduction steps

From PowerShell on the development host:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File D:\dev\pacman\guidexos\tools\pacman_hosted_soak.ps1 `
  -DurationMinutes 15 `
  -ServerRoot D:\dev\guideXOSServer
```

The runner copies Server boot files and firmware to a unique directory under
`%LOCALAPPDATA%\PacManHostedSoak`, replaces only the copied
`ESP\Apps\PacMan` package with the current diagnostic gameplay package, boots
the copy under an owned QEMU PID, waits for the kernel desktop, and triggers
the normal F12 Pac-Man shortcut. The reproduction stopped after the initial
launch failed; measured Pac-Man gameplay time was zero.

Current reproduction evidence:

- Serial log:
  `%LOCALAPPDATA%\PacManHostedSoak\20261027-011609-448-c3a92ba24f\logs\qemu-serial.log`
- Runner validation and stage hashes:
  `%LOCALAPPDATA%\PacManHostedSoak\20261027-011609-448-c3a92ba24f\logs\validation.log`
- Run inputs and Server/QEMU hashes:
  `%LOCALAPPDATA%\PacManHostedSoak\20261027-011609-448-c3a92ba24f\inputs.json`
- Guest desktop capture:
  `%LOCALAPPDATA%\PacManHostedSoak\20261027-011609-448-c3a92ba24f\screenshots\desktop-after-boot.png`

## Server-side investigation requested

Please reproduce with a clean Server build whose identity file hashes match
the bootloader, kernel, and ramdisk that are placed in the ESP. At the
Native ELF launch boundary, record the active VFS mount table and evaluate
`get_mount("/")` and `get_mount("/Apps/PacMan/bin/amd64/pacman.elf")` in the
same task/context that calls `load_image`. Then open the discovered manifest
and executable consecutively through `vfs::open` before starting the worker.
Determine whether the root mount is unregistered, not shared with the launch
context, or otherwise absent from `find_mount_for_path` at that call.

The regression should cover opening the discovered package's executable path
through the normal Native ELF launch path after `/Apps` discovery. Do not
bypass VFS with a direct ESP or block-device read; that would avoid the
production discovery path and would not fix this defect.
