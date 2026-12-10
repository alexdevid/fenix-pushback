# Fenix Pushback v0.1.0
Unofficial MSFS 2024 Community add-on. Native Fenix EFB pushback commands via localhost GraphQL. Toolbar icon loads the script automatically using the Parallel 42 toolbar injection technique (MIT, see LICENSE). No shared view listener code or simulator file overrides.

## Download

[Download latest release](https://github.com/alexdevid/fenix-pushback/releases/latest)

## Build
From the extracted source directory in PowerShell, with MSFS closed:

```powershell
& "{PATH-TO-MSFS2024-SDK}\Tools\bin\fspackagetool.exe" ".\alexdevid-fenix-pushback.xml" -forcesteam
```

## Controls (Num Lock on, no modifiers)
| Key   | Action         |
|-------|----------------|
| Num 5 | Straight       |
| Num 4 | Turn left      |
| Num 6 | Turn right     |
| Num 0 | Stop           |
| Num 7 | Connect tug    |
| Num 9 | Disconnect tug |

Edit PackageSources\HTML_UI\InGamePanels\AlexdevidFenixPushback\config.json and rebuild to change bindings. 

Remove conflicting simulator bindings. Toolbar panel does not need to be opened; keep its icon available. 

Use only in a Fenix flight, on the ground.
