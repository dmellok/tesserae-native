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
| `pages` | A list of pages. Each has an `id`, a `root` node, and optionally a `title` (its name in the os7 menu bar). |
| `data` | Values shown until the host sets a key. Also what the preview's value controls are made from. |

Sizes are design pixels: one design pixel is one glass pixel when the glass is 480 pixels on its short side, and
scales with it otherwise.

## Nodes

Every node has a `type`. A type the renderer does not know is left out, so an older device still draws the rest.

### Layout

| Type | Keys | Meaning |
|---|---|---|
| `grid` | `cols`, `rows`, `gap`, `children` | Equal cells. A child may carry `span: [cols, rows]`, and `at: [col, row]` to name its cells; without `at` it takes the first free cells it fits. |
| `row`, `col` | `gap`, `children` | Children side by side, or stacked. A child may carry `grow`. |
| `card` | `label`, `icon`, `children` | A plain card around other nodes. |

### Components

| Type | Keys | Shows |
|---|---|---|
| `value` | `label`, `icon`, `bind`, `unit`, `precision`, `caption` or `caption_bind`, `history` | A large number, with an optional line of history under it. |
| `gauge` | `label`, `icon`, `bind`, `unit`, `min`, `max`, `precision` | A number inside an arc. |
| `toggle` | `label`, `icon`, `bind`, `action`, `on`, `off` | An on/off state. A tap flips it at once and sends `action` with the new state. |
| `clock` | `label`, `icon`, `hours` (`"24"` or `"12"`), `date`, `caption_bind` | The time, and the date under it. |
| `list` | `label`, `icon`, `bind`, `max` | Rows from a list. An item is a string or `{text, detail, icon}`. |
| `chart` | `label`, `icon`, `bind`, `unit`, `history` | A line of history filling the card, with the latest value. |
| `text` | `text` or `bind`, `style`, `muted` | A line of text. `style` is `caption`, `label`, `body`, `strong`, `title`, `number` or `hero`. |
| `button` | `label`, `icon`, `action` or `page` | Sends `action`, or shows page number `page`. |
| `slider` | `label`, `icon`, `bind`, `unit`, `min`, `max`, `step`, `action` | A level and a bar to drag. Sends `action` with the new number where the finger lifts. |
| `climate` | `label`, `icon`, `bind`, `target`, `unit`, `step`, `min`, `max`, `action` | The temperature now, and a setpoint with a key either side. Sends `action` with the new setpoint. |
| `media` | `label`, `icon`, `bind`, `title`, `artist`, `action`, `action_next`, `action_previous` | What is playing, and three keys. `bind` is the state (`"playing"` or true). |
| `weather` | `label`, `icon`, `bind`, `unit`, `condition`, `forecast` | Temperature, the condition as Home Assistant words it, and up to four days of `{day, condition, high}`. |

`icon` is a Phosphor icon name from the embedded set (`assets/fonts/build_icons.py`).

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
