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

## Checkpoints

The campaign makes a checkpoint of its own at the start of each solo mission, for RETRY after a death. On the console a checkpoint was gone once the game was closed. Here it is kept with the profile: **LAST CHECKPOINT** in the solo main menu starts it, also after closing the game.

F5 makes a checkpoint at any time the game allows saving, and F8 goes back to the last one. With CHECKPOINTS AT OBJECTIVES on the settings panel, off by default, the campaign also makes one each time an objective is completed, as soon as the game allows saving and nobody has hurt Sam for a moment. There is one checkpoint: a new one, F5's too, replaces it. Saves made from the pause menu are separate.

## Elite and other additions

These come from [EnhancedSCCT](https://github.com/Joshhhuaaa/EnhancedSCCT), a mod of the PC version, carried over to the Xbox game's own code:

- **ELITE**, a fourth difficulty for solo missions, below EXPERT when a game or a mission starts. It is Expert with empty guns, only the launcher, and no ammunition lying about. Missions that need sticky cameras or smoke grenades still give them. There is no saving, F5 and checkpoints at objectives included, except once at each medical kit: hold interact there and choose SAVE CHECKPOINT.
- Things the game times by its frames were made for 30 a second and went wrong at 60. Now guards stop where they should and get past each other, the view shakes as strongly and as long as on the console, doors, cameras and turrets move evenly, moving textures have their own speed, and the grain of the vision modes does not race.
- In thermal and EMF vision the light meter shows how well Sam can be seen, as without them.
- A lock wants other moves each time it is picked. RANDOM LOCK COMBINATIONS turns that off.
- The opportunity objectives of co-op's Seoul mission count, so 100 % can be reached there. The statistics of a solo mission name the difficulty.

On the settings panel, SHOW HUD (also F9) and GOGGLE BORDER hide what is drawn over the picture, CONTROLLER SENSITIVITY sets how fast the right stick turns the view, and UNLOCK ALL MISSIONS lists every mission under LOAD GAME without changing the profile.

## Versus additions

These follow the notes of [Enhanced SCCT Versus](https://github.com/Joshhhuaaa/EnhancedSCCTVersus), a mod of the PC version, made anew for the Xbox game. ENHANCED VERSUS on the settings panel turns them off together:

- The camouflage suit hides a spy from security cameras and from the mercenary's motion vision.
- Presence detectors look every second instead of every three, and without their sound.
- Other players no longer hear what a careful spy does: slow steps, hands on ledges, ladders, pipes and poles, goggles, medical kits, drawing the Shocker, the suit, soft landings.
- A grenade that grazes something bounces, where it could burst at once.
- Sticky cameras can be picked up from a little further away.
- A spy who has just broken off at a computer can be hit and jumped on.

MOUSE AS MERCENARY, MOUSE WHILE ZOOMED and MOUSE ON CAMERAS set the mouse for each in percent of MOUSE SENSITIVITY.

These have not been tried in a match between two players yet.

## Split screen in the campaign

A second player can join any solo mission, side by side with the first:

- **START on another controller** joins, next to the first player, and leaves again. The first player has the keyboard and mouse and the first controller. Unplugging the second controller also leaves.
- Both have the same moves, weapons, gadgets, vision modes and OPSAT. The second player brings the standard equipment.
- A player who dies is down. The other revives them by **holding A** beside them for a second and a half. If both are down, or the second player leaves while the first is down, the mission fails.
- The pause menu belongs to the first player. A save made by two is an ordinary solo save. After loading one the second player comes back by themselves; after RESTART they press START again.

The OPSAT's map is not available while two play, as in the game's own co-op.

## Settings

The settings panel holds the display (resolution, widescreen, window or full screen), graphics, sound, mouse and key settings. It opens with F10 at any time, and from the games' own Options, in the main menu and the pause menu:

- Campaign and co-op: RECOMP SETTINGS, the last row.
- Versus: Y, named at the bottom of the page.

The games run at 60 frames a second, their own clock's rate. Versus moves its world 30 times a second, as on the console. The campaign's menus do too; on the console they followed their background film's 30. MAX FRAME RATE at 120, 180 or 240 shows in-between pictures for a smoother view on a faster screen, after a warning to confirm with OK; other values above 60 made the campaign stutter and are read as 60.

A new monitor, display mode or resolution is used after X or Apply, the other settings at once.

QUIT GAME, the last row on the game mode screen and in the main menu, closes the game. From a mission or Versus, the pause menu's own Quit leads back there: from Versus, press B on the profile page after it.

## Picture options

In the campaign and co-op, on the settings panel. All are off, or as on the Xbox, until changed, except that AUTO draws shadows as finely as the render resolution. Versus does not have them.

| Option | What it does |
|---|---|
| FIELD OF VIEW | 45 to 140 degrees, 75 is the game's. Scopes, cameras and films keep their own |
| SHADOW RESOLUTION | the shadow map, 512 (Xbox) to 8192 |
| SHADOW DISTANCE | how much farther away lights still cast shadows, up to 8 times |
| SHADOW FILTER | SM3 SOFT gives shadows soft edges |
| SMAA | smooths edges in the finished picture, for less work than MSAA; the HUD stays sharp |
| AMBIENT OCCLUSION | SSAO or GTAO darkens corners and contacts |
| SHADER MODEL | 3.0 adds HDR RENDERING and TONE MAPPING, with the light levels of the PC version |

TEXTURE DUMPING saves each texture the game draws to `textures/dumps` beside the program, as PNG or DDS. An edited image of the same name in `textures/replacement` is drawn instead while TEXTURE REPLACEMENT is on; it may be larger. Both work in all three programs.

## Keyboard and mouse

A controller works as on the Xbox. The keyboard and mouse have the PC version's layout, and the CONTROLS tab of the settings panel (E or a click) changes any key:

| Key | In play |
|---|---|
| W A S D | move |
| Mouse wheel | walking speed, zoom, and the list of what can be done here while Space is held |
| Left Alt | walk slowly while held |
| Shift / C | jump / crouch |
| Q | back to the wall, or switch hands |
| Left / right mouse button | fire / alternate fire |
| Space or Enter | interact; hold for the list |
| E or middle mouse button | draw and aim |
| R / V | reload / whistle |
| Ctrl | quick inventory |
| 1 | zoom, sniper scope |
| 2 3 4 | night, thermal and EMF vision |
| 5 | sticky camera |
| Tab or F1 | OPSAT |
| F5 / F8 | quick save / quick load, solo missions |
| F9 | show / hide the HUD |
| Esc or P | pause; leaves a keypad, a lock or a camera |

I J K L turn the view as the right stick does. On a keypad the number pad types, and the mouse and its left button choose. In a lock W A S D are the four directions of the pick.

In menus: the campaign's take the mouse and its wheel. W A S D or the arrow keys, Enter or Space for A, Esc or Backspace for B, Q for X, R for Y, P for Start, Tab for Back.

In Versus the same keys press the same buttons of the controller, and R interacts as Space does. In co-op over a network the wheel zooms round and round, R interacts, and the mouse does not choose in menus.

## Building

Install Visual Studio 2022 with **Desktop development with C++**, **C++ Clang tools for Windows** and **C++ CMake tools for Windows**. Put `default.xbe`, `sc3.xbe` and `sc3_adv.xbe` in `assets`, then run `tools\build.bat`. `tools\build-lowprio.bat <jobs> [targets]` does the same at low priority.

`release.bat v0.1.0` packs a release (needs [7-Zip](https://www.7-zip.org)), with no game code in the zip. The game's files and everything made from them are kept out of this repository. `src/*/shader_list.inc` lists how each program was seen to draw, as settings and hashes without any of its shaders, so that they are built from your own disc image while the game starts and not in the middle of play.

Do not run `tools\symbols.bat` again: the configs may have been completed by hand.

## Testing

`bash tools/test.sh <name> <seconds,...> [level] [input script]` runs a separate copy and saves frames to `analysis/`. Input scripts are lines of `<from> <to> <NAME>`, see `src/common/pad_input.cpp`.

`tools/shader_list.sh` records the kinds of draw each program makes, for those lists. The notes at its top list the options.

## Credits

- [Xbox XBE Recomp](https://github.com/TGP482/XboxXBE-Recomp), the recompiler and runtime in `sdk/`.
- [Splinter Cell: Double Agent - XBE Recomp](https://github.com/TGP482/SCDA-XBERecomp) by TGP482 and Joshhhuaaa (MIT), a reference for the engine. The picture options and the keyboard and mouse controls are carried over from it; its notice is in `src/campaign/effects_hlsl.h`.
- [EnhancedSCCT](https://github.com/Joshhhuaaa/EnhancedSCCT) by Joshhhuaaa (MIT), a mod of the PC version. What is listed under *Elite and other additions* is carried over from it; its notice is in `src/campaign/enhanced.cpp`.
- [Enhanced SCCT Versus](https://github.com/Joshhhuaaa/EnhancedSCCTVersus) by Joshhhuaaa, with AllyPal's SCCT Versus Reloaded in it, a mod of the PC version. What is listed under *Versus additions* was written for this port from its published notes; none of its code is used.
- [SMAA](https://github.com/iryoku/smaa) by Jorge Jimenez, Jose I. Echevarria, Belen Masia, Fernando Navarro and Diego Gutierrez; its notice is in `src/campaign/smaa_hlsl.h`.

## License

[MIT](LICENSE). The recompiler and runtime in `sdk/` have their own [MIT license](sdk/LICENSE). Neither covers the game, which belongs to its owners.
