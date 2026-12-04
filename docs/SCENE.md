# Scene format, version 0

A scene is one JSON document. It says what is on each page and which values it shows. It does not say where the values
come from: the host (a device's connection to the server, the editor, a test) sets them by key.

This is the spike's format. It will change; `"scene": 0` says so.

## The document

| Key | Meaning |
|---|---|
| `scene` | Format version. `0`. |
| `theme` | `"dark"` (default) or `"light"`. A paper glass ignores it and uses its own look. |
| `palette` | Optional colours for a lit glass, each `"#RRGGBB"`: `page`, `card`, `card_down`, `text`, `muted`, `line`, `accent`, `on_accent`, `border`. Paper keeps its inks. |
| `accent` | Optional `"#RRGGBB"` accent for a lit glass; the short form of a palette with one colour. |
| `look` | How the parts are drawn: `"soft"` (default, rounded cards) or `"os7"` (the classic Macintosh System 7, after Mosaic's look of that name: windows with title bars on the 50% desktop, and a menu bar whose titles are the pages). |
| `pixel_type` | `false` sets the os7 look in Outfit and the plain text face instead of its pixel faces. The windows, menu bar and desktop stay. |
| `scale` | Optional multiplier on every size. `1` suits a glass 480 pixels on its short side. |
| `pad` | Space around a page, in design pixels. Default 16. |
| `icons` | `"regular"` draws every icon in the lighter weight; `"bold"` (default) suits paper and small sizes. |
| `dots` | `false` leaves out the row of dots that says which page this is, for a scene that draws tabs of its own (a node with `"opens": "<page id>"` turns to any page). |
| `pages` | A list of pages. Each has an `id`, a `root` node, and optionally a `title` (its name in the os7 menu bar and at the top of a detail page), `title_bind` (a detail page named by a value), `detail: true`, a `pad` of its own and a `background`. |
| `background` | Optional key of a picture every page stands on; a page may name its own. |
| `data` | Values shown until the host sets a key. Also what the preview's value controls are made from. |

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

| `stack` | `children` | A live stack: several nodes in one place, of which one is seen. A child may carry `"while": "<key>"` (with `is`): it is in the running only while that value is on. The first child in the running is shown; a child with no `while` is always in the running, so the last of them is what the place shows when nothing is going on. Nothing around the stack moves when it changes. With several going on at once, dots at the side say so and a tap on them turns to the next. |

`align` places the children along the container's flow and `cross` across it: `start`, `center`, `end`, and for
`align` also `between`, `around` and `evenly`.

### Parts

The components below are whole cards with their layout fixed. A card can also be put together from parts, laid out
with `row`, `col`, `align` and `cross`, so a layout the renderer has no component for is a matter of the scene and not
of new firmware. `scenes/composed.json` builds a music card this way.

| Type | Keys | Shows |
|---|---|---|
| `text` | `text` or `bind`, `style`, `muted`, `align` (`left`, `center`, `right`) | A line of text. `style` is `caption`, `label`, `body`, `strong`, `title`, `number` or `hero`. |
| `icon` | `icon`, `size`, `muted` | An icon. |
| `key` | `icon`, `size`, `action`, and `bind` with `icon_on` | A round key that sends `action`. With `bind`, it shows `icon_on` while the value is on or `"playing"`. |
| `bar` | `bind`, `min`, `max`, `size`, and `action` with `step` | A bar filled to a value. With `action` it takes a finger and sends the new number. |
| `space` | `grow` | Empty room that takes what is left. |
| `graph` | `history`, `history2`, `kind` (`line`, `bars`), `range`, `unit`, `precision`, `base` | History as a line or bars. `history2` is a second series drawn behind the first; `range` writes the highest and lowest beside it; `base` draws a line under it. The `chart` card takes `kind`, `history2` and `range` too. |
| `heatmap` | `bind`, `rows` (7), `gap`, `radius`, `color`, `empty` | A grid of squares, each as dark as its number is large: a year of days. Bound to a list of numbers, or a list of lists (weeks of days), read column by column. Five tones between `empty` and `color`. |
| `stepper` | `bind`, `action`, `min`, `max`, `step`, `unit`, `precision`, `size`, `style` | A number with a large key either side. A tap shows the new number at once and sends it. |
| `segments` | `bind`, `action`, `size`, `options` | A few choices side by side, the one in force filled. An option is a string or `{label, value, icon}`. |
| `hue` | `bind`, `action`, `size`, `saturation` (100), and `kind: "warmth"` with `min`, `max` (kelvin) | A strip of every hue with a knob to drag. Bound to a hue in degrees or to `[hue, saturation]`; where the finger lifts it sends `[hue, saturation]`. As a warmth it runs from warm light to cool and sends a number of kelvin. |

A bound `text` shows a number with `precision`, `prefix` and `unit`. A `text` with `"time"` says the time or the day and keeps it:
`"24"` or `"12"` (the time), `"date"` (Wednesday 2 December), `"weekday"`, `"day"` (2 December). A `key` with `label` carries a word under its icon
and is a rounded bar; `hold: true` on a `key` or a `box` sends its action on a long press only.

### A hold

What a tap does belongs to each component. Any node may also say what a finger that stays on it does:
`"hold": {...}` with any of `action` (and a `value`), `put` with `from`, and `opens`, done in that order. The tap
that would follow as the finger lifts is not sent. `"hold": {"opens": "lamp"}` on a light's tile shows the page with
its colours. With `"mark": true` the node carries a small grip at its foot, so it can be seen that there is more
under it. (`"hold": true` on a `key` or a `box` is the older form: its own action, on a long press only.)

### One for each item

`each` draws a node once for every item of a list, so a list can look like anything:

| Type | Keys | Is |
|---|---|---|
| `each` | `bind`, `item`, `max` (6), `layout` (`col`, `row`), `gap`, `empty` | `item` is a node, built once per item of the list under `bind`, stacked or side by side. `empty` is a node shown when the list has nothing in it. |

Inside `item`, `$` is the item: `"bind": "$.title"`, `"fill": "@$.color"`, and `"bind": "$"` when the items are plain
strings or numbers. An item in a column needs a height, and in a row a width. `scenes/lcd-agenda.json` draws a day's
events this way.

For an editor, `tn_node_rect` and `tn_node_at` (`tn.h`) say where a node is and which node is under a point, a node
being named by its path of child indexes from the page's root.

### Free drawing

For a page that should look like neither built-in look: a `box` has a look of its own and places what is in it by
coordinates. `scenes/walkman.json` is a cassette player drawn this way, and `scenes/walkman-paper.json` the same in
four greys.

| Type | Keys | Is |
|---|---|---|
| `box` | `children`, `pad`, `clip`, `layout` (`free`, `row`, `col`), the look below, and `action` with `value`, `bind` with `is`, `down`, `on` | A rectangle, a circle (`radius: "full"`), a key, or nothing to see at all: with an `action` and no fill it is a place to tap over a picture. |
| `line` | `points` (`[[x, y], ...]`), `width`, `color`, `rounded`, `spin` | A line through points. |
| `arc` | `start`, `end` (degrees, 0 to the right, clockwise), `width`, `color`, `rounded`, `track`, `bind` with `min`, `max`, `spin` | Part of a ring. With `bind` it fills as far as the value, over `track`. |

The look of a box: `fill`, `fill_to` with `grad` (`v` or `h`) for a gradient, `fill_opa` (percent), `border` with
`border_width`, `radius`, `color` (of the text and icons in it), and `shadow` (a colour) with `shadow_x`, `shadow_y`,
`shadow_blur`, `shadow_opa`. `down` is an object of the same keys for while a finger is on it, and `on` for while the
value of `bind` is on (or equals `is`); both also take `move: [x, y]`, so a key can go down. `"ease": ms` on the box makes those
changes of look take that long on a lit glass. With `toggle: true` a
box with `bind` and `action` is a switch: a tap flips the value at once and sends `action` with the new state. A colour is `"#RRGGBB"` or
a name from the theme: `page`, `card`, `text`, `muted`, `line`, `accent`, `on_accent`.

In a free box (the default `layout`) each child takes `x`, `y`, `w`, `h`: a number is design pixels, `"40%"` a share
of the box, `"content"` its own size. `anchor` says what `x` and `y` are measured from: `top-left` (default), `top`,
`top-right`, `left`, `center`, `right`, `bottom-left`, `bottom`, `bottom-right`.

Any node, anywhere, also takes:

| Key | Meaning |
|---|---|
| `font`, `font_size`, `letter_space`, `color` | The face (`regular`, `semibold`, `display`, `outfit`, `pixel`, `pixel-bold`, `dot`, `condensed`, `chicago`), its size in design pixels, and the colour of its text. The pixel faces are sharp at multiples of 16. `chicago` is the old Macintosh's system face, pixel for pixel: set it at 15 (or 30, 45) on a glass at a whole multiple of the design size, and with `"scale"` chosen so that it is, every pixel of it is whole. |
| `accent` | `"#RRGGBB"`, or `"@key"` for a colour held as a value (a lamp's own colour; the page's accent stands while there is none): this node, and what is in it, drawn with an accent of its own instead of the page's. What is written on the accent turns black or white to be read on it. Paper keeps its inks. |
| `when`, `unless` | A key: the node is there only while its value is on (or equals the node's `is`), or only while it is not. |

`blink` on any node flashes it: `{"period": ms, "on": ms, "delay": ms, "low": percent, "bind": key}` shows it for `on`
of every `period` and at `low` opacity (0 by default) for the rest. With `"smooth": true` it breathes: down to `low` and up again, eased. `delay` sets one node behind another, so a row of
them chases. `drift` moves a node to and fro: `{"x": px, "y": px, "period": ms, "delay": ms, "back": true}`, eased, and
with `"back": false` it starts again from where it began. With `bind` either runs only while the value is on. Neither
runs on paper.

`spin` on a `line` or an `arc` turns it while a value is on: `{"bind": key, "period": ms, "origin": [x, y],
"reverse": false}`. A line turns about `origin`, an arc about its centre. Nothing turns on paper.

A colour may also be a value: `"@cover.accent"` is the `accent` of the value held under `cover` (any path will do), and `"@key"` a value
that is itself a colour. It is followed as the value changes, with a short fade on a lit glass, so a page can take the
colours of an album's cover as each record starts (`scenes/lcd-cover.json`). A `bar` takes `color` and `track` for
this. `"palette_bind": "<key>"` on the document puts such a value's colours into the theme as well, for the parts that
are built from it; the page is built again once the fade is over.

Paper prints four inks: `#000000`, `#555555`, `#AAAAAA`, `#FFFFFF` (two on some glasses). Any other colour becomes
the nearest of them and a gradient becomes bands, so a page for paper is best drawn in those four.

### Components

| Type | Keys | Shows |
|---|---|---|
| `value` | `label`, `icon`, `bind`, `unit`, `precision`, `caption` or `caption_bind`, `history` | A large number, with an optional line of history under it. |
| `gauge` | `label`, `icon`, `bind`, `unit`, `min`, `max`, `precision` | A number inside an arc. |
| `toggle` | `label`, `icon`, `bind`, `action`, `on`, `off` | An on/off state. A tap flips it at once and sends `action` with the new state. |
| `clock` | `label`, `icon`, `hours` (`"24"` or `"12"`), `date`, `caption_bind` | The time, and the date under it. |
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
| `image` | `label`, `icon`, `bind`, `frame` | A picture, in a card or (`frame: false`) bare. The host supplies it; see "Pictures". |

`icon` is a Phosphor icon name from the embedded set (`assets/fonts/build_icons.py`).

## Pages that open from a card

A page with `"detail": true` is not among the pages a swipe or a page key turns to. It is reached from a node that
carries `"opens": "<page id>"`: a tap on that node shows the page, with its title and a way back at the top.

### Opening what was tapped

One detail page can serve every item of a list. A node may carry `"put": "<key>"` with `"from": "<key or path>"`: a
tap copies that value under the key before the page opens. In an `each`, `"put": "picked", "from": "$", "opens":
"event"` puts the tapped item under `picked`, and the page shows `picked.title`, `picked.where` and so on, and may
be named by it with `"title_bind": "picked.title"`. The copy is the screen's own; nothing is sent.

A `list` card takes `put` and `opens` too: each row then opens the page with its own item.

## Pictures

A picture is named by a key, like a value. The renderer asks its host for it at the size it will be drawn
(`image_wanted` in `tn.h`), and the host hands the pixels over in the glass's own format. The value bound to the key
is a word for which picture it is: when the host sets a new one, the picture is asked for again. So a server says a
new album cover has arrived by changing that word.

## Values

`bind`, `history` and `caption_bind` name keys. A key may also be a path into a value: `picked.title` is the `title` of
the value under `picked`, and `events.2.text` the `text` of the third item of a list. What is bound to a path follows
its value as any other. The host sets a key with any JSON value:

| Used as | Value |
|---|---|
| a number (`value`, `gauge`, `chart`) | a number; a string is shown as it is; anything else shows a dash |
| a state (`toggle`) | `true`/`false`, a number, or `"on"` |
| history | a list of numbers, oldest first |
| a list | a list of strings or `{text, detail, icon}` |
| text | a string |

On a lit glass a number counts from the value shown to the new one. On paper it changes in one step.

## Actions

A tap on a `toggle` or a `button` calls the host with the node's `action` id and a JSON value: the new state for a
toggle, `null` for a button. A toggle shows its new state before the host answers; the host's next value for the key
confirms or corrects it.
