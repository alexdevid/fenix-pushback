# Fenix Pushback

Unofficial MSFS 2024 Community add-on for keyboard-controlled pushback. Uses WASM and SimConnect to control aircraft movement independently of the simulator's native pushback routing, with a visible Asobo pushback tug.

No external application, toolbar interaction or aircraft-file modifications required. Native on-screen ground crew notifications are displayed automatically through an internal JavaScript notification bridge.

## Installation

Download the latest release ZIP and extract the `alexdevid-fenix-pushback` folder into your MSFS Community folder.

[Download latest release](https://github.com/alexdevid/fenix-pushback/releases/latest) · [Changelog](CHANGELOG.md)

## Controls (Num Lock on)

| Key | Action |
| --- | --- |
| Num 7 | Prepare pushback and lift nose |
| Num 5 | Push straight / resume |
| Num 4 / 6 | Turn left / right |
| Num + / - | Increase / decrease speed |
| Num 0 | Stop movement |
| Num 9 | Lower nose and send tug back |

1. Set the parking brake, disconnect ground power and remove wheel chocks.
2. Press Num 7 and wait for the ready message.
3. Release the parking brake to start pushback automatically. Use Num 4 or 6 to turn once pushback is underway; Num 5 resumes after stopping.
4. Press Num 0 to stop. Resume if necessary, or set the parking brake and press Num 9 to finish. Wait for the tug to clear the nose gear before taxiing.

Remove conflicting simulator keyboard bindings. Ground crew messages appear automatically in the native MSFS notification area and disappear after approximately four seconds. Diagnostic logs remain available in the DevMode console under `[PushbackWASM]`.

## Compatibility and limitations

- Fenix A320 family: tested, including the visual tug, engine startup, GPU and chock interlocks.
- iniBuilds A320neo / A321LR: basic movement tested; GPU checked, chocks must be removed manually.
- Asobo 737 BBJ and 747: basic movement tested; aircraft-specific equipment detection is not implemented.
- iniBuilds A350: keyboard input issue remains unresolved.
- PMDG 737 (MSFS 2020 import): not verified.

The default nearby tug is relocated automatically on flight initialization when detected. A blue or white Asobo tug is spawned at the nose gear, with Num 7 as a fallback. It follows the aircraft during pushback, rolls its wheels, articulates on turns, and returns toward its original location before disappearing. The return route and default tug relocation are not scenery-aware; keep the area clear. The locking mechanism is not animated.

Main wheels may rotate in the wrong direction with engines running. Use the add-on on the ground only; compatibility with other aircraft is experimental and the new visual tug has not been verified on them.

## Build

Requires the MSFS 2024 SDK and PowerShell 7. With MSFS closed:

```powershell
.\build.ps1 -SDK "F:\MSFS\MSFS2024SDK"
```

The installable package is generated at `Packages/alexdevid-fenix-pushback`.

## Source architecture

- `main.cpp` — SimConnect connection, keyboard bindings and event dispatch.
- `movement.h/.cpp` — shared pushback lifecycle, position, speed, yaw and nose lift.
- `aircraft.h/.cpp` — generic aircraft interface and profile selection.
- `aircraft/fenix.h/.cpp` and `aircraft/inibuilds.h/.cpp` — aircraft-specific overrides.
- `messages.h/.cpp` — console output, notification dispatch and expiry.
- `tug.h/.cpp` — default tug relocation, visual tug spawning, following, articulation and departure.

- `HTML_UI/efb_ui/efb_apps/AlexdevidPushbackBootstrap/` - automatically loaded JavaScript listener for native notification rendering.

Aircraft-specific logic and tug handling are separate from the shared movement controller. Notification positioning and spacing are controlled by MSFS.

## Release

Update the package XML version and add its matching heading in CHANGELOG.md.

```powershell
.\release.ps1                  # Build + create installable ZIP
.\release.ps1 -Publish -Draft  # Create a draft GitHub release
.\release.ps1 -Publish         # Publish immediately
```

Publishing requires GitHub CLI (`gh auth login`) and a clean, committed and pushed repository. The script extracts release notes from the matching changelog section and uploads the versioned ZIP.
