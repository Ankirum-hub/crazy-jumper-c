# Crazy Jumper (C)

C99 + SDL2 port of Crazy Jumper, a 2D platformer by Anki.
The web version remains the reference for levels, physics and behaviour.

## Layout

| Path | Contents |
|---|---|
| `src/game/` | Game logic in plain C99, no SDL: input, fonts, game state, fixed 120 Hz step |
| `src/platform/platform.h` | What the game needs from the machine: images, rectangles, asset files |
| `src/platform/sdl2/` | Windows, macOS and Linux (SDL2 + SDL2_image) |
| `src/platform/null/` | Headless platform for the unit tests |
| `assets/` | Data read at run time: fonts now, then levels, sprites and sounds |
| `tools/` | Exporters from the web game (`gen_font.py` bakes its fonts) |
| `tests/` | Unit tests (`ctest`) |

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
GitHub Actions builds Windows, macOS (universal) and Linux on every pull request.

## Controls

Keyboard: arrows or WASD, Up/Space/W jump, Enter confirm (and shoot), Escape/P pause, R restart, H level selector, O options, M mute, F11 or Alt+Enter full screen.

Controller (by button position): bottom = jump, right = confirm, left = shoot / back, top = restart the speedrun, START = pause, SELECT = level selector.
The first press on a controller that was already plugged in only switches to it ("Controller ready").

## Fonts

`assets/fonts/` holds bitmap versions of the web game's font subsets: Montserrat Black and Poppins Bold, both under the SIL Open Font License 1.1.
