NEW: Play the entire campaign in split-screen co-op.

# Splinter Cell: Chaos Theory - XBE Recomp

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

An unofficial native PC port of the original Xbox version of Tom Clancy's Splinter Cell: Chaos Theory (USA, Europe), made by static recompilation with the [Xbox XBE Recomp](https://github.com/TGP482/XboxXBE-Recomp) tool.

> [!NOTE]
> This project does not include any game assets. You must provide the files from your own legally acquired copy of the game.

## Playing

1. Download the Windows zip from [Releases](https://github.com/jeremybris/SplinterCell-ChaosTheory-Recompiled/releases) and extract all of it into a folder of its own.
2. Put your disc image (`.iso`) of the USA, Europe release in the `assets` folder, or the extracted files with `default.xbe`, `sc3.xbe` and `sc3_adv.xbe`.
3. Run `SplinterCellCT.exe`.

The first start translates the game's code from your copy for your PC. This happens once, needs nothing installed and can take ten minutes or so. Saves, logs and settings are written beside the exe (`hdd`, `logs`, `settings.toml`).

It needs 64-bit Windows 10 or later and a graphics card with support for Direct3D 12, Direct3D 11 or Vulkan 1.3. There is no Linux build yet, and the Windows one is untested through Proton.

### With RecompLauncher

The zip has a `recomplauncher.json`, so [RecompLauncher](https://recomplauncher.com) can check your disc image, translate the game's code and show the settings on the game's page. Saves, settings and logs are then kept in `recompdata` in the game's folder. The steps it describes were run by hand as the launcher runs them, not in the launcher itself.

## The three programs

The disc holds three programs that start each other, and each has its own executable here:

| On the disc | Here | What it is | Config | Own sources |
|---|---|---|---|---|
| `default.xbe` | `SplinterCellCT.exe` | front end | `config/frontend.toml` | `src/frontend` |
| `sc3.xbe` | `SplinterCellCT_Campaign.exe` | campaign and co-op | `config/campaign.toml` | `src/campaign` |
| `sc3_adv.xbe` | `SplinterCellCT_Versus.exe` | Versus | `config/versus.toml` | `src/versus` |

All three were built with XDK 5849. The Xbox Live downloader and updaters on the disc are not part of the port.

## Status

Tested on Windows with scripted input:

- The front end starts the campaign, and the campaign's menu starts Versus.
- Campaign: menus, briefing, the start of the first mission (Lighthouse) at 60 fps, vision modes, shooting, pause menu, OPSAT, quick save and loading it. Direct3D 12, Direct3D 11 and Vulkan.
- Versus: a profile and the start of the first tutorial level, on the same three.

- Split screen in the campaign, in the first mission: joining and leaving, both players' controls, revival both ways, mission failure, saving, loading and restarting. The start of the game's own split-screen co-op training.

Not tested yet: split screen in later missions, at computers and at a mission's end, co-op beyond the start of training, Versus matches, later missions, a real controller, keyboard and mouse by hand, sound by ear, Linux.

Widescreen: the campaign and Versus show the world in 16:9, with more to see at the sides and the HUD in its own shape, moved out to the sides of the picture. The crosshair and messages in the middle stay there. Menus, briefings and movies stay 4:3 with bars at the sides, except the ones Versus and the OPSAT lay over the world. WIDESCREEN on the F10 panel, under RESOLUTION: AUTO goes by the shape of the window, OFF shows the whole game in 4:3.

The logos film, the rating and title pictures at the start and the opening film after the title screen are skipped. Every other film plays as before.

## Split screen in the campaign

A second player can join any solo mission, side by side with the first:

- **START on another controller** joins, next to the first player, and leaves again. The first player has the keyboard and mouse and the first controller. Unplugging the second controller also leaves.
- Both have the same moves, weapons, gadgets, vision modes and OPSAT. The second player brings the standard equipment.
- A player who dies is down. The other revives them by **holding A** beside them for a second and a half. If both are down, or the second player leaves while the first is down, the mission fails.
- The pause menu belongs to the first player. A save made by two is an ordinary solo save. After loading one the second player comes back by themselves; after RESTART they press START again.

The OPSAT's map is not available while two play, as in the game's own co-op.

## Settings

The settings panel holds the display (resolution, widescreen, window or full screen), graphics, sound and mouse settings. It opens with F10 at any time, and from the games' own Options, in the main menu and the pause menu:

- Campaign and co-op: RECOMP SETTINGS, the last row.
- Versus: Y, named at the bottom of the page.

The games run at 60 frames a second, their own clock's rate. The campaign's menus do too; on the console they followed their background film's 30. MAX FRAME RATE at 120, 180 or 240 shows in-between pictures for a smoother view on a faster screen; other values above 60 made the campaign stutter and are read as 60.

A new monitor, display mode or resolution is used after X or Apply, the other settings at once.

QUIT GAME, the last row on the game mode screen and in the main menu, closes the game. From a mission or Versus, the pause menu's own Quit leads back there: from Versus, press B on the profile page after it.

## Keyboard and mouse

A controller works as on the Xbox. In play the mouse looks around, and:

| Key | Pad |
|---|---|
| W A S D, left Alt to walk slowly | left stick |
| I J K L | right stick |
| Left / right mouse button | right / left trigger |
| E or R | A |
| F or middle mouse button | X |
| Space | Y |
| C or left Ctrl | B |
| Left Shift / Q | white / black |
| V / Z | left / right stick click |
| 1 2 3 4 | D-pad left, up, right, down |
| Tab / Esc or P | Back / Start |

In menus: W A S D or the arrow keys, Enter or Space for A, Esc or Backspace for B, Q for X, R for Y, P for Start, Tab for Back.

## Building

Install Visual Studio 2022 with **Desktop development with C++**, **C++ Clang tools for Windows** and **C++ CMake tools for Windows**. Put `default.xbe`, `sc3.xbe` and `sc3_adv.xbe` in `assets`, then run `tools\build.bat`. `tools\build-lowprio.bat <jobs> [targets]` does the same at low priority.

`release.bat v0.1.0` packs a release (needs [7-Zip](https://www.7-zip.org)), with no game code in the zip. The game's files and everything made from them are kept out of this repository.

Do not run `tools\symbols.bat` again: the configs may have been completed by hand.

## Testing

`bash tools/test.sh <name> <seconds,...> [level] [input script]` runs a separate copy and saves frames to `analysis/`. Input scripts are lines of `<from> <to> <NAME>`, see `src/common/pad_input.cpp`.

## Credits

- [Xbox XBE Recomp](https://github.com/TGP482/XboxXBE-Recomp), the recompiler and runtime in `sdk/`.
- [Splinter Cell: Double Agent - XBE Recomp](https://github.com/TGP482/SCDoubleAgent-XBERecomp), a reference for the engine.

## License

[MIT](LICENSE). The recompiler and runtime in `sdk/` have their own [MIT license](sdk/LICENSE). Neither covers the game, which belongs to its owners.
