# PACMAN_RECOVERY2 — Runtime and Physical Performance Qualification

## Closeout status

The production source, hosted suites, fresh Server candidate, and bootable media are prepared. Production Pac-Man passed QAC-managed guest launch and rendering on the freshly built Server candidate. The historical VFS launch failure did not recur. Outcome: **A — `PACMAN_RECOVERY2_PHYSICAL_READY`**. Physical performance testing remains the project owner's TODO.

Physical performance testing remains the project owner's TODO. Hosted and guest results do not qualify physical performance.

## Scope

This milestone resumes PACMAN_RECOVERY2 from the PACMAN_RECOVERY2_ENVIRONMENT_BLOCKED checkpoint. It does not repeat RECOVERY1 source archaeology, make speculative gameplay changes, or advance into PACMAN2.

The recovered Pac-Man commit is `50691ed2757c66ac0417dd569b7ade15841a78d5` on `master`. The RECOVERY1 report remains tracked at [docs/PACMAN_RECOVERY1.md](PACMAN_RECOVERY1.md); it was preserved and this report links back to its specific Server VFS reproduction request.

## PACMAN_RECOVERY2R1 synchronization recovery

### Git transport

The configured SSH executable was the same OpenSSH binary selected by `Get-Command ssh`. SSH configuration pinned `~/.ssh/github_leon2` with `IdentitiesOnly`; the private identity file was present but OpenSSH could not load it as a valid key, and its public-key companion was absent. The SSH agent service was running with an identity, but the pinned identity-only configuration prevented that identity from authenticating. No private key or credential contents were copied into this report.

Existing Git Credential Manager HTTPS authentication for the owner's GitHub account succeeded. A temporary HTTPS fetch/read was used without changing either repository's configured remote URL or global authentication configuration. No replacement credentials were generated.

### Server ancestry and safe checkout

At verification, Server `main` at `817e5958b7ddfff81523612cae2c558e86e0e4ce` was a strict ancestor of remote `main` at `0d07384131e7f032b161ac707a8aab6518c421cd`, with zero divergent commits. The fetched local objects contain the three missing commits:

- `8e954d85af2dd3812f158992cf9c3d863e30dfa8`
- `e40e98ec8cdeca3c32b3ef1548031c1623c1364b`
- `0d07384131e7f032b161ac707a8aab6518c421cd`

The canonical Server checkout was not changed because QAC reported an active, owner-verified Server acceptance session using that repository. Instead, the verified remote revision was checked out as a detached integration worktree at `D:\dev\guideXOSServer_PACMAN_RECOVERY2R1_20261201`, HEAD `0d07384131e7f032b161ac707a8aab6518c421cd`. No Server commit or push was made. Final refs are recorded below.

### Recovered Pac-Man paths

The following paths are tracked at the recovered Pac-Man HEAD and were preserved in place:

- `PacMan/`
- `PacManInputDiagnostic/`
- `pacman.elf`
- `pacman-input-diagnostic.elf`
- `docs/PACMAN_RECOVERY1.md`

They were not untracked artifacts and were not relocated. No recovered files were deleted.

## Hosted regression suites and Native ELF builds

CTest registration was added for the existing hosted suites in `guidexos/CMakeLists.txt`:

- `pacman-gameplay`
- `pacman-audio`
- `pacman-endurance`

Fresh production and PIN1B diagnostic CMake configurations and Native ELF outputs were built in `D:\dev\pacman-artifacts\PACMAN_RECOVERY2R1_20261201\`, outside the Pac-Man checkout. Both configurations passed all three CTest tests.

| Configuration | Gameplay | Audio | Endurance | Result |
| --- | ---: | ---: | ---: | --- |
| Production | 38 groups / 1,607 checks | 6 groups / 42 checks | 5 groups / 85 checks | 3/3 passed |
| PIN1B diagnostic | 38 groups / 1,609 checks | 6 groups / 42 checks | 5 groups / 85 checks | 3/3 passed |

The endurance suite simulated 60 game minutes across 360,000 steps. It recorded a longest Pac-Man stall of 2 steps and hosted update timing of 400 ns average, 800 ns p95, and 1,200 ns p99. These are hosted logic-only values, not guest frame times or physical measurements.

| Native ELF | Bytes | SHA-256 |
| --- | ---: | --- |
| Production `pacman.elf` | 64,888 | `FDE40A898F15195DC1E3E4800EF558F28FD3C93043C9B18B4F434F3A193246D5` |
| PIN1B `pacman-input-diagnostic.elf` | 91,248 | `6A3F6BE71268E51E8C03DB036B2C04089F5BE7CEC3B64A8B1C8007FCD7051704` |

The production manifest SHA-256 is `3F3592E6C76053E323F16D48073E98C67D7F5702B8E47F0B507D6BFB3D126449`. The diagnostic package manifest SHA-256 is `3D55A1ED11BF7676AC06585A435E6F9E98E2B70FF5B0C8B9FF282A0414A2B1C8`.

## Fresh Server candidate build

Server source commit: `0d07384131e7f032b161ac707a8aab6518c421cd`. Candidate profile: `ServerV03PacManOnly`, build ID `b7d262c0-2840-47aa-9f5a-e4e9489f39c5`. The full build receipt is in `D:\dev\guideXOSServer_PACMAN_RECOVERY2R1_20261201\out\release-profile\b7d262c0-2840-47aa-9f5a-e4e9489f39c5\ESP\build-identity.txt`.

The canonical Visual Studio MSBuild toolchain was unavailable. A fresh PE32+ EFI application was built from the verified Server source with LLVM Clang targeting the Microsoft x64 ABI, `lld-link`, and NASM. Compatibility definitions and all intermediate objects stayed outside Server source. The Server build script was temporarily adapted to stage that fresh EFI artifact, and the Pac-Man source pin was temporarily set to the recovered Pac-Man commit; both tracked files were restored byte-for-byte after the build. MinGW make was explicitly given the Windows command shell for the repository's Windows recipes. The build receipt truthfully records the temporary tracked status at build start; no Server source changes remain.

The Mbed TLS profile was reconstructed in the integration checkout from its tracked lock and patches: Mbed TLS 4.1.0 commit `0fe989b6b514192783c469039edd325fd0989806`, TF-PSA-Crypto 1.1.0 commit `29160dd877d29658279fd683b2ae57b320ddcf09`, three tracked patches. Profile verification passed before and after installation.

| Server artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| `EFI/BOOT/BOOTX64.EFI` | 63,488 | `FE5FF0D254CD4DAA8DA86F1A416A80474580A390744282A029529404446FD35C` |
| `kernel.elf` | 2,850,152 | `9629D4304C3A23D769BB816F56DFCEBB7EC777B0F10F61DDD83B2A355E312CD5` |
| `ramdisk.img` | 67,108,864 | `96E907F72AF1AF3D935DE317B67D3413B184D23860558F9FA41BECCC4E26DB4E` |
| Pac-Man package manifest | 956 | `3F3592E6C76053E323F16D48073E98C67D7F5702B8E47F0B507D6BFB3D126449` |
| Pac-Man package ELF | 64,888 | `FDE40A898F15195DC1E3E4800EF558F28FD3C93043C9B18B4F434F3A193246D5` |

The Server Pac-Man package builder rebuilt the production package from the committed Pac-Man HEAD, and its ELF and manifest matched the independent CMake outputs byte-for-byte. The fresh Server kernel and runtime image were built from the newly synchronized Server revision; no historical Server binaries or physical media were reused.

## Server VFS launch reproduction and QAC guest qualification

RECOVERY1 records the historical failure: the guest reads `/Apps/PacMan/app.json`, then fails to open `/Apps/PacMan/bin/amd64/pacman.elf` with `No mount point for path`, before ELF validation or Pac-Man gameplay. On the fresh Server `main` candidate at `0d07384131e7f032b161ac707a8aab6518c421cd`, the sequence was exercised under QAC acceptance reservation `079ba5095b5542baa4db1b7b1d20ff44`. The root FAT32 mount became available, the complete 956-byte manifest was discovered, and PacMan was registered. The exact historical executable-path error occurred zero times. F12 launched the app; the Native ELF loader accepted ELF64/amd64 with three segments, app resources and audio resources loaded, the compositor created the game window, and 270 frame-copy PASS events were recorded. Thus the historical failure did not reproduce on this candidate; this result does not establish which change prevents it.

The production QAC guest reached desktop-ready and passed Navigator smoke. QMP injected F12 and four direction keys; these are synthetic guest inputs, not physical keyboard evidence. Audio resources loaded, but playback was not measured. The serial stream contains transient no-mount warnings for desktop configuration paths before the FAT root mount; the PacMan package discovery and launch happened after that mount and succeeded. The log has no timing denominator and no representative display/audio path, so no trustworthy guest performance metric is available. No unmanaged QEMU process was started.

The diagnostic ISO also booted under QAC acceptance reservation `3e2121b473954628a115359a0ecfacba`, reached desktop-ready, and passed Navigator smoke. The current boot-time Server runtime enumerated and registered the production PacMan package only; `PacManInputDiagnostic` is carried on the diagnostic media but its runtime launch is not qualified. Both QAC reservations exited with code 0 and were released. Detailed guest facts and log hashes are in `D:\dev\pacman-artifacts\PACMAN_RECOVERY2R1_20261201\media\PACMAN_RECOVERY2R1_QAC_GUEST_EVIDENCE.json`.

Both ISO files passed FAT32 EFI payload and UEFI El Torito verification. Both GPT disk-image files passed protective MBR, primary and backup GPT CRC, and partition-payload checks. Guest results are not physical performance qualification.

## Media and physical performance handoff

Media is under `D:\dev\pacman-artifacts\PACMAN_RECOVERY2R1_20261201\media\` and is documented in `PACMAN_RECOVERY2R1_MEDIA_PROVENANCE.json`.

| Media | Exact path | Bytes | SHA-256 |
| --- | --- | ---: | --- |
| Production UEFI ISO | `D:\dev\pacman-artifacts\PACMAN_RECOVERY2R1_20261201\media\production\guideXOS-Server-v0.3.0-amd64-pacman-only-candidate.iso` | 90,245,120 | `45C22309A26E536FB3750836CC55BEA49C8500BB79A58A72DE59DB4A21465A9F` |
| Production GPT USB image file | `D:\dev\pacman-artifacts\PACMAN_RECOVERY2R1_20261201\media\production\production-gpt-usb.img` | 134,217,728 | `8553CE2D8793AF34054AF5782013532B7CE8CB1C0D1BD39537CADD1F33BB047B` |
| PIN1B diagnostic UEFI ISO | `D:\dev\pacman-artifacts\PACMAN_RECOVERY2R1_20261201\media\diagnostic\guideXOS-Server-v0.3.0-amd64-pacman-input-diagnostic.iso` | 92,342,272 | `96679891E7A17A2112CFE7A8B2CF7EEBB49995258E68DC7E8CEED061FB0DBC48` |
| PIN1B diagnostic GPT USB image file | `D:\dev\pacman-artifacts\PACMAN_RECOVERY2R1_20261201\media\diagnostic\diagnostic-gpt-usb.img` | 134,217,728 | `4622C15385DF6349EA4A28B82C122FAA61E8EBA486B2C457DC7692E4CE2B28EF` |

Both GPT images have a protective MBR, CRC-verified primary and backup GPT structures, and one EFI System Partition beginning at LBA 2048. Each partition payload was compared byte-for-byte with its verified FAT32 image. These are regular files; no physical USB device was written.

The diagnostic ISO contains the fresh `PacManInputDiagnostic` package at `/Apps/PacManInputDiagnostic` alongside the same production Server boot payload. Current Server runtime code registers only the production allowlisted `PacMan` package; diagnostic-app launch is not qualified by this media build. Use the production image for the physical performance test. The diagnostic image is available for the separate input-diagnostic path once Server runtime admission supports it.

See [PACMAN_PHYSICAL_PERFORMANCE_CHECKLIST.md](PACMAN_PHYSICAL_PERFORMANCE_CHECKLIST.md) for owner-run test steps and a result log template. The physical keyboard and performance results remain outstanding.

## Final synchronization and outcome

### Repository refs

| Repository | Local checkout | Local HEAD | Local tracking ref | Verified remote HEAD | State |
| --- | --- | --- | --- | --- | --- |
| Pac-Man | `master` | contains the scoped closeout commit; one commit ahead of remote | `origin/master` is `50691ed2757c66ac0417dd569b7ade15841a78d5` | `50691ed2757c66ac0417dd569b7ade15841a78d5` | push blocked: existing Git Credential Manager account `guideX224` received HTTP 403 for repository write |
| Server canonical | `main` at `E:\dev\guideXOSServer` | `817e5958b7ddfff81523612cae2c558e86e0e4ce` | stale `origin/main` at `817e5958b7ddfff81523612cae2c558e86e0e4ce` | `0d07384131e7f032b161ac707a8aab6518c421cd` | clean; intentionally not fast-forwarded while another owner-verified session used it |
| Server qualification worktree | detached at `D:\dev\guideXOSServer_PACMAN_RECOVERY2R1_20261201` | `0d07384131e7f032b161ac707a8aab6518c421cd` | n/a | `0d07384131e7f032b161ac707a8aab6518c421cd` | verified integration baseline; no Server commit or push |

The Pac-Man recovery changed no Server refs. The Server canonical local branch remains three commits behind the verified remote and has zero divergence. The active-owner constraint was respected by keeping qualification in the detached worktree. The Pac-Man closeout commit is committed locally but not pushed: GitHub denied write access to the existing authenticated account. The remote Pac-Man ref remained at the recovered base.

### Classification and remaining qualification

**A — `PACMAN_RECOVERY2_PHYSICAL_READY`**: the fresh production candidate passed hosted regressions, QAC guest boot/launch/rendering, and media checks, so it is ready for the project owner's physical performance run. This does not claim physical performance qualification. The human TODO is to run and record [PACMAN_PHYSICAL_PERFORMANCE_CHECKLIST.md](PACMAN_PHYSICAL_PERFORMANCE_CHECKLIST.md). Diagnostic-app runtime launch remains unqualified.

No physical USB device was written. Media, build receipts, QAC logs, and SHA-256 provenance remain under `D:\dev\pacman-artifacts\PACMAN_RECOVERY2R1_20261201\`; no generated binaries or media are part of the Pac-Man source commit.
