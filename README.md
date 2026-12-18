# Crazy Jumper (C)

C99 + SDL2 port of Crazy Jumper, a 2D platformer by Anki.
The web version remains the reference for levels, physics and behaviour.

## Layout

| Path | Contents |
|---|---|
| `src/game/` | Game logic in plain C99, no SDL: input, fonts, levels, world physics (port of the web game's `core.js`), game state |
| `src/platform/platform.h` | What the game needs from the machine: images, rectangles, asset files |
| `src/platform/sdl2/` | Windows, macOS and Linux (SDL2 + SDL2_image) |
| `src/platform/null/` | Headless platform for the unit tests |
| `assets/` | Data read at run time: fonts, levels (`assets/levels/*.txt`), sprites (`assets/sprites/<group>/<name>.png`, origins in `sprites.txt`), then sounds |
| `tools/` | Exporters from the web game: `gen_font.py` (fonts), `export_levels.js` (levels), `golden_player.js` (reference physics runs), `export_sprites.py` + `sprite_jobs.js` (sprites) |
| `tests/` | Unit tests (`ctest`); `tests/golden/` holds runs recorded from the web game that the C simulation must reproduce: `player.txt` (physics), `hazards.txt` (ghosts, bats, fireball, boss, lever, valve) |

A console port only adds a folder next to `src/platform/sdl2/`.
The logical screen is 640×480; images can be drawn at a higher resolution (2×) and keep it on large screens.

## Building

With SDL2 and SDL2_image installed (`libsdl2-dev libsdl2-image-dev`, `brew install sdl2 sdl2_image`):

```
cmake -S . -B build
cmake --build build
ctest --test-dir build
./build/CrazyJumper
```

`-DCJ_VENDOR_SDL=ON` downloads SDL2 and builds it in statically, as the release builds do (no DLL to ship).
GitHub Actions builds and tests Windows on every pull request (the Linux and macOS builds were dropped for now; the code still builds there).

`./build/CrazyJumper --level L7` starts in a given level (L1 to L10, C1, C2) or screen (title, end); the game starts on the title screen. For checks, `--place 584,436` puts the explorer somewhere, `--screenshot shot.bmp --shot-time 1.5` saves a frame after 1.5 s of idle play, and `--press h@0.2,enter@1` presses keys at those times during it (left, right, up, down, space, enter, esc, p, r, h, o, m). With `--run-time 4` instead of a screenshot, the game plays live for 4 s with those presses, then quits (`SDL_AUDIODRIVER=disk` records what it plays).

The save (levels cleared, deaths, settings) is `save.txt` in the player's data folder (`%APPDATA%\Anki\CrazyJumper`, `~/Library/Application Support/Anki/CrazyJumper`, `~/.local/share/Anki/CrazyJumper`). It is plain `key value` lines; keys this version does not know are kept, so later content can add its own.

## Controls

Keyboard: arrows or WASD, Up/Space/W jump, Enter confirm (and shoot), Escape/P pause, R restart, H level selector, O options, M mute, F11 or Alt+Enter full screen.

Controller (by button position): bottom = jump, right = confirm, left = shoot / back, top = restart the speedrun, START = pause, SELECT = level selector.
The first press on a controller that was already plugged in only switches to it ("Controller ready").

## Fonts

`assets/fonts/` holds bitmap versions of the web game's font subsets: Montserrat Black and Poppins Bold, both under the SIL Open Font License 1.1.

## Sprites

Sprites are drawn by the web game's own drawing code in headless Chrome and saved at 2x as separate PNGs:

```
pip install playwright
CHROME=/path/to/chrome python3 tools/export_sprites.py <web-game-src-dir> assets [group...]
```

Each group folder has a `sprites.txt` manifest (`<name> <ox> <oy>`, the offset of the image's top-left corner from the sprite's origin, in game pixels). Tiles are autotiled by a 4-bit neighbour mask (`m0`..`m15`) with 4 variants (`v0`..`v3`).

## Sounds

`tools/export_sounds.py <web-game-src-dir> assets [name...]` records the web game's synthesised sounds (each `SFX.play` alone, in Chrome's OfflineAudioContext) as `assets/sfx/<name>.wav`, mono 16-bit 44.1 kHz, normalised; `assets/sfx/sfx.txt` keeps the gain that brings each back to the web game's level. With no names it records world 1's set. The SDL platform mixes them itself and follows them with the web game's output chain: the volume setting, then a limiter like its DynamicsCompressor.
