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
    ./build/tn-render scenes/home.json out/ink16.png --glass ink16 --size 1872x1404 --at 200
    ./build/tn-render scenes/colour-paper.json out/ink6.png --glass ink6 --time 09:41 --at 200

`--set key=json@ms` sets a value at a time, `--tap x,y@ms` taps, `--frames n --every ms` writes a sequence,
`--asks` prints each picture the scene asks for and when.

To run the [room controls](docs/SCENE.md#room-controls) example and its host regression test,
enable `BUILD_TESTING` in the host build.

    cmake -S . -B build -DBUILD_TESTING=ON
    cmake --build build
    (cd build && ctest --output-on-failure)
    mkdir -p out
    ./build/tn-render scenes/room-controls.json out/controls.png --size 768x480 --glass lcd

Browser (needs Emscripten; `.tools/emsdk` is a local copy, not committed):

    source .tools/emsdk/emsdk_env.sh
    emcmake cmake -S . -B build-wasm -G Ninja && cmake --build build-wasm
    python3 -m http.server 8765        # from the repository root
    open http://127.0.0.1:8765/targets/wasm/index.html

Device: tesserae-device-firmware carries this repository as a submodule (`external/tesserae-native`) and builds its
`seeed-reterminal-sticky-native` env with it. To build against another checkout, name it in `TESSERAE_NATIVE_DIR`.

Fonts, only when the set of characters or icons changes (needs `uv`):

    sh assets/fonts/build_fonts.sh
    cd assets/fonts && uv run --with fonttools python build_icons.py

## State

Experimental. The scene format says `"scene": 0` and will change.

Runs on a device: the Seeed reTerminal Sticky (both of its panel controllers), in the Tesserae device firmware's
`seeed-reterminal-sticky-native` build, with its scene and values from a Tesserae server. Picture, touch, partial
refresh, sleep and wake have been checked on units.

- Scene format v0: pages; `grid`, `row`, `col`, `card`; `value`, `gauge`, `toggle`, `slider`, `climate`, `media`,
  `weather`, `clock`, `list`, `chart`, `text`, `button`; values bound by key; actions out.
- Parts and free drawing: a card composed from `text`, `icon`, `key`, `bar`; or a page drawn from `box`, `line` and
  `arc` with its own colours, faces and placement (`scenes/walkman.json`).
- Two looks, `soft` and `os7`, on a lit glass (dark, light, or any palette) and on paper in sixteen greys, four greys or black and
  white.
- On a lit glass: cards come up one after the other, a number counts to its new value, a toggle and a page slide.
  On paper nothing moves.
- Text in Inter (and Outfit, Pixelify Sans and DotGothic16 for `os7`) at any size, 80 Phosphor icons by name.

Not done, or not checked:

- No lit glass has run it on a device: there is no LCD panel driver in the firmware yet, so the lit themes have been
  seen in the browser and the host render only.
- No kerning (see `core/lv_conf.h` and `assets/fonts/build_fonts.sh` for why), Latin text only, no images.
- WebAssembly and host pixel comparisons are still run by hand (`tools/wasm_frame.mjs`).

## Licence

GNU Affero General Public License v3.0 or later (`LICENSE`). What it contains of others' work, and under which
licences, is in `NOTICE`.
