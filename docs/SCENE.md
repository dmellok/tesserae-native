# Scene format, version 0

A scene is one JSON document. It says what is on each page and which values it shows. It does not say where the values
come from: the host (a device's connection to the server, the editor, a test) sets them by key.

This is the spike's format. It will change; `"scene": 0` says so.

## The document

| Key | Meaning |
|---|---|
| `scene` | Format version. `0`. |
| `theme` | `"dark"` (default) or `"light"`. A paper glass ignores it and uses its own look: white, with black text. |
| `palette` | Optional colours on LCD, ink6 and ink16, each `"#RRGGBB"` or `"#RGB"`: `page`, `card`, `card_down`, `text`, `muted`, `line`, `accent`, `on_accent`, `border`. Mono and four-grey themes keep their defaults. |
| `accent` | Optional `"#RRGGBB"` accent for LCD, ink6 and ink16, the short form of a palette with one colour. |
| `look` | How the parts are drawn: `"soft"` (default, rounded cards), `"studio"` (neutral cards, sentence-case titles and colour on the controls) or `"os7"` (the classic Macintosh System 7, after Mosaic's look of that name: windows with title bars on the 50% desktop, and a menu bar whose titles are the pages). |
| `pixel_type` | `false` sets the os7 look in Outfit and the plain text face instead of its pixel faces. The windows, menu bar and desktop stay. |
| `scale` | Optional multiplier on every size. `1` suits a glass 480 pixels on its short side. If omitted, Studio reduces the scale of dense grid pages so that controls fit. Detail windows and free layouts use the usual scale. |
| `pad` | Space around a page, in design pixels. Default 16. |
| `icons` | `"regular"` draws every icon in the lighter weight; `"bold"` (default) suits paper and small sizes. |
| `dots` | `false` leaves out the row of dots that says which page this is, for a scene that draws tabs of its own (a node with `"opens": "<page id>"` turns to any page). |
| `slide` | `false` makes a page take the place of the last at once: no slide between pages and no rise as one comes up. For a scene with tabs of its own, where a tap is a jump and not a turn of the page, and for a small processor, which draws both pages for every step of a slide. Paper never slides. `scenes/cut.json` is two pages with tabs. |
| `sheet` | `false` leaves out the screen's own sheet. A lit glass has one, pulled down from its top edge (a finger that comes down in the top sixth of the glass and goes a tenth of its height down) and pushed back up, or put away by a tap beside it: the screen's panels to choose from (`_panels`, a list of `{id, name}` the server sets, with `_panel` the one that is up; one row of keys, which scrolls across when there are more than fit, the last cut by the edge, with the one that is up in view; a wide glass, 720 design pixels or more, lays them in up to three rows instead while that keeps its column no more than 100 design pixels taller than the other and leaves 64 of the page below the sheet), how bright the glass is, and what the host says of itself (the value `_sys`, an object of names and words). A wide glass has it in two columns, the panels and the host's words on the left and the light and the touch on the right; a narrow one has one column, the panels last. It is in Tesserae's own colours, dark over a dark scene and light over a light one, whatever the scene's theme. A card under the light says how firm a touch is taken (Light, Normal, Firm) and has a switch, Show touches, for the ring where the glass is touched. A choice is sent as an action: `_panel` with the panel's id, `_light` with the level (10 to 100), `_touch` with `"light"`, `"normal"` or `"firm"`, `_touch_ring` with true or false. `_name` is the screen's name at its head, and beside it, on a host that can start again, a Restart key: the first tap only asks (the key goes red and says to tap again, and goes back by itself after 4 seconds), the second starts the host again. The host does that itself; nothing is sent to the server. A tap on the mark at its foot turns the host's words into `_credits`, a list of names the server sets, rolling by; another tap brings the words back. |
| `light` | How bright a hand has set the glass on that sheet, 10 to 100: a share of what `rest` allows. The server keeps what `_light` sent and gives it back here. |
| `touch` | How firm a touch is taken, as a hand set it on that sheet: `"light"` or `"firm"`; anything else, or none, is Normal. Normal leaves the touch as the host made it (10 px before a scroll, 50 px before a swipe, 400 ms before a hold). Light takes three fifths of those distances and three quarters of the time, Firm eight fifths and seven quarters, and the pull that brings the sheet and a finger reading along a graph go by the same share. The server keeps what `_touch` sent and gives it back here. Paper ignores it. |
| `touch_ring` | `true`: the ring where the glass is touched shows, as a hand set it on that sheet. The server keeps what `_touch_ring` sent and gives it back here. It is the person's own: the server's Demo turns the ring on with the value `_touch_mark`, and the ring shows while either is on. |
| `alarm` | A time at which the glass rings; see "Timers and the alarm". |
| `pages` | A list of pages. Each has an `id`, a `root` node, `hidden: true` for a page with no dot that no swipe lands on (the page a resting glass shows, or one only a value or a tile turns to), and optionally a `title` (its name in the os7 menu bar and at the top of a detail page), `title_bind` (a detail page named by a value), `detail: true`, a `pad` of its own and a `background`. |
| `background` | Optional key of a picture every page stands on; a page may name its own. |
| `data` | Values shown until the host sets a key. Also what the preview's value controls are made from. |
| `rest` | When a lit glass goes dim; see "Rest". |
| `page_bind` | The page follows a value; see "A page that follows a value". |
| `pin` | The scene's code, a string of figures: what a `guard` of kind `pin` and the `lock` ask for. See "Guards and the lock". |
| `lock` | When the glass takes no touches; see "Guards and the lock". |
| `alerts` | What is shown over every page while a value is on; see "Alerts". |

Sizes are design pixels: one design pixel is one glass pixel when the glass is 480 pixels on its short side, and
scales with it otherwise.

## Nodes

Every node has a `type`. A type the renderer does not know is left out, so an older device still draws the rest.

### Layout

| Type | Keys | Meaning |
|---|---|---|
| `grid` | `cols`, `rows`, `gap`, `children` | Equal cells. A child may carry `span: [cols, rows]`, and `at: [col, row]` to name its cells; without `at` it takes the first free cells it fits. |
| `row`, `col` | `gap`, `align`, `cross`, `children` | Children side by side, or stacked. A child may carry `grow`. |
| `card` | `label`, `icon`, `gap`, `align`, `cross`, `children` | A plain card around other nodes. |

| `stack` | `children` | A live stack: several nodes in one place, of which one is seen. A child may carry `"while": "<key>"` (with `is`): it is in the running only while that value is on. The first child in the running is shown; a child with no `while` is always in the running, so the last of them is what the place shows when nothing is going on. Nothing around the stack moves when it changes. It fills its place (in a free box, the `x`, `y`, `w`, `h` it is given, or the whole box), and every child is set to fill the stack: a child's own `x`, `y`, `w` and `h` are not read. With several going on at once, dots at the side say so and a tap on them turns to the next. `"settle"` is how many seconds a tile stays once it is shown (30 on paper, 0 on a lit glass), so values that come and go do not make paper print again and again; a tap on the dots is not kept waiting. |

`align` places the children along the container's flow and `cross` across it: `start`, `center`, `end`, and for
`align` also `between`, `around` and `evenly`.

`"scroll": true` on a `row`, a `col`, an `each`, a `list`, or a `box` with a `layout` lets it hold more than fits:
the rest is reached with a finger. On a lit glass it follows the finger, runs on when let go and springs back at its
ends. Nothing moves on paper: there a swipe turns to the next windowful at once, and a mark at the edge says how far
through one is. Nothing in it is squeezed to fit: a child is as long as it says (`w` in a row, `h` in a column), a
card in a column as high as what it holds, and a card in a row that says nothing two fifths of the window, so the
third shows there is more. `"snap": "start"` or `"center"` brings a child to rest there when the finger lets go, one child for each swipe however fast it is. A
scrolling `each` or `list` shows up to 30 items unless `max` says otherwise, and takes the room that is left where
it stands (or its own `h`, in a row its `w`). A bar, a dial or a colour strip inside keeps the finger that starts on
it. `scenes/scroll.json` has a list of rooms, a list of things to do and a strip of tiles.

### Parts

The components below are whole cards with their layout fixed. A card can also be put together from parts, laid out
with `row`, `col`, `align` and `cross`, so a layout the renderer has no component for is a matter of the scene and not
of new firmware. `scenes/composed.json` builds a music card this way.

| Type | Keys | Shows |
|---|---|---|
| `text` | `text` or `bind`, `style`, `muted`, `align` (`left`, `center`, `right`), `roll`; or `until`, `since`, `clock_of` with `now`, `unit`, `format`, `prefix` | A line of text. With `"roll": true` a line too long for its place rolls round on a lit glass, at a reading pace (each second four fifths of its line height, at least 2 seconds round), and ends in dots on paper. `style` is `caption`, `label`, `body`, `strong`, `title`, `number` or `hero`. With `until`, `since` or `clock_of` it writes a time a value holds against the glass's own clock: see "Times a value holds". |
| `icon` | `icon`, `size`, `muted` | An icon. |
| `key` | `icon`, `size`, `action`, `value`, `do`, `hold`, and `bind` with `icon_on` | A round key that sends `action`. With `bind`, it shows `icon_on` while the value is on or `"playing"`. With `do` it changes that at once and `action` goes with the new value, as on a `box`; with `value` and no `do`, with that. `"hold": true`: a finger has to stay on it, and a tap does nothing, `do` included. |
| `bar` | `bind`, `min`, `max`, `size`, `color`, `track`, `ends`, `action` with `step`, [`preview`, `power_key`, `times`](#room-controls) | A bar filled to a value. Its ends are round (square in `os7`); `"ends": "square"` squares them, track and fill alike, standing or lying (any other value keeps the round ends). `radius` is not read on a bar. With `action` it takes a finger and sends the new number. Given more height than width (in a free box) it stands up and fills from the foot, and the finger is read up and down. With `of` it goes on by itself: `bind` is how far something was, in seconds, when it was read, `of` a key holding the whole, `since` a key holding when it was read (unix seconds or an ISO 8601 time) and `running` a key that is on (or `"playing"`) while it goes on. Between the house's words a lit glass counts a second at a time; paper shows where it stood. A record's progress is `{"type": "bar", "bind": "pos", "of": "length", "since": "pos_at", "running": "playing"}`. `"thumb": {"w": 12, "h": 12, ...}` draws a thumb where the value is, with a box's look (`fill`, `fill_to`, `grad`, `border`, `border_width`, `radius`, `shadow`); `w` and `h` are its size as it lies on the glass, and it may be wider than the bar. Its middle stops half a thumb short of each end, and a finger holds it by its middle. Give the bar a `color` equal to its `track` for a thumb on a plain groove. |
| `space` | `grow` | Empty room that takes what is left. |
| `graph` | `history`, `history2`, `kind` (`line`, `area`, `step`, `bars`), `range`, `unit`, `precision`, `base`, and `series`, `stacked`, `axes`, `grid`, `legend`, `scrub` | History as a line or bars. `history2` is a second series drawn behind the first; `range` writes the highest and lowest beside it; `base` draws a line under it. With `series` it draws several, with times along its foot, a scale, a legend and a finger to read it with: see "Graphs". The `chart` card takes all of these too. |
| `heatmap` | `bind`, `rows` (7), `gap`, `radius`, `color`, `empty` | A grid of squares, each as dark as its number is large: a year of days. Bound to a list of numbers, or a list of lists (weeks of days), read column by column. Five tones between `empty` and `color`. |
| `stepper` | `bind`, `action`, `min`, `max`, `step`, `unit`, `precision`, `size`, `style` | A number with a large key either side. A tap shows the new number at once and sends it. |
| `segments` | `bind`, `action`, `size`, `options` | A few choices side by side, the one in force filled. An option is a string or `{label, value, icon}`. |
| `hue` | `bind`, `action`, `size`, `saturation` (100), `kind: "warmth"` with `min`, `max` (kelvin), or [`kind: "wheel"`](#colour-wheel) | A strip of every hue with a knob to drag. Bound to a hue in degrees or to `[hue, saturation]`; where the finger lifts it sends `[hue, saturation]`. As a warmth it runs from warm light to cool and sends a number of kelvin. |
| `dial` | `bind`, `action`, `min`, `max`, `step`, `precision`, `start` (135), `end` (45), `width` (12), `color`, `track`, `knob` | A ring with a knob a finger takes round: a thermostat, a volume, a dimmer. Whatever else shows the value follows the finger; where it lifts the number is sent. |
| `entry` | `bind`, `action`, `kind` (`text`, `number`, `pin`), `hint`, `title`, `icon`, `max`, `size`, `w` | A field to type in. It shows the value under `bind`, or its `hint`. A tap brings keys up over the page: letters, with figures and signs behind `123`, or a pad of figures for a `number` or a `pin`. The key with the tick writes what was typed under `bind` and sends `action` with it (a string, or a number for `number`); the cross, or a touch beside the keys, puts them away with nothing sent. A `pin` is shown as dots, is sent with `action` and is never kept as a value; with `max` it is sent as its last figure goes in. `title` is what stands over the keys (the `hint` if there is none). |

A bound `text` shows a number with `precision`, `prefix` and `unit`. A `text` with `"time"` says the time or the day and keeps it:
`"24"` or `"12"` (the time), `"date"` (Wednesday 2 December), `"weekday"`, `"day"` (2 December), and the parts by themselves for a clock of cards: `"hour"`, `"minute"`, `"day-number"`, `"weekday-short"` (Wed), `"month-short"` (Dec). With `"flip": ms` such a text closes to its middle and opens again on the new figure when it changes, as the leaves of a flip clock fall. When the page comes up each such card turns through a few earlier figures to the one it should show (`"flip_start"`: how many, 4 by default). A `key` with `label` carries a word under its icon
and is a rounded bar; `hold: true` on a `key` or a `box` sends its action on a long press only.

A rolling text (`"roll": true`) keeps to the top of its place; it is not centred in its height. Its place must be at
least one line high in the face it is set in, or a line that fits across rolls upward out of sight instead, and is
blank much of the time. One line is about 1.2 times `font_size` for `regular`, `semibold`, `display`, `pixel` and
`pixel-bold` (24 at 20, 29 at 24, 38 at 32), 1.25 times for `outfit` and `condensed`, and 1.4 times for `dot` (28 at
20, 34 at 24). Give a rolling text in a face of its own an `h` of that much: without `h` its height is the line of the
style it was made in (`body` unless `style` says otherwise), not of its `font_size`.

### Room controls

[Room controls](../scenes/room-controls.json) uses local values for a lamp, a fan and a playback bar.
All five options below are opt-in. The scene needs no device credentials.

#### Colour wheel

```json
{"type": "hue", "kind": "wheel", "w": 220, "h": 220, "size": 14,
 "bind": "colour", "action": "colour.set"}
```

The wheel reads and sends `[hue, saturation]`. Red is on the right, green at the upper left and blue
at the lower left. Hue increases counterclockwise in degrees. Saturation runs from 0 at the white centre
to 100 at the rim. A press in a transparent corner leaves the wheel alone. A drag past the rim keeps
saturation at 100. Lifting sends one pair of integers. Brightness stays on its own control.

The disc fits the shorter side of its box. Leave room around it for the knob, whose diameter is
`size` plus 12 design pixels. Each wheel keeps up to 144 KiB of pixel data while its page is built. On paper the
wheel is drawn with an edge, but its hues are greys there: use `segments` to choose a colour on paper.
A smaller texture is tried when memory is short. Use the hue strip on memory-constrained boards.

#### Level and speed

```json
{"type": "bar", "bind": "speed", "action": "speed.set", "preview": true, "power_key": "fan"}
```

- `preview` on a lit glass updates numeric `text` nodes bound to the same key as the finger moves.
  The scene value stays at the last committed reading until release. A cancelled drag restores the reading
  and sends nothing.
- `power_key` names a separate switch. While off, the bar rests at `min` and keeps the last bound level
  for when the switch comes back on. Changing the switch alone sends no level action. Display the switch
  state separately when a text label should say “Off”.

These options apply to level bars without `of`. A bar with an `action` still sends just once on release.

```json
{"type": "icon", "icon": "fan", "motion": {"kind": "spin", "bind": "fan",
 "speed_key": "speed", "period": 3000, "period_at_100": 600}}
```

`bind` still starts and stops the spin. `speed_key` names a separate percentage, clamped to 0–100.
The period interpolates linearly from `period` to `period_at_100` in milliseconds per turn, with a
100 ms minimum. Here 50% gives 1800 ms per turn. Changes keep the current angle. A missing or nonnumeric
speed uses `period`. Without `period_at_100` the period stays constant. The spin stays still on paper.

#### Playback time

```json
{"type": "bar", "bind": "position", "of": "duration", "since": "updated",
 "running": "playing", "times": true}
```

`times` adds an elapsed / total caption below a progress bar. Allow space for an 8-pixel gap and one
caption line in the parent. The caption follows the existing playback clock, including pause and the
end of the track. Each time gains an hour field at one hour. The caption clears when the position
is missing or negative, or the duration is missing or nonpositive.

### Times a value holds

A `text` may bind a time (unix seconds, or an ISO 8601 time such as `"2026-12-02T10:30:00+11:00"`) and write it
itself, so a countdown keeps moving between the house's answers. It is written again each time the glass's clock turns
a minute, on paper as well as on a lit glass, as a `text` with `"time"` is; a paper glass that sleeps shows it as it
stood when it last woke.

| Key | Writes |
|---|---|
| `"until": key` | Minutes until that time: `14 min`, and over an hour `1 h 20 min` (`2 h` on the hour). `Now` once it has come, or the word in `now`. |
| `"since": key` | Minutes since that time: `3 min ago`, `1 h 5 min ago`. `just now` under a minute, or the word in `now`. |
| `"clock_of": key` | That moment in the glass's own time, as `format` says (default `"H:mm"`). |

`unit` takes the place of ` min` (`"unit": "m"` writes `14m`, `1 h 20m`). `prefix` goes before what is written
(`"prefix": "in "` writes `in 14 min`), but not before the `now` word. The minutes are whole minutes, counted from the
start of the glass's present minute and rounded down. In `format`, `H` and `HH` are the hour of 24 (`9`, `09`), `h`
the hour of 12, `mm` the minutes, `a` am or pm, `ddd` the day (`Wed`), `D` the day of the month, `MMM` the month
(`Dec`); every other character is written as it is, so a word such as `at` in a format is read as `a` and `t`. An ISO
time with no zone is a time of the glass's own day; one with `Z` or an offset, and unix seconds, are moved into the
glass's zone. A value that is missing, `null` or not a time writes the node's `text`, or nothing.

They work inside `each` with `$` paths: `{"type": "text", "until": "$.estimated", "text": "--"}`.
`scenes/live-time.json` has all three, alone and in a list of departures.

### A hold

What a tap does belongs to each component. Any node may also say what a finger that stays on it does:
`"hold": {...}` with any of `action` (and a `value`), `put` with `from`, and `opens`, done in that order. The tap
that would follow as the finger lifts is not sent. `"hold": {"opens": "lamp"}` on a light's tile shows the page with
its colours. With `"mark": true` the node carries a small grip at its foot, so it can be seen that there is more
under it. (`"hold": true` on a `key` or a `box` is the older form: its own action, on a long press only.)

### Done on the glass

`"do"` on any node is what a tap changes at once, without waiting for the house to answer: a source selector, a plus
and a minus, tabs of the scene's own. It is one of these or a list of them, each naming a value with `set`:

| Form | Does |
|---|---|
| `{"set": key, "to": value}` | Sets that value. |
| `{"set": key, "by": n, "min", "max", "wrap"}` | A step up or down, kept between `min` and `max`, or round again with `wrap`. |
| `{"set": key, "cycle": [a, b, c]}` | The next of a few, and the first after the last. |
| `{"set": key}` | On to off, off to on. |

On a `box`, a `polygon` or a `key` with an `action` and no `value` of its own, the action is sent with the new value,
so the house hears what the glass already shows; its next value for the key confirms or corrects it. `do` may stand
inside a `hold` as well.

A `box` with `bind`, `is` and a `value` that is the same as its `is`, and an `action`, is one of a set (a letter among
letters, a speed among speeds): the tap sets that value on the glass as well, so it is lit as the finger lifts and
not when the house answers.

### Said by a value

`"map"` on a node looks what it says up from a value, where two nodes with `when` and `unless` would otherwise be
needed for every ON and OFF:

```json
{"type": "text", "map": {"bind": "door", "text": {"on": "LOCKED", "off": "OPEN"}, "color": {"on": "accent", "off": "muted"}}}
```

`text` is for a `text`, `icon` for an `icon`, `color` for the colour of either (or of a `line` or an `arc`) and
`fill` for the ground of a `box`. A value is looked up as it is written (`"playing"`, `"42"`, `"true"`); failing that
as `on` or `off`; failing that under `else`. `bind` may be left out where the node has one of its own.

### One for each item

`each` draws a node once for every item of a list, so a list can look like anything:

| Type | Keys | Is |
|---|---|---|
| `each` | `bind`, `item`, `max` (6), `layout` (`col`, `row`), `gap`, `empty`, `place` | `item` is a node, built once per item of the list under `bind`, stacked or side by side. `empty` is a node shown when the list has nothing in it. |

Inside `item`, `$` is the item: `"bind": "$.title"`, `"fill": "@$.color"`, and `"bind": "$"` when the items are plain
strings or numbers. An item in a column needs a height, and in a row a width. `scenes/lcd-agenda.json` draws a day's
events this way.

With `place` the items stand freely instead of in a row or column. Give the each a width and height
(the whole box by default) and each mark a size. The point names the middle of the mark.

* `"place": {"x": "$.east", "y": "$.down"}` measures design pixels from the top left.
  Add `"percent": true` for numbers from 0 to 100 across and down.
* `"place": {"bearing": "$.angle", "distance": "$.km", "range": 50}` measures clockwise degrees
  from north, from the middle out to half the shorter side. Distance and range use the same units.
* Each number can be a constant or a path into the item. A missing number, a point outside the box
  or a distance outside zero to a positive range leaves the mark out. `empty` still means an empty list.
* Add `"ease": 400` inside `place` to move over 400 ms on a lit glass (at most 5000).
  Positions follow list order while the count stays the same. Paper takes the new position at once.
  On the item, `"turn": {"bind": "$.heading", "max": 360, "wrap": true}` turns a north-facing
  mark to its heading. See `scenes/radar.json`. Older renderers stack the marks.
* Give `place` a stable, unique string or numeric identity with `"by": "$.flight"`. Now a flight
  keeps its position across a reorder or a change of count and eases to the new one. With
  `"fade": 800` in the same object a new item fades in and an old one fades away over 800 ms
  (up to 5000). With easing, a new item rises 12 design pixels into place. The first list
  draws settled. On paper all changes print immediately. A departure needs a temporary
  snapshot of the item. If it cannot fit, the item leaves immediately.
  Add `"fade_out_first": true` inside `place` to clear departing labels before arrivals
  start to fade in. Each phase takes `fade` milliseconds. Without a departure there is
  no wait. Items that keep their identity still move straight away.
* A coordinate can also be a list, one entry per place. For example,
  `"place": {"x": [90, 260, 260], "y": [100, 50, 150], "by": "$.flight", "ease": 600, "fade": 800}`.
  To give the leader a larger painting, put its node in `item` and the second and third
  nodes in `"following": [node, node]` on `each`. A missing slot uses `item`. The slots
  stay in reading order and each gets its own `$`. Give each painting its own picture key.
* To fill the page with a shorter list, put `"layouts": [{"max": 1, "x": [380], "y": [220]}]`
  on the `each`. The first entry whose `max` covers the number shown supplies positions
  instead of the corresponding `place` coordinates. Its optional `items` array gives nodes
  starting with the **first** place. Missing nodes use the usual `item` and `following`.
  Put smaller counts first. Without a match, or on an older renderer, the original
  arrangement stands. With `by` and `ease` a retained item also eases a proportional
  size change around its centre on lit glass. Give a picture and a caption separate
  placed lists if they need different centres or a separate fade.
  An empty list still uses `empty`. See `scenes/flock.json`.

For an editor, `tn_node_rect` and `tn_node_at` (`tn.h`) say where a node is and which node is under a point, a node
being named by its path of child indexes from the page's root.

### Free drawing

On `text`, `"tabular": true` gives digits the same width and keeps other letters proportional.
On two and six inks it also prints the glyphs with solid edges. Use it for aligned times and counts.
`parchment` is warm cream on a lit screen and white on paper. `ink` is dark brown and prints black.
A node can replace individual free drawing colours on paper, for example
`"color": "#AAB4B2", "paper": {"color": "#FFFFFF"}` for a caption on black.

For a page that should look like neither built-in look: a `box` has a look of its own and places what is in it by
coordinates. `scenes/walkman.json` is a cassette player drawn this way, and `scenes/walkman-paper.json` the same in
four greys.

| Type | Keys | Is |
|---|---|---|
| `box` | `children`, `pad`, `clip`, `layout` (`free`, `row`, `col`), the look below, and `action` with `value`, `bind` with `is`, `down`, `on` | A rectangle, a circle (`radius: "full"`), a key, or nothing to see at all: with an `action` and no fill it is a place to tap over a picture. |
| `ellipse` | `w`, `h`, `fill`, `border`, `border_width`, `fill_opa`, `border_opa`, `action`, `bind`, `toggle`, `on`, `down` | A flat ellipse inscribed in a rectangular touch region. Equal sides make a circle. |
| `line` | `line_opa`, `points` (`[[x, y], ...]`), `width`, `color`, `rounded`, `spin`, `turn` | A line through points. |
| `arc` | `start`, `end` (degrees, 0 to the right, clockwise), `width`, `color`, `rounded`, `track`, `bind` with `min`, `max`, `spin`, `turn` | Part of a ring. With `bind` it fills as far as the value, over `track`. |
| `polygon` | `points` (up to 24), `fill`, `fill_opa`, `border`, `border_width`, `down` (`{fill}`), `action`, `value`, `do` | A filled outline through points, in design pixels from its own corner: a pointer, a tab, a chevron. It may turn inward. Filled flat. |

The look of a box: `fill`, `fill_to` with `grad` (`v`, `h`, or `radial`: from the middle out, with `grad_at: [x, y]`
in percent for where the middle is and `grad_size` for how far it spreads) for a gradient, `fill_opa` (percent),
`fill_to_opa` (percent, with `fill_to` and a `v` or `h` `grad`: the colour thins or thickens along the way, from
`fill_opa` at the start to this at the end, so one box shades a picture where a stack of faint ones did),
`border` with `border_width` and `border_opa` (percent), `radius`, `color` (of the text and icons in it), `shadow` (a colour) with `shadow_x`,
`shadow_y`, `shadow_blur`, `shadow_opa`, and `glow` (a colour) with `glow_size`, `glow_opa`, `glow_spread` for light
around it. Each `_opa` is a percent from 0 to 100: more is taken as 100 and less as 0. `cut` cuts the corners instead of rounding them: a number for all four, or `[top-left, top-right,
bottom-right, bottom-left]`; a cut box is filled flat, throws no shadow or glow, and does not clip what is in it to
the cut. `down` is an object of the same keys for while a finger is on it, and `on` for while the
value of `bind` is on (or equals `is`); both also take `move: [x, y]`, so a key can go down. `"ease": ms` on the box makes those
changes of look take that long on a lit glass. With `toggle: true` a
box with `bind` and `action` is a switch: a tap flips the value at once and sends `action` with the new state. A colour is `"#RRGGBB"`, `"#RGB"` or
a name from the theme: `page`, `card`, `card_down`, `text`, `muted`, `line`, `accent`, `on_accent`.

In a free box (the default `layout`) each child takes `x`, `y`, `w`, `h`: a number is design pixels, `"40%"` a share
of the box, `"content"` its own size. `anchor` says what `x` and `y` are measured from: `top-left` (default), `top`,
`top-right`, `left`, `center`, `right`, `bottom-left`, `bottom`, `bottom-right`.

Any node, anywhere, also takes:

| Key | Meaning |
|---|---|
| `font`, `font_size`, `letter_space`, `color` | The face (`regular`, `semibold`, `display`, `outfit`, `pixel`, `pixel-bold`, `dot`, `condensed`, `chicago`), its size in design pixels, and the colour of its text. The pixel faces are sharp at multiples of 16. `chicago` is the old Macintosh's system face, pixel for pixel: set it at 15 (or 30, 45) on a glass at a whole multiple of the design size, and with `"scale"` chosen so that it is, every pixel of it is whole. |
| `accent` | `"#RRGGBB"`, or `"@key"` for a colour held as a value (a lamp's own colour; the page's accent stands while there is none): this node, and what is in it, drawn with an accent of its own instead of the page's. What is written on the accent turns black or white to be read on it. Mono and four-grey themes keep their defaults. |
| `when`, `unless` | A key: the node is there only while its value is on (or equals the node's `is`), or only while it is not. On is `true`, a number other than 0, or the string `"on"`, `"true"` or `"playing"`. `is` may be any JSON value, a string most often (`"is": "heat"`); it must equal the value exactly, in type and in case. |

`blink` on any node flashes it: `{"period": ms, "on": ms, "delay": ms, "low": percent, "bind": key}` shows it for `on`
of every `period` and at `low` opacity (0 by default) for the rest. With `"smooth": true` it breathes: down to `low` and up again, eased. `delay` sets one node behind another, so a row of
them chases. `drift` moves a node to and fro: `{"x": px, "y": px, "period": ms, "delay": ms, "back": true}`, eased, and
with `"back": false` it starts again from where it began. With `bind` either runs only while the value is on (`true`, a
number other than 0, `"on"` or `"true"`; not `"playing"`, and there is no `is` here). Neither runs on paper. The defaults: `period` 1000 (40 at the least), `on` half the period, `delay` 0, `low`
0, `smooth` false; `x` and `y` 0 (design pixels), `back` true, when it takes half the period out and half back.

`motion` on any node, an icon most of all, makes it move on a lit glass: `"spin"` (a fan, a wait), `"pulse"` (it
swells and settles), `"beat"` (twice, as a heart), `"swing"` (to and fro about its middle), `"shake"` (a bell: a
rattle, then still), `"bounce"` (up and down again, then still) or `"float"` (a slow rise and fall). As a word it
runs always. As `{"kind": "spin", "bind": key, "is": value, "period": ms, "delay": ms}` it runs while the value is on
(or equals `is`) and stands as it was drawn while it is not: a fan that turns while the fan is on. It stands still
on paper. `scenes/motion.json` shows them all. How far each goes, and its `period` when none is given (100 at the
least):

| Kind | Period | Movement |
|---|---|---|
| `spin` | 1600 | One whole turn clockwise about its middle. [`speed_key` and `period_at_100`](#level-and-speed) vary the period with a percentage. |
| `pulse` | 1800 | Grows to 114% (scale 256 to 292) and back; it never shrinks below its size. |
| `beat` | 1200 | Two swells in the first 40% of the period, to 119% and then 111%, then still. |
| `swing` | 2400 | Turns 14 degrees either way about its middle. |
| `shake` | 2200 | Four swings of up to 20 degrees either way, dying away over the first half, then still. |
| `bounce` | 1500 | Up 10 design pixels and down again in the first 60%, then still. |
| `float` | 3200 | 4 design pixels either way, down first, smoothly. |

`spin` on a `line` or an `arc` turns it while a value is on (or equals `is`): `{"bind": key, "is": value, "period":
ms, "origin": [x, y], "reverse": false}`, one turn in `period` (3000 by default). A line turns about `origin`, an arc
about its centre. Nothing turns on paper. `spin` needs `bind`: without one an arc stands still, and a line is not
drawn at all. For a line or an arc that always turns, use `"motion": "spin"` (about the middle of its box) or bind
`spin` to a key that is always on.

`turn` stands a node at an angle instead of spinning it. By a value: `{"bind": key, "min": 0, "max": 100, "from":
-135, "to": 135}` (degrees, clockwise, added to how it is drawn), for the needle of a dial or a knob that turns with
its level; `"wrap": true` for a compass, which then goes the short way round. By the clock: `{"time": "hour"}`,
`"minute"` or `"second"`, for a hand drawn pointing at twelve; with `"sweep": true` the second hand glides and does
not tick. A `line` turns about `origin`, an `arc` about its centre, and any other node (an icon, a box, a picture)
about its middle. On paper it is set where it belongs and does not swing.

A colour may also be a value: `"@cover.accent"` is the `accent` of the value held under `cover` (any path will do), and `"@key"` a value
that is itself a colour. It is followed as the value changes, with a short fade on a lit glass, so a page can take the
colours of an album's cover as each record starts (`scenes/lcd-cover.json`). A `bar` takes `color` and `track` for
this. `"palette_bind": "<key>"` on the document puts such a value's colours into the theme as well, for the parts that
are built from it; the page is built again once the fade is over.

Six-colour paper (the kind sold as Spectra 6) prints black, white, yellow `#FFFF00`, red `#FF0000`, blue `#0000FF`
and green `#00FF00`. A colour that is one of those prints solid. Any other is a fine regular weave of the inks around
it: an orange is red and yellow, a grey black and white. Large flat areas of a woven colour print well; small text and
thin lines are best in a solid ink, black or white above all. On this paper a scene's `palette`, its `accent` and a
node's own colours hold as they do on a lit glass (the page stays white and its text black unless the palette says
otherwise; the accent is red unless the scene names one), muted text is plain ink, and nothing moves. Such a glass
takes many seconds to print, so a page for it should need few changes. `scenes/colour-paper.json` shows the inks and
some woven colours.

Grayscale targets are `ink2` (1 bit), `ink4` (2 bits) and `ink16` (4 bits, including the reTerminal E1003).
LVGL composites in L8. Luma is `(77R + 151G + 28B) >> 8`. Output rounds to the nearest of 2, 4 or 16
evenly spaced levels. The E1003 has solid steps from `#000000` through `#111111` to `#FFFFFF`.
Its default `"glass":"clean"` uses GC16 for full and partial updates. Fast touch previews are optional.
Mode 5 (`quick`, `quick-only`) has unverified tonal fidelity and A2 (`quickest`, `quickest-only`) is
binary. Grayscale edits settle with GC16. The preview shows the settled frame.

`text` and `icon` take `text_opa`. A `button` takes box fill, border, radius and `down` paint.
A `toggle` takes `track_style` and `thumb_style`, each a box paint with optional nested `on` paint.
Use `track_style` and `fill_style` for the two parts of a `slider` or `bar`.
A `box`, `ellipse`, `button`, `toggle` or `bar` takes `disabled` (boolean) or `disabled_bind` (key)
and `disabled_style` for its own surface. This disables that touch target. Children with their
own actions remain independent.

### Components

| Type | Keys | Shows |
|---|---|---|
| `value` | `label`, `icon`, `bind`, `unit`, `precision`, `caption` or `caption_bind`, `history` | A large number, with an optional line of history under it. |
| `gauge` | `label`, `icon`, `bind`, `unit`, `min`, `max`, `precision` | A number inside an arc. |
| `toggle` | `label`, `icon`, `bind`, `action`, `on`, `off` | An on/off state. A tap flips it at once and sends `action` with the new state. |
| `clock` | `label`, `icon`, `hours` (`"24"` or `"12"`), `date`, `caption_bind`, `style` | The time, and the date under it, on a card. The time is set in the look's figure face at one of six sizes (112, 96, 80, 66, 54, 44) chosen by the card's width only, never smaller than 44, so a narrow or short card clips it; `color` tints it, but `font`, `font_size`, `letter_space` and `align` are not read. With `"style": "text"` it is the time alone, a line of plain text with no card: it takes `font`, `font_size`, `color`, `letter_space`, `align`, `muted`, `flip` and `flip_start` as a `text` does, follows `hours`, is written again each minute, and is set as a `number` when neither `font` nor `font_size` is given (`font_size` alone sets it in `regular`, as on any node). It is the same as a `text` with `"time": "24"` or `"12"`. |
| `list` | `label`, `icon`, `bind`, `max`, `action` | Rows from a list. An item is a string or `{text, detail, icon}`. With `action`, each row has a box to tick (`{text, id, done}`) and a tap sends `{"id", "done"}`. |
| `chart` | `label`, `icon`, `bind`, `unit`, `history` | A line of history filling the card, with the latest value. |
| `button` | `label`, `icon`, `action` or `page` | Sends `action`, or shows page number `page`. |
| `slider` | `label`, `icon`, `bind`, `unit`, `min`, `max`, `step`, `action` | A level and a bar to drag. Sends `action` with the new number where the finger lifts. |
| `climate` | `label`, `icon`, `bind`, `target`, `unit`, `step`, `min`, `max`, `action` | The temperature now, and a setpoint with a key either side. Sends `action` with the new setpoint. |
| `media` | `label`, `icon`, `bind`, `title`, `artist`, `art`, `action`, `action_next`, `action_previous` | What is playing, and three keys. `bind` is the state (`"playing"` or true). |
| `weather` | `label`, `icon`, `bind`, `unit`, `condition`, `forecast`, `sky` | Temperature, the condition as Home Assistant words it, and up to four days of `{day, condition, high}`. With `"sky": true` the weather itself is drawn across the whole card behind them, and moves on a lit glass: a sun that glows, clouds that drift, rain, snow, fog, stars, lightning. Paper keeps the plain card. |
| `light` | `label`, `icon`, `bind`, `action`, `level`, `action_level`, `min`, `max`, `step` | A switch whose card fills when on, with a bar under its name for how much when `level` is given. Sends `action` with the new state and `action_level` with the new number. |
| `state` | `label`, `icon`, `bind`, `caption_bind` | What something is, as a word: `not_home` reads "Not home". |
| `actions` | `label`, `icon`, `bind`, `caption_bind`, `keys` | A word of state and up to five keys under it. A key is `{icon, action}`. For a cover, a vacuum, an alarm, a timer. |
| `chips` | `label`, `icon`, `bind`, `options` or `options_bind`, `action` | A few choices as tiles, the one in force filled. A tap sends `action` with the choice. |
| `print` | `label`, `icon`, `bind` (how far, 0 to 100), `state`, `remaining` (with `remaining_in`: `min`, `h` or `s`), `layer`, `layers`, `nozzle`, `bed`, `title`, `art` | A print job: how far it is as a figure and a bar, what the printer says of itself, how long is left, which layer of how many, how hot, and what is being made. Any key left out is left off the card. |
| `image` | `label`, `icon`, `bind`, `frame`, `every` | A picture, in a card or (`frame: false`) bare. The host supplies it; see "Pictures". With `every` (seconds) it is asked for again that often: a camera's still. With `"live": true` (or a number, frames a second, 5 unless said and 30 at most; a board asks no faster than it can show them) it is a camera as it is: the next picture is asked for as soon as the last has come, so the host and the road to it set the pace, and only while the picture is seen: not on another page, nor while the glass rests or is dark (see "Rest"). Paper takes a still a minute instead. |

`icon` is the name of any Phosphor icon (phosphoricons.com, 1,530 of them); the renderer carries them all in the bold weight. A scene that says `"icons": "regular"` gets the lighter weight for the common ones and the bold for the rest.

## Graphs

A `graph` with `series` draws several histories in one place, each with a name and a look of its own. `series`
takes the place of `history` and `history2`.

```json
{"type": "graph",
 "series": [{"history": "living_h", "label": "Living room", "unit": "°", "precision": 1, "average": true},
            {"history": "bedroom_h", "label": "Bedroom", "unit": "°", "precision": 1},
            {"history": "humidity_h", "label": "Humidity", "unit": "%", "axis": "right", "colour": "#4C8DF6"}]}
```

| Key of a series | Meaning |
|---|---|
| `history` | The key of the history. |
| `label` | Its name in the legend. |
| `kind` | `line` (default, or the graph's own `kind`), `area` (filled to zero or the foot), `step` (each value holds until the next: right for on and off) or `bars`. |
| `colour` | `"#RRGGBB"`, a word of the theme (`accent`, `text`, `muted`, ...) or `"@key"` for a colour held as a value. Left out, the first is the accent and the rest a set that reads on a dark glass and a light one. Grey paper uses ink, grey and dashes instead, so series stay apart. |
| `axis` | `left` (default) or `right`: a scale of its own on the right, with its lines on the left's. |
| `unit`, `precision` | For its scale, its mean and what a finger reads. Default: the graph's own. A unit that is a word (`W`, `kWh`) stands a space from the figure and is written only at the top of the scale; a sign (`°`, `%`) goes with every figure. |
| `band` | `true` shades each point's range (`min` to `max` in the history) behind the line. |
| `average` | `true` draws the mean of the points it has as a faint dashed line, with its figure in the legend (or at the end of the line when there is no legend). |

| Key of the graph | Meaning |
|---|---|
| `stacked` | `true`: the `bars` series stand on one another instead of side by side. |
| `axes` | Times along the foot and a scale at the side. Default `true` with `series`, `false` without. |
| `grid` | Lines across at the figures of the scale. Default: as `axes`. |
| `legend` | A mark and a name for each series, over the graph. Default `true` with two series or more. |
| `scrub` | Default `true` with `series`, on a lit glass. A finger on the graph puts a line where it is, a dot on each series and a small label with the time and each value; it goes when the finger lifts. A drag across the graph is the graph's and does not turn the page; a drag up or down is the page's (or a scrolling column's). A tap still reaches what the graph stands in. Paper has no touch to read with and never scrubs. |

A history may be a list of numbers, or an object that says when they were:

```json
{"points": [20.1, 20.4, null, 21.0], "from": 1764669600, "to": 1764756000, "min": [...], "max": [...]}
```

The points are evenly spaced from `from` to `to` (unix seconds, or an ISO 8601 time). `null` is a gap, and no line
is drawn across it. `min` and `max`, as long as `points`, are each point's range, for `band`. Something that is on or
off comes as 1 and 0, and suits `step`: its scale then reads "on" and "off". The times along the foot are chosen to
fit: hours for a day ("06:00 12:00 18:00"), the days' names for a week, dates beyond that, months for a year. Bars of
a day or more have their day under each. A history without `from` and `to` has no times, only the scale. More
points than a glass has room for (720) are averaged down as they come.

The times are the glass's own: the clock the host keeps, set from the server. `"tz"` in a history (seconds east of
UTC) says it outright, for a host whose clock is not yet set.

When the graph is small it keeps the lines and lets the words go: the times first, then the scale, then the legend.
A graph with only the older keys (`history`, `history2`, `kind` of `line` or `bars`, `range`, `base`) is drawn as it
always was; `kind` `area` or `step`, or any of the keys above, draws it the new way. `scenes/graph-*.json` show each.

## Pages that open from a card

A page with `"detail": true` is not among the pages a swipe or a page key turns to. It is reached from a node that
carries `"opens": "<page id>"`: a tap on that node shows the page, with its title and a way back at the top.

A detail page with `"modal": true` opens as a centered window. The close key, a tap outside the
window or a swipe back returns to the previous page. A lit display dims a snapshot of that
page when memory allows. Paper uses a high-contrast frame. On an ordinary hold that only
opens this window, `"mark": true` adds a handle that can also be tapped. Older renderers
open the same content as a full detail page.

### Opening what was tapped

One detail page can serve every item of a list. A node may carry `"put": "<key>"` with `"from": "<key or path>"`: a
tap copies that value under the key before the page opens. In an `each`, `"put": "picked", "from": "$", "opens":
"event"` puts the tapped item under `picked`, and the page shows `picked.title`, `picked.where` and so on, and may
be named by it with `"title_bind": "picked.title"`. The copy is the screen's own; nothing is sent.

A `list` card takes `put` and `opens` too: each row then opens the page with its own item.

## A page that follows a value

`"page_bind"` on the document turns the glass to the page a value names, whenever the value changes, and opens on it
when the glass first comes up. As a key (`"page_bind": "room"`), the value is a page's `id` or its number. To look
the page up from a value that is not a page's name:

```json
"page_bind": {"bind": "sun", "pages": {"below_horizon": "night", "else": "home"}}
```

The value is looked up as it is written, then as `on` or `off`, then under `else`. A value that names no page leaves
the glass where it is. A finger may still turn the page afterwards; the value only acts when it changes.

The same scene loaded again keeps the page that is up. Another panel (a scene whose `_panel` differs) opens on its
first page, or on the one its `page_bind` names, not on the page the last panel was left at. A question, a pad or the
keys of an `entry` that is up goes with the scene that asked it.

## Guards and the lock

`"guard"` on a node that a tap acts on (a `toggle`, a `button`, a `key`, a `box` with an `action`, anything with
`do` or `opens`) asks before the tap counts. `"guard": "confirm"` shows a question with two keys; `"guard": "pin"`
brings up the pad of figures and wants the scene's code. As an object it takes `kind` (`confirm` or `pin`), `title`,
`text`, `yes` and `no` (the words on the two keys), and `code` (a code of this node's own, in place of the
document's `pin`). Only on a yes, or the right code, does the node get its tap. A guard covers the whole node, so a
bar or a dial under it cannot be dragged and a hold does nothing: it is for things that are tapped.

`"lock"` on the document stops every touch from reaching the page while the glass is locked. The page is still seen
and still follows its values, and a small lock stands at the corner.

| Key | Meaning |
|---|---|
| `bind` | A key: the glass is locked while its value is on. |
| `after` | Seconds: the glass locks when nobody has touched it for that long. Only with a code, or there would be no way back in. |
| `pin` | The code that opens it, in place of the document's `pin`. |
| `title` | What stands over the pad. |

With a code, a touch on a locked glass brings the pad, and the right code opens it until it is next left alone for
`after`, or until the value under `bind` has been off and comes on again. A `do` on the glass that turns that value on
locks it at once, and one that would turn it off while the code has the glass open turns it on instead: a "Lock" key
of `{"set": "locked"}` locks the glass with one press after the code. Without a code only the value opens it.
An alert still shows over a locked glass and still takes its tap.

The code is written in the scene, which the device and the server both keep as it is. A guard and the lock are a
fence against a child's finger or a slip, not a safe. What has to be secret, an alarm's own code, belongs in an
`entry` of kind `pin`, which is sent to the house and checked there. `scenes/guard.json` shows all of this.

## Timers and the alarm

| Type | Keys | Is |
|---|---|---|
| `timer` | `key`, `label`, `icon`, `presets` (minutes, `[1, 5, 10]`), `action`, `action_done` | A kitchen timer on a card: keys that add minutes, a round key that starts and holds it, a cross that clears it. The round key stands beside the time, so it is on the card however narrow; in a card too narrow for the rest the time goes down a size or two, the round key last of all, and the largest of the keys that add are left out, never the first. It is kept as a value under `key` (`{"left": seconds, "running", "done"}`), so it goes on counting whatever page is up, `"<key>.left"` can be shown anywhere, and an alert with `"while": "<key>.done"` says on every page that it has run out. `action` is sent with the seconds it was started with (0 when cleared), `action_done` when it runs out. It counts by the glass's own clock and does not outlast a restart. |
| `picker` | `bind`, `action`, `step` (5), `size` | A time of day to set: a key above and below the hour and the minutes. The value is `"07:30"`; each touch writes the new time and sends `action` with it. |

`"alarm"` on the document rings the glass at a time: `{"at": key, "on": key, "title", "action", "snooze": 9}`. When
the glass's clock reaches the time held under `at` (`"07:30"`, as a `picker` writes it) and the value under `on` is
on (or there is no `on`), the alarm is shown over every page, and over a locked or resting glass, with **Snooze** and
**Stop**. `action` is sent with `"ringing"`, `"snoozed"` or `"stopped"`, so the house can make the noise and put the
lights on. A paper glass that sleeps between its wakes does not ring. `scenes/timer.json` has all three.

## Rest

`"rest"` on the scene dims a lit glass nobody is touching:

```json
"rest": {"after": 60, "level": 30, "off_after": 900, "wake": "hall_motion",
         "night": {"from": "22:00", "to": "07:00", "level": 5, "awake": 60}}
```

After `after` seconds without a touch the glass goes to `level` percent, and after `off_after` to dark. Between
`night.from` and `night.to` the night's own `level`, `after` and `off_after` stand in their place, and `awake` is as
bright as it gets while in use. A touch wakes it, and that touch does nothing else: a finger that finds the glass in
the dark does not also turn a lamp on. While the value under `wake` is on (somebody is in the room) it stays awake,
and an alert wakes it. A host with a backlight is told the level (`brightness` in `tn.h`); without one the picture
itself is darkened, which looks the same and saves no power. Paper does not rest.

Nobody is looking at a glass that is dark, or one that rests with the page that was up still on it: its pictures ask
for nothing. A camera keeps the frame it had, and a picture with `every` lets its asks go by. At the touch that wakes
the glass each asks once and goes on. A `page` it rests on is there to be seen, so a camera on that page plays, until
the glass goes dark.


What a resting glass shows, beyond going dim:

| Key | Meaning |
|---|---|
| `page` | The `id` of a page to show while it rests: a clock, what is playing, a picture. The page that was up comes back at a touch, and that touch does nothing else. With a page and no `level`, the glass stays at full brightness. |
| `pages`, `every` | Several page ids, turned every `every` seconds (30). |
| `switch` | A key: the house's own switch for the glass. While its value is off the glass is dark; a touch lights it for a few seconds. |
| `now` | A key: while its value is on the glass rests at once, without waiting for `after`. |
| `shift` | `true` moves the whole page a pixel or two every minute, so nothing burns into a glass that is always lit. |

`night` takes `page`, `pages` and `every` of its own, and `"bind": key` in place of `from` and `to`: it is then the
night while that value is on, whatever the clock says. `scenes/rest.json` rests on a clock and has a dark page for
the night.

## Alerts

`"alerts"` on the scene is a list of things shown over whatever page is on the glass while a value is on:

```json
"alerts": [{"while": "doorbell", "icon": "bell", "title": "Someone is at the door", "text_bind": "doorbell_where",
            "accent": "#F2A000", "for": 20, "opens": "porch"}]
```

| Key | Meaning |
|---|---|
| `while`, `is` | The value: the alert is there while it is on, or equals `is`. |
| `kind` | `"banner"` (default) across the top, or `"page"` over the whole glass. |
| `icon`, `title`, `text` or `text_bind`, `accent` | What it shows. |
| `for` | Seconds until it leaves by itself. Left out, it stays while the value is on. |
| `action`, `opens` | A tap puts the alert away, and also sends this action and turns to this page. |
| `node` | A node of the scene's own drawing, in place of the icon and the words. |
| `close` | Which touch puts it away: `"tap"` (default), `"double"` (two taps close together; one alone does nothing) or `"none"` (only `for` does). |
| `bare` | On a `"page"`: `true` leaves out the margin, for a picture that fills the glass. |

An alert that was put away comes back when its value has been off and is on again. Put away means tapped
away or left after `for`. While the value stays on, the same scene sent again, or another panel with the same
alert (`while`, `is` and `title`), does not bring it back. A panel without it does, once, when the panel with
it comes back: the value was not watched in between. So does a restart of the screen. The touch that puts it away
is the alert's alone: for a moment afterwards, and until the finger has lifted, nothing under it answers, so the
page it covered is not pressed by the same tap.

## Keys

`"keys"` on the scene says what a press of each of the device's own keys does. The names are the host's:
`left`, `right` and `refresh` on the boards there are today.

```json
"keys": {"left": {"page": "home"}, "right": {"action": "lamp.toggle"},
         "refresh": {"do": {"set": "mode", "cycle": ["day", "night"]}, "page": "next"}}
```

| Key | Meaning |
|---|---|
| `page` | Turn to a page: `"prev"`, `"next"`, `"home"` (the first), a page's `id`, or its number. |
| `action` | An action id, sent to the host as a button sends its own. `value` is what it sends with it. |
| `do` | What the press changes at once, as on a node (see "Done on the glass"). Its last value goes with `action`. |

A key may have more than one of them. `false` in place of the object is a key that does nothing. A key the scene
does not name does what it always did: `left` the page before, `right` the next, any other nothing. A host calls
`tn_key()` (`tn.h`) for a press; one that holds a key back for itself (a long hold of `refresh` for setup) does not
pass that on.

## Pictures

A bare `image` (`"frame": false`) can lift a plain ground with `"cutout": "black"`,
`"white"` or `"parchment"`. Use the same ground for the picture source and its box.
The source feathers the painted edge on this colour. The renderer makes exact ground
pixels transparent when it has room for an alpha plane. The picture still fits an older
screen as ordinary pixels. Avoid a moving background or a live camera for this treatment.

A picture is named by a key, like a value. The renderer asks its host for it at the size it will be drawn
(`image_wanted` in `tn.h`), and the host hands the pixels over in the glass's own format. The value bound to the key
is a word for which picture it is: when the host sets a new one, the picture is asked for again. So a server says a
new album cover has arrived by changing that word.

A camera that plays (`"live"` on an image) costs a small processor most of its time when it is drawn like everything
else: each frame makes everything lying over it be drawn again. A host that can write rows of pixels to its glass
itself gives `glass_rows` (`tn.h`). The camera's frames then go to the glass past LVGL, with what lies over them laid
on from a layer the renderer keeps, and the host leaves out of what it flushes the part `tn_glass_rect()` names. This
happens only while the camera is plainly in view (the page is still, nothing above the camera is see-through or
turned, no corner is rounded off); otherwise it is drawn the usual way. A scene needs to say nothing for it.

`"open": true` on an image makes a tap open it to the whole glass; a tap anywhere, or a turn of the page, puts it
away. The picture is asked for again at that size, and a camera goes on playing there. A picture that takes
another's place fades in on a lit glass; a playing camera's frames do not.

## Values

`bind`, `history` and `caption_bind` name keys. A key may also be a path into a value: `picked.title` is the `title` of
the value under `picked`, and `events.2.text` the `text` of the third item of a list. What is bound to a path follows
its value as any other. The host sets a key with any JSON value:

| Used as | Value |
|---|---|
| a number (`value`, `gauge`, `chart`) | a number; a string is shown as it is; anything else shows a dash |
| a state (`toggle`) | `true`/`false`, a number, or `"on"` |
| history | a list of numbers, oldest first, `null` for a gap; or `{"points": [...], "from", "to", "min", "max"}` (see "Graphs") |
| a list | a list of strings or `{text, detail, icon}` |
| text | a string |

On a lit glass a number counts from the value shown to the new one. On paper it changes in one step.

## Actions

A tap on a `toggle` or a `button` calls the host with the node's `action` id and a JSON value: the new state for a
toggle, `null` for a button. A toggle shows its new state before the host answers; the host's next value for the key
confirms or corrects it.
