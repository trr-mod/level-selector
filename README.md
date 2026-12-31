# TRR Mod: Level Selector

Start any level you have completed in **Tomb Raider I-III Remastered**, straight from the in-game menu. You play the normal level, not a challenge,
and the next one follows. Choose a new game or New Game+, how well equipped Lara starts, and a key to restart the level at any time. Requires
[TRR Mod: Loader](https://github.com/trr-mod/loader).

<p align="center"><img src="docs/levels.gif" width="720" alt="Choosing Lost Valley in the page Level Selector: the level starts"></p>

Version 1.1.1. For the Steam and GOG versions of the game on Windows (Steam build 25209630, GOG build 60089001912254513). Other versions, such as the one from the
Epic Games Store, are not supported yet.

**[Download](https://github.com/trr-mod/level-selector/releases/latest)** · [Install](#install) · [Use](#use) · [Resources](#resources) · [Restart the level](#restart-the-level)

## Install

You need [TRR Mod: Loader](https://github.com/trr-mod/loader) **1.1.0 or later** installed first. The steps are the same for Steam and GOG. With the game closed:

1. Download the zip from [Releases](https://github.com/trr-mod/level-selector/releases/latest) and extract it anywhere outside the game's folder.
2. Copy the contents of `dist\1` into the game's folder `1` for Tomb Raider I, `dist\2` into `2` for II and `dist\3` into `3` for III. You only
   need to do this for the games you play. `level-selector.dll` ends up in their `mods` folder.
3. Start the game, press **F11**, open **Loader and mods** and switch on `level-selector.dll`.
4. Restart the game.

| | |
|---|---|
| **Update** | With the game closed, copy the new `level-selector.dll` over the old one in each `mods` folder. Your settings are kept. If you are coming from 1.0.0, update the loader to 1.1.0 first. |
| **Switch it off** | Press F11, open **Loader and mods**, switch off `level-selector.dll` and restart the game. |
| **Uninstall** | With the game closed, delete `level-selector.dll` from the `mods` folders. Your settings are in `mods\level_selector.ini`: delete it too if you do not want to keep them. The mod leaves nothing else behind. |

## Use

Press F11, on the title screen or while you play, and open the **Level Selector** page.

<p align="center"><img src="docs/page.gif" width="400" alt="The page Level Selector: how to start, and the list of the levels"> <img src="docs/page-classic.png" width="400" alt="The same page with the classic graphics, in Tomb Raider II"></p>

> [!WARNING]
> Starting a level leaves the game you are playing without saving it. Save first if you want to keep it.

| Setting | |
|---|---|
| Start as | a new game or New Game+, for the levels started from here |
| Resources | minimum, normal or maximum: [see below](#resources) |
| Restart the level | a key that takes you straight back to the beginning of the level; none by default |
| Start | one for each level, bonus levels included; it cannot be pressed until you have completed that level |

The completed levels are the ones the game itself records for Challenge Mode, and the page shows how many you have. Starting a level from here
marks nothing as completed. When you finish a level started from here, the game carries on to the next one as usual.

For a clock and your best times there is another mod, [TRR Mod: HUD Enhanced](https://github.com/trr-mod/hud-enhanced).

## Resources

| | |
|---|---|
| **Minimum** | only the pistols |
| **Normal** | everything that can be picked up in the levels before it, and what the game gives at the start of a new game (or of New Game+) |
| **Maximum** | the same, plus what is in the secrets of those levels; in II, also the rewards for finding all three secrets of a level |

<details>
<summary><b>The finer points</b></summary>

- Everything is counted as if nothing had been used up, so towards the end of the game Lara has many medipacks and a lot of ammo.
- The levels before it are those of the same adventure: the bonus levels get nothing from the main ones. In III, where you choose the order of the
  regions, the order is the one of the list on this page.
- The rules of the game still apply: the first level of an adventure starts with what the game gives, and where the story takes Lara's weapons
  away, as in Natla's Mines or High Security Compound, she has none.
- The bonus levels, and All Hallows in III, have no New Game+: they always start as a new game.
- In the bonus levels of II the three secrets give no items, so normal and maximum are the same.

</details>

## Restart the level

The key does what "restart level" does in the passport after Lara's death, but at any time: also while she is dying, or with that passport open
(then only a keyboard key works, not a controller button). The time goes back to zero, and the opening cutscenes are skipped. It works in
every level, and in a challenge too, but not in Lara's home. With the inventory or the menu open it does nothing.

What Lara has then:

- **in a game started from this page**, what *Resources* says at that moment, also in the levels that follow the first one. The passport's own
  "restart level" does the same;
- **in any other game**, what she had at the beginning of the level, as in the game itself. This is also the case once you have been back to the
  title screen or have loaded a saved game;
- if you change *Resources* while you play, it counts from then on, whatever the game was started from. In a challenge it never does.

It does not ask for confirmation, and **everything you have done since your last save is lost**.

## Languages

The mod is available in the game's 20 languages and follows the one chosen in the game's options. The translations have not been reviewed by
native speakers yet: corrections are welcome.

## For developers

<details>
<summary><b>Building</b></summary>

All you need is PowerShell 7.

    .\build.ps1          # makes level-selector.dll in dist\1\mods, dist\2\mods and dist\3\mods
    .\build.ps1 -Test    # makes it and runs the tests

The first time, the compiler is downloaded into `.toolchain\` (about 180 MB, 700 on disk). It installs nothing: to get rid of it, delete the folder.

The loader's repository is not needed to build. If it is beside this one, in a folder called exactly `tr-mod-loader`, its compiler is used when it
already has it, and once it is built the tests that need it run too:

    git clone https://github.com/trr-mod/loader tr-mod-loader

The tests start every level on the code of a copy of the three games that is never started. `src\items.h`, with what is in each level, is
made by `tools\items.py` (Python 3) from the game's files: `python tools\items.py "<the game's folder>" > src\items.h`. The game's folder is
only read. What needs the game is skipped if it is not there.

`sdk\` is a copy of the loader's. To update it, with the two repositories side by side: `.\tools\update-sdk.ps1`. A mod built with a newer SDK than
the loader installed does not start, and the menu says so.

</details>

<details>
<summary><b>Translations</b></summary>

The texts are in English in the code; the translations are in `lang\`, a file for each language with lines `English = translation`. They are put into
the DLL when building, and `build.ps1` checks that they match the code.

</details>

<details>
<summary><b>Publishing a version</b></summary>

1. Change the version in `src\levels.cpp` (`TRML_MOD`), in `src\levels.rc` (twice) and in this README ("Version ..."). If they differ, `build.ps1`
   stops and says so.
2. Try it with `.\build.ps1 -Test` and in the game: GitHub does not have the game, so there the tests that need it are skipped.
3. Commit, and push to `main`.

GitHub then builds it, runs the other tests and publishes the version on the Releases page, with the tag `v<version>`, the zip of `dist` and the
commits since the last version. A push that does not change the version publishes nothing. `.\tools\package.ps1` makes the same zip here, in `build\`.

</details>

<details>
<summary><b>Folders</b></summary>

| | |
|---|---|
| `src` | the mod; the addresses of the games are in `games.h` |
| `lang` | the translations |
| `sdk` | the interface with the loader |
| `tests` | the tests |
| `tools` | the compiler, the check of the translations, the version and the zip, `update-sdk.ps1` |
| `docs` | the pictures of this page |

</details>

## Licence

[MIT](LICENSE). Not affiliated with or endorsed by the publishers and developers of the game.
