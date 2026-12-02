# tesserae-native

A native renderer for Tesserae: a scene document drawn on the device with LVGL, instead of a picture rendered on the
server. One renderer, built three ways:

| Build | Where it runs | What for |
|---|---|---|
| ESP-IDF component (`targets/esp`) | the device | drawing, touch, animation |
| WebAssembly (`targets/wasm`) | the browser | the editor's preview, the same pixels as the device |
| Host program (`targets/host`) | the server, a laptop | a PNG of a scene, for tests and for devices that cannot run the renderer |

All three compile the same `core/` with the same `core/lv_conf.h`. The WebAssembly and host builds have been compared
and give identical pixels for the demo scene on a lit glass and on four greys.

This is a spike. What exists and what does not is listed under "State" below.

## Layout

- `core/` the renderer: `tn.h` (the API), `tn_core.c` (scene, values, pages, fonts), `tn_components.c` (what a node
  becomes), `tn_theme.c` (every colour), `tn_ink.c` (luma to inks, free of LVGL), `lv_conf.h`, and `fonts/` (generated).
- `scenes/home.json` the demo scene. `docs/SCENE.md` describes the format.
- `targets/host/tn_render.c` scene to PNG, with simulated time, values and taps.
- `targets/wasm/` the browser build and `index.html`, a small editor: scene JSON on the left, live preview on the right.
- `targets/esp/tesserae_native/` the ESP-IDF component.
- `assets/fonts/` the scripts that build the embedded fonts. `third_party/` LVGL 9.4.0 (submodule), cJSON, stb_image_write.

## Build

Host:

    cmake -S . -B build -G Ninja && cmake --build build
    ./build/tn-render scenes/home.json out/lcd.png --time 09:41
    ./build/tn-render scenes/home.json out/ink.png --glass ink4 --time 09:41 --at 200

`--set key=json@ms` sets a value at a time, `--tap x,y@ms` taps, `--frames n --every ms` writes a sequence.

Browser (needs Emscripten; `.tools/emsdk` is a local copy, not committed):

    source .tools/emsdk/emsdk_env.sh
    emcmake cmake -S . -B build-wasm -G Ninja && cmake --build build-wasm
    python3 -m http.server 8765        # from the repository root
    open http://127.0.0.1:8765/targets/wasm/index.html

Device: the firmware names this checkout in `TESSERAE_NATIVE_DIR` and builds its `seeed-reterminal-sticky-native` env
(tesserae-device-firmware, branch `feat/native-ui`).

Fonts, only when the set of characters or icons changes (needs `uv`):

    sh assets/fonts/build_fonts.sh
    cd assets/fonts && uv run --with fonttools python build_icons.py

## State

Works, and checked by rendering:

- Scene format v0: pages; `grid`, `row`, `col`, `card`; `value`, `gauge`, `toggle`, `clock`, `list`, `chart`, `text`,
  `button`; values bound by key; actions out.
- Three looks from one scene: dark and light on a lit glass, and paper in four greys or black and white.
- On a lit glass: cards come up one after the other, a number counts to its new value, a toggle and a page slide.
  On paper nothing moves.
- Text in Inter at any size, 80 Phosphor icons by name.

Not done, or not checked:

- **Nothing has run on a device.** The firmware build compiles; picture, touch, refresh times and memory on a unit are
  unknown.
- No live connection. Values come from the scene or from the host calling `tn_set`.
- No editor beyond the JSON text box.
- No kerning (see `core/lv_conf.h` and `assets/fonts/build_fonts.sh` for why), Latin text only, no images, no slider.
- No LCD panel driver in the firmware yet; the lit themes run in the browser and the host only.

## Licences

LVGL is MIT, cJSON is MIT, stb_image_write is public domain. Inter is under the SIL Open Font License 1.1
(`assets/fonts/src/OFL.txt`). The icons are Phosphor 2.1.2, MIT (`assets/fonts/src/LICENSE.phosphor`). No licence has
been chosen for this repository's own code yet.
