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
| `scale` | Optional multiplier on every size. `1` suits a glass 480 pixels on its short side. |
| `pad` | Space around a page, in design pixels. Default 16. |
| `pages` | A list of pages. Each has an `id`, a `root` node, and optionally a `title` (its name in the os7 menu bar and at the top of a detail page), `detail: true` and a `background`. |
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
| `weather` | `label`, `icon`, `bind`, `unit`, `condition`, `forecast` | Temperature, the condition as Home Assistant words it, and up to four days of `{day, condition, high}`. |
| `light` | `label`, `icon`, `bind`, `action`, `level`, `action_level`, `min`, `max`, `step` | A switch whose card fills when on, with a bar under its name for how much when `level` is given. Sends `action` with the new state and `action_level` with the new number. |
| `state` | `label`, `icon`, `bind`, `caption_bind` | What something is, as a word: `not_home` reads "Not home". |
| `actions` | `label`, `icon`, `bind`, `caption_bind`, `keys` | A word of state and up to five keys under it. A key is `{icon, action}`. For a cover, a vacuum, an alarm, a timer. |
| `chips` | `label`, `icon`, `bind`, `options` or `options_bind`, `action` | A few choices as tiles, the one in force filled. A tap sends `action` with the choice. |
| `image` | `label`, `icon`, `bind`, `frame` | A picture, in a card or (`frame: false`) bare. The host supplies it; see "Pictures". |

`icon` is a Phosphor icon name from the embedded set (`assets/fonts/build_icons.py`).

## Pages that open from a card

A page with `"detail": true` is not among the pages a swipe or a page key turns to. It is reached from a node that
carries `"opens": "<page id>"`: a tap on that node shows the page, with its title and a way back at the top.

## Pictures

A picture is named by a key, like a value. The renderer asks its host for it at the size it will be drawn
(`image_wanted` in `tn.h`), and the host hands the pixels over in the glass's own format. The value bound to the key
is a word for which picture it is: when the host sets a new one, the picture is asked for again. So a server says a
new album cover has arrived by changing that word.

## Values

`bind`, `history` and `caption_bind` name keys. The host sets a key with any JSON value:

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
