"""Four pages for the reTerminal E1003, drawn for its quick waveform: black and
white, flat, no shadow and no grey but a heat map's. A rail of tabs down the
left turns the page. The house from Home Assistant, a repository from GitHub's
API, the news and the screens' batteries from Tesserae's own widgets."""
import json, sys
REPO = sys.argv[1] if len(sys.argv) > 1 else "dmellok/tesserae"
API = f"https://api.github.com/repos/{REPO}"
sources, actions, data = {}, {}, {}
K, W, G, D = "#000000", "#FFFFFF", "#AAAAAA", "#555555"

def T(text, size, font="outfit", **m): return {"type": "text", "text": text, "font": font, "font_size": size, **m}
def V(key, size, font="outfit", **m): return {"type": "text", "bind": key, "font": font, "font_size": size, **m}
def I(name, size, **m): return {"type": "icon", "icon": name, "size": size, **m}
def B(x0, y0, w, h, kids=(), **m): return {"type": "box", "x": x0, "y": y0, "w": w, "h": h, "children": list(kids), **m}
def tile(x0, y0, w, h, kids=(), **m): return B(x0, y0, w, h, kids, **{"radius": 10, "fill": W, "color": K, "border": K, "border_width": 2, **m})
def cap(text, **m): return T(text, 10, font="semibold", letter_space=2, **m)
def J(key, path, field, dummy, every=900, **more):
    sources[key] = {"json": API + path, "every": every, **({"field": field} if field else {}), **more}; data[key] = dummy; return key
def Wd(key, widget, field, dummy, every=600, **more):
    sources[key] = {"widget": widget, "field": field, "every": every, **more}; data[key] = dummy; return key

TABS = [("home", "house", "Home"), ("github", "star", "GitHub"), ("news", "list-checks", "News"), ("screens", "battery-medium", "Screens")]
def rail(current):
    keys = [B(8, 10 + i * 78, 56, 68, [I(icon, 26, anchor="top", y=10), T(name, 10, font="semibold", anchor="bottom", y=-8, w="content")], radius=10, color=W if pid == current else K,
              fill=K if pid == current else W, **({} if pid == current else {"opens": pid, "down": {"fill": K, "color": W}}))
            for i, (pid, icon, name) in enumerate(TABS)]
    # No clock in the rail: with the one on the home page it made each minute's change the height of the glass.
    return [*keys, B(71, 0, 2, "100%", fill=K)]
def page(pid, kids): return {"id": pid, "root": B(0, 0, "100%", "100%", [*rail(pid), *kids], fill=W)}
X, CW = 86, 540   # the content: from x 86, 540 wide

# -- home: Home Assistant ---------------------------------------------------------------
WX = {"sunny": ("sun", "Sunny"), "clear-night": ("moon", "Clear"), "partlycloudy": ("cloud-sun", "Partly cloudy"), "cloudy": ("cloud", "Cloudy"),
      "rainy": ("cloud-rain", "Rain"), "pouring": ("cloud-rain", "Heavy rain"), "snowy": ("cloud-snow", "Snow"), "fog": ("cloud", "Fog"),
      "lightning": ("cloud-lightning", "Storms"), "lightning-rainy": ("cloud-lightning", "Storms"), "windy": ("wind", "Windy")}
sources.update({"wx": {"ha": "weather.forecast_home", "attribute": "temperature"}, "wx_cond": {"ha": "weather.forecast_home"}, "in_t": {"ha": "sensor.ir_repeater_temperature"}})
data.update({"wx": 14, "wx_cond": "partlycloudy", "in_t": 21.4})
LIGHTS = [("bedside", "Bedside", "light.bedroom_bedside", "moon"), ("headboard", "Headboard", "light.bedroom_headboard", "lightbulb-filament"),
          ("tall", "Tall lamp", "light.living_room_tall_lamp", "lightbulb"), ("short", "Short lamp", "light.living_room_short_lamp", "lightbulb"),
          ("bar_l", "Bar left", "light.office_light_bar_left", "lightning"), ("bar_r", "Bar right", "light.office_light_bar_right", "lightning")]
def light(i, key, name, entity, icon):
    sources[key] = {"ha": entity}
    actions[key + ".tap"] = {"ha": "light.toggle", "on": "light.turn_on", "off": "light.turn_off", "entity_id": entity}
    data[key] = False
    return tile(X + (i % 3) * 182, 150 + (i // 3) * 104, 174, 96, [I(icon, 32, x=12, y=10), T(name, 16, anchor="bottom-left", x=12, y=-26),
        T("On", 12, font="regular", anchor="bottom-left", x=12, y=-9, when=key), T("Off", 12, font="regular", anchor="bottom-left", x=12, y=-9, unless=key),
        B(0, 12, 14, 14, anchor="top-right", x=-12, radius="full", border=K, border_width=2, bind=key, on={"fill": W, "border": W})],
        bind=key, toggle=True, action=key + ".tap", on={"fill": K, "color": W})
def blind(i, key, name, entity):
    sources[key] = {"ha": entity}
    actions[key + ".tap"] = {"ha": "cover.toggle", "entity_id": entity}
    data[key] = "closed"
    return tile(X + i * 91, 358, 83, 108, [I("sun", 24, anchor="top", y=14, when=key, **{"is": "open"}), I("moon", 24, anchor="top", y=14, unless=key, **{"is": "open"}),
        T(name, 13, anchor="bottom", y=-28, w="content"), T("Open", 11, font="regular", anchor="bottom", y=-12, w="content", when=key, **{"is": "open"}),
        T("Shut", 11, font="regular", anchor="bottom", y=-12, w="content", unless=key, **{"is": "open"})],
        bind=key, action=key + ".tap", fill=K, color=W, on={"fill": W, "color": K}, **{"is": "open"})
AC = "climate.living_room_ac"
sources["ac_target"] = {"ha": AC, "attribute": "temperature"}; data["ac_target"] = 22
actions["ac.set"] = {"ha": "climate.set_temperature", "entity_id": AC, "value_key": "temperature"}
actions["all_off"] = {"ha": "light.turn_off", "entity_id": [l[2] for l in LIGHTS]}
home = page("home", [
    {**T("", 96, x=X - 2, y=2), "time": "24"}, {**T("", 16, x=X + 2, y=110), "time": "date"},
    *[I(icon, 44, anchor="top-right", x=-14, y=18, when="wx_cond", **{"is": c}) for c, (icon, _) in WX.items()],
    V("wx", 54, anchor="top-right", x=-70, y=10, unit="°", precision=0, w="content"),
    *[T(word, 14, anchor="top-right", x=-14, y=76, w="content", when="wx_cond", **{"is": c}) for c, (_, word) in WX.items()],
    I("thermometer", 14, anchor="top-right", x=-66, y=102), V("in_t", 13, font="regular", anchor="top-right", x=-14, y=100, unit="° in", precision=1, w="content"),
    B(X, 138, CW, 2, fill=K),
    *[light(i, *l) for i, l in enumerate(LIGHTS)],
    blind(0, "bed_blind", "Bed", "cover.bedroom_blind"), blind(1, "lounge_blind", "Lounge", "cover.lounge_blind"), blind(2, "office_blind", "Office", "cover.office_blind"),
    tile(X + 273, 358, 174, 108, [cap("AIR CON", x=12, y=10), {"type": "stepper", "x": 10, "y": 40, "w": 154, "bind": "ac_target", "action": "ac.set", "min": 18, "max": 30, "step": 1, "unit": "°", "size": 46, "style": "title"}]),
    tile(X + 455, 358, 85, 108, [I("power", 28, anchor="top", y=18), T("All off", 13, anchor="bottom", y=-16, w="content")], fill=K, color=W, action="all_off", down={"fill": W, "color": K})])

# -- github: a public API ---------------------------------------------------------------
def stat(i, icon, label, key):
    return tile(X + i * 137, 64, 129, 92, [I(icon, 20, x=12, y=10), cap(label, anchor="top-right", x=-12, y=14, w="content"), V(key, 40, x=10, y=36, precision=0)])
github = page("github", [
    V(J("name", "", "full_name", REPO), 28, x=X, y=14), B(0, 18, 96, 28, [T("Live", 12, anchor="center", w="content")], anchor="top-right", x=-14, radius="full", fill=K, color=W),
    stat(0, "star", "STARS", J("stars", "", "stargazers_count", 0)), stat(1, "users", "FORKS", J("forks", "", "forks_count", 0)),
    stat(2, "warning", "ISSUES", J("issues", "/issues?state=open&per_page=100", "", 0, count=True)), stat(3, "list-checks", "PULLS", J("prs", "/pulls?state=open&per_page=100", "", 0, count=True)),
    tile(X, 166, CW, 122, [cap("COMMITS, DAY BY DAY, THIS YEAR", x=14, y=10),
        {"type": "heatmap", "x": 14, "y": 30, "w": 512, "h": 82, "rows": 7, "gap": 2, "radius": 2, "color": K, "empty": "#DDDDDD",
         "bind": J("days", "/stats/commit_activity", "[].days", [[0, 1, 2, 0, 3, 1, 0]] * 52, every=3600)}]),
    tile(X, 298, 168, 168, [cap("LATEST RELEASE", x=14, y=12), I("package", 30, x=12, y=38), V(J("rel", "/releases/latest", "tag_name", "v0.0.0", every=1800), 26, x=12, y=78),
        B(14, 122, 140, 2, fill=K), cap("WATCHING", x=14, y=134), V(J("watchers", "", "subscribers_count", 0), 16, anchor="top-right", x=-14, y=130, precision=0, w="content")]),
    tile(X + 178, 298, 362, 168, [cap("LATEST COMMITS", x=14, y=12),
        {"type": "each", "x": 14, "y": 34, "w": 334, "max": 3, "gap": 4,
         "bind": J("commits", "/commits?per_page=3", "", [{"text": "…", "who": ""}] * 3, every=600, rows={"text": "commit.message", "who": "commit.author.name"}),
         "item": B(0, 0, "100%", 40, [V("$.text", 13, font="semibold", x=0, y=2, w=334, h=17), V("$.who", 11, font="regular", x=0, y=21, w=334), B(0, 0, "100%", 1, anchor="bottom", fill=K)])}])])

# -- news: a widget's data, and a page for the story that is tapped ----------------------
story = B(0, 0, "100%", 58, [V("$.score", 18, x=0, y=8, w=50, align="center", precision=0), T("points", 9, font="regular", x=0, y=32, w=50, align="center"),
    B(58, 8, 2, 40, fill=K), V("$.title", 14, font="semibold", x=70, y=6, w=440, h=19), V("$.by", 11, font="regular", x=70, y=30, w=200, prefix="by "),
    V("$.comments", 11, font="regular", anchor="top-right", x=-26, y=30, w="content", unit=" comments", precision=0), I("caret-right", 16, anchor="right", x=-2),
    B(0, 0, "100%", 1, anchor="bottom", fill=K)], put="picked", **{"from": "$"}, opens="story", down={"fill": K, "color": W})
news = page("news", [T("Hacker News", 28, x=X, y=14), cap("TOP STORIES · TAP ONE", anchor="top-right", x=-14, y=26, w="content"), B(X, 58, CW, 2, fill=K),
    {"type": "each", "x": X, "y": 62, "w": CW, "max": 7, "gap": 0, "item": story,
     "bind": Wd("stories", "news_hacker_news", "stories", [{"title": "…", "by": "", "score": 0, "comments": 0, "url": ""}] * 7,
                rows={"title": "title", "by": "by", "score": "score", "comments": "comments", "url": "url"})}])
story_page = {"id": "story", "detail": True, "title": "Story", "pad": 20, "root": B(0, 0, "100%", "100%", [
    V("picked.title", 34, x=0, y=10, w=600), B(0, 150, 600, 2, fill=K),
    V("picked.score", 54, x=0, y=166, precision=0, w="content"), cap("POINTS", x=2, y=232), V("picked.comments", 54, x=200, y=166, precision=0, w="content"), cap("COMMENTS", x=202, y=232),
    V("picked.by", 20, x=400, y=186, prefix="by ", w=200), B(0, 262, 600, 2, fill=K), V("picked.url", 14, font="regular", x=0, y=276, w=600)], fill=W)}

# -- screens: another widget ---------------------------------------------------------------
screen = B(0, 0, "100%", 46, [V("$.name", 15, x=0, y=4, w=200), V("$.mv", 11, font="regular", x=0, y=25, w=200, unit=" mV", precision=0),
    {"type": "bar", "x": 210, "y": 15, "w": 250, "size": 14, "bind": "$.pct", "color": K, "track": "#DDDDDD"},
    V("$.pct", 18, anchor="right", x=-4, w="content", unit="%", precision=0), B(0, 0, "100%", 1, anchor="bottom", fill=K)])
screens = page("screens", [T("Screens", 28, x=X, y=14), V(Wd("n_screens", "device_battery", "total_devices", 0), 14, anchor="top-right", x=-14, y=24, w="content", unit=" registered", precision=0),
    B(X, 58, CW, 2, fill=K),
    {"type": "each", "x": X, "y": 64, "w": CW, "max": 8, "gap": 4, "item": screen,
     "bind": Wd("batteries", "device_battery", "devices", [{"name": "…", "pct": 0, "mv": 0}] * 6, rows={"name": "name", "pct": "pct", "mv": "battery_mv"})}])

scene = {"scene": 0, "pad": 0, "theme": "light", "wake_every": 60, "dots": False, "pages": [home, github, news, screens, story_page], "data": data, "sources": sources, "actions": actions}
json.dump(scene, open("home-e1003-pages.json", "w"), indent=1, ensure_ascii=False)
print(len(json.dumps(scene)), "bytes,", len(sources), "sources")
