# Changelog

## [Unreleased]

### Added

- `"open": true` on an image: a tap opens the picture to the whole glass, and a tap anywhere or a turn of the page puts it away. A dark sheet grows from the tile to the edges and the picture is asked for at that size; a camera goes on playing there, and where the host writes a camera's rows itself it has the glass to itself. The tile asks for nothing while it is open.
- A lit glass with a backlight fades from one level of light to the next, as the browser's dark veil always did: the host is told each step (180 ms to wake, 900 ms to dim), not one jump.
- A scene may say which of a screen's panels it is (`"_panel"`, which the server sets). When a scene with another one takes its place, the glass comes up from dark over 420 ms; a save of the panel that is up changes nothing.
- A picture that takes another's place on a lit glass fades in over 320 ms (the next album's cover). A playing camera's frames do not.
- `tn_touch_mark()`: a ring where the glass is touched, while the finger is down and for a moment after. For a host whose touches are played to it, a demonstration being filmed with no hand in the picture. Off unless asked for; `tn-render --mark` shows it.
- A camera that plays (`"live"` on an image) can be written to a lit glass past LVGL. A host that can put rows of pixels on its glass itself gives `glass_rows` in `tn_host_t`; the renderer then draws what lies over the camera once, into a see-through layer it keeps as runs of one colour and strength, lays those onto each frame a band of rows at a time and hands the rows to the host. Only what changes over the camera is drawn again. On an ESP32-S3 with a 480 x 480 glass a page with a shade, a card and two keys over the camera went from about 4 frames a second to 10. A host may also hand frames over a band at a time as it decodes them (`tn_glass_frame`, `tn_glass_lay`), so a frame is never held whole, and may give its pictures' memory away with them (`tn_take_image`). A host without `glass_rows` draws a camera as it did.
- `"slide": false` on a scene: a page change is a cut, with no slide and no rise. For scenes with tabs of their own and for small processors.

### Fixed

- A `bar` that stands up (taller than it is wide, in a free box) follows the finger up and down. It was read from left to right whichever way it stood, so a touch on a thin upright one set it to nothing or to everything.
- A `guard` on something inside an alert's own `node` asked its question under the alert, where nobody could see or answer it. It stands over the alert now.
- A lit glass answers touches at night. With a night whose `"awake"` level is under 100, the layer that takes the touch which wakes a resting glass stayed in the way all night, so from the night's first minute nothing on the page could be tapped: every touch only "woke" a glass that was already awake. It now takes a touch only while the glass is resting, off or switched off. Seen on a Waveshare 4 inch panel, whose buttons stopped at 22:30.
- Date labels update when the displayed date changes, eliminating repeated partial refreshes on e-paper. Clocks still update each minute.
