# Pac-Man Physical Performance Checklist

This checklist is for the project owner's physical run using the fresh production media. Hosted CTest timing and QAC guest timing do not qualify hardware performance.

## Media

Use the production image for performance testing:

- UEFI ISO: `D:\dev\pacman-artifacts\PACMAN_RECOVERY2R1_20261201\media\production\guideXOS-Server-v0.3.0-amd64-pacman-only-candidate.iso`
- GPT USB disk image file: `D:\dev\pacman-artifacts\PACMAN_RECOVERY2R1_20261201\media\production\production-gpt-usb.img`
- Production ISO SHA-256: `45C22309A26E536FB3750836CC55BEA49C8500BB79A58A72DE59DB4A21465A9F`
- Production GPT image SHA-256: `8553CE2D8793AF34054AF5782013532B7CE8CB1C0D1BD39537CADD1F33BB047B`

The diagnostic ISO and GPT file are separate. The current Server runtime does not register the diagnostic app, so do not use those images to claim diagnostic-app or performance qualification.

Before writing the GPT image to a physical USB device, verify the image hash and use the owner's approved raw-image writing utility. Select the intended removable device and write the image as a whole disk image. The build process did not write to a USB device.

## Record the test setup

- Date/time and tester:
- Server media type (ISO or GPT USB) and verified SHA-256:
- Motherboard/system model and firmware version:
- CPU, memory, graphics adapter, and display connection:
- Display resolution and refresh rate:
- Keyboard model, connection, layout, and language:
- Audio output device and connection:
- QAC/guest results referenced for comparison (if available):
- Video capture method (external camera recommended):

## Boot and launch

- [ ] Boot the production media in UEFI mode; record cold boot or warm boot.
- [ ] Confirm the Server desktop reaches its ready state.
- [ ] Launch Pac-Man using the normal F12 desktop shortcut.
- [ ] Confirm the game reaches its first playable state and accepts input.
- [ ] If the guest reports `No mount point for path: /Apps/PacMan/bin/amd64/pacman.elf`, record the full console/serial output and stop the gameplay portion. That is a Server VFS launch failure, not a Pac-Man gameplay result.

## Input responsiveness

- [ ] With the game focused, exercise all four directions for held and short taps.
- [ ] Try rapid turns at intersections, wall blocking, and tunnel wrapping.
- [ ] Check response after focus loss and return; confirm new input resumes movement.
- [ ] Record missed, delayed, repeated, or stuck direction changes.
- [ ] Record input observations at startup and at 5-minute checkpoints.

| Checkpoint | Missed turns | Delayed turns | Stuck movement | Notes |
| --- | ---: | ---: | ---: | --- |
| Startup | | | | |
| 5 minutes | | | | |
| 10 minutes | | | | |
| 15 minutes | | | | |
| 20 minutes | | | | |
| 25 minutes | | | | |
| 30 minutes | | | | |

## Frame pacing and endurance

- [ ] Play continuously for 30 minutes without changing display settings.
- [ ] Use an external camera at 60 fps or higher when practical, so capture software does not add guest load.
- [ ] Count each visible freeze longer than 100 ms and record its approximate duration and in-game action.
- [ ] Record any freeze longer than 1 second, desktop return, crash, or reboot separately.
- [ ] Repeat the run after one cold boot if time permits.

| Run | Duration | Visible freezes >100 ms | Longest freeze | Crashes/reboots | Notes |
| --- | ---: | ---: | ---: | --- | --- |
| 1 | | | | | |
| 2 | | | | | |

## Audio checks

- [ ] Check the start cue, pellet, fruit, ghost-eat, extra-life, death, and game-over sounds where gameplay reaches them.
- [ ] Record missing, clipped, delayed, or repeated audio and whether it coincides with a visible stall.

## Result

- Overall result: pass / partial / fail / not run
- Any VFS or Native ELF launch output:
- Largest observed frame freeze:
- Input problems:
- Audio problems:
- Hardware-specific notes:
- Video/log file locations:
- Tester sign-off and date:

Do not convert a pass on hosted tests or QAC into a physical performance claim. Attach the completed record and any video or console logs to the next physical qualification update.
