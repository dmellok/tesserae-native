# Changelog

## [Unreleased]

### Added

- `"style": "text"` on a `clock`: the time alone, as a line of plain text with no card, in the node's own `font`, `font_size`, `color` and `align` (a `number` when none is given). It follows `hours` and is written again each minute, as the card is. The card itself is unchanged.
- `"ends": "square"` on a `bar` squares its ends, track and fill alike, lying or standing as a fader. Without it, or with any other value, a bar is drawn as before (round-ended, square in `os7`). `radius` is still not read on a bar, so saved scenes that carry it look as they did.

### Fixed

- Pixelify Sans bold (`pixel-bold`, the `os7` titles and labels) drew C as O and c as o at every size: at weight 700 the opening was 34 units in 1000 high. `assets/fonts/build_fonts.sh` now cuts the arms of the two letters back to the bold's own grid (the accented forms follow), and the embedded face is rebuilt. Every C and c in that face changes, and nothing else.

### Fixed

- The pull that brings the sheet is also known when the finger lifts. A glass that is slow to draw (a quarter of a second for the pressed look of a key, on a small processor) reads a quick pull only twice, down at the edge and lifted further down, and nothing between: the pull was then never seen. The lift is not a tap on what the finger came down on. `tn-render --flick` plays such a pull.

### Changed

- A host with the memory keeps pages built (`tn_keep_pages`), each with a picture of itself as it was last on the glass. The page that is left is kept as it goes, and the pages a swipe lands on next are built and drawn ahead while nobody touches the glass. Turning to a kept page puts its picture up, which is one copy, and then draws only what changed on it while it was away. LVGL forgets a change to a screen that is not shown, so it is told of one: the one change to LVGL, put in as each build copies `lv_obj_pos.c` (`tools/lvgl_hooks.cmake`); the submodule stays upstream's own.
- Where the host writes rows to its glass itself (`glass_rows`), a page's slide and the sheet are written straight onto the glass, each step read from the two pages' pictures where they are; LVGL draws nothing while they move. On the reTerminal D1001 a slide went from about 5 steps a second to 21 and on a 480 x 480 ESP32-S3 glass from 7 to 43, and the wait before a slide starts from about 320 ms to 150 and from 200 ms to 76. A change to the page while it slides is drawn once it has. `tn_sheet_straight(tn, false)` has LVGL draw each step, for measuring the difference.
- A picture over the page at rest (a slide's last step, the page under a sheet going away) goes with nothing drawn again but what changed under it. LVGL places what moves only as it draws, so a picture's own moves are laid out at once, and a page's changes before them are noted first.
- A playing camera hushes while the hand is busy: while a finger is down, while anything scrolls or coasts, while the page changes and for a moment after, it asks for nothing and a frame that comes is let go unseen (`tn_frame_unwanted`, checked by the host before it decodes). It keeps the frame it had, and catches up with one ask. `tn_hush(tn, false)` turns it off, for measuring.
- `tn_page_kept()`: the host says its display buffer holds the whole page as last drawn, and a picture of the page is then a copy of that buffer, not a second drawing.
- `LV_OBJ_STYLE_CACHE` is on: a style is looked up once per object, not again through its parents each draw.
- The sheet's credits are headed "Credits", roll by once and give the card back to the host's words; a list too short to roll stays six seconds.
- `tools/lvgl_hooks.cmake` does nothing when ESP-IDF reads the component as a script, which wrote its copy into the firmware's own folder.

- A page that slides to the next, and the screen's sheet as it comes down and goes up, slide as pictures: one is taken of what is to move before it does, and each step copies pixels instead of drawing the page again. On a large glass with a small processor a slide was a few steps a second, each a whole page drawn. There is a moment's wait while the pictures are taken, and a page does not change while it slides. Where there is no memory for the pictures a page slides as it did, and the sheet is there at once. The page behind the sheet is dimmed from the first step, with no fade.

### Fixed

- The pull that brings a lit glass's sheet is read from the finger itself: one that comes down in the top sixth of the glass and goes a tenth of its height down. It was taken from LVGL's swipe, which is not sent while something under the finger scrolls or through a part that keeps its own swipes, forgets where it began when the finger starts slowly, and was asked to begin in the top tenth, where a glass seldom reads a finger.

### Added

- Graphs that say what they show. A `graph` (and the `chart` card) takes `series`: several histories, each with a `label`, a `colour`, a `kind` (`line`, `area`, `step`, `bars`), an `axis` (`left` or `right`), a `unit` and `precision`, a `band` of each point's range and its `average` as a dashed line. `stacked` stands bars on one another. With `series` the graph has times along its foot chosen to fit (hours, days' names, dates, months), a scale of round figures at the side (and on the right for a series that asks), gridlines and a legend; `axes`, `grid` and `legend` turn each off or on. On a lit glass a finger reads it (`scrub`): a line, a dot on each series and a label with the time and the values, gone when the finger lifts. A drag across the graph is its own; up and down is the page's, and a tap reaches what it stands in. Paper draws it in ink, greys and dashes and never scrubs. It is drawn in one pass on a draw event, not as objects, and only again when a value comes or a finger moves on it. A history may now also be `{"points", "from", "to", "min", "max"}`, with `null` for a gap; the `value` and `chart` cards read it too. A graph with only the older keys draws as it did. `tn-render --drag x,y,x2,y2,ms@at` plays a finger that is still down when the picture is taken.
- A lit glass has a sheet of its own, pulled down from the top edge: the screen's panels to choose from, how bright the glass is, and what the host says of itself (its network, its firmware), with the Tesserae mark at its foot. It is the screen's and not the scene's, so it looks the same over every page. The server lists the panels in the scene (`_panels`, `_name`) and the host gives its own words in the value `_sys`; a choice is sent as the action `_panel` or `_light`, and `"light"` on a scene is the level to start at. A tap on the mark rolls the names of those who made Tesserae (`_credits`) where the host's words were. `"sheet": false` leaves it out. Paper has none.
- `"open": true` on an image: a tap opens the picture to the whole glass, and a tap anywhere or a turn of the page puts it away. A dark sheet grows from the tile to the edges and the picture is asked for at that size; a camera goes on playing there, and where the host writes a camera's rows itself it has the glass to itself. The tile asks for nothing while it is open.
- A lit glass with a backlight fades from one level of light to the next, as the browser's dark veil always did: the host is told each step (180 ms to wake, 900 ms to dim), not one jump.
- A scene may say which of a screen's panels it is (`"_panel"`, which the server sets). When a scene with another one takes its place, the glass comes up from dark over 420 ms; a save of the panel that is up changes nothing.
- A picture that takes another's place on a lit glass fades in over 320 ms (the next album's cover). A playing camera's frames do not.
- `tn_touch_mark()`: a ring where the glass is touched, while the finger is down and for a moment after. For a host whose touches are played to it, a demonstration being filmed with no hand in the picture. Off unless asked for; `tn-render --mark` shows it.
- A camera that plays (`"live"` on an image) can be written to a lit glass past LVGL. A host that can put rows of pixels on its glass itself gives `glass_rows` in `tn_host_t`; the renderer then draws what lies over the camera once, into a see-through layer it keeps as runs of one colour and strength, lays those onto each frame a band of rows at a time and hands the rows to the host. Only what changes over the camera is drawn again. On an ESP32-S3 with a 480 x 480 glass a page with a shade, a card and two keys over the camera went from about 4 frames a second to 10. A host may also hand frames over a band at a time as it decodes them (`tn_glass_frame`, `tn_glass_lay`), so a frame is never held whole, and may give its pictures' memory away with them (`tn_take_image`). A host without `glass_rows` draws a camera as it did.
- `"slide": false` on a scene: a page change is a cut, with no slide and no rise. For scenes with tabs of their own and for small processors.
- `"_touch_mark"` as a value turns the ring where the glass is touched on or off (`tn_touch_mark`), so a host's server can show it while a screen is filmed. A slide that is written straight onto the glass puts the ring away as it starts, and a page kept with the ring in its picture has that place drawn again.

### Fixed

- A `bar` that stands up (taller than it is wide, in a free box) follows the finger up and down. It was read from left to right whichever way it stood, so a touch on a thin upright one set it to nothing or to everything.
- A `guard` on something inside an alert's own `node` asked its question under the alert, where nobody could see or answer it. It stands over the alert now.
- A lit glass answers touches at night. With a night whose `"awake"` level is under 100, the layer that takes the touch which wakes a resting glass stayed in the way all night, so from the night's first minute nothing on the page could be tapped: every touch only "woke" a glass that was already awake. It now takes a touch only while the glass is resting, off or switched off. Seen on a Waveshare 4 inch panel, whose buttons stopped at 22:30.
- Date labels update when the displayed date changes, eliminating repeated partial refreshes on e-paper. Clocks still update each minute.
