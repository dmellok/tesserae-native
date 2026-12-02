"""The house on the reTerminal E1003 in relief. Paper has four inks and no
soft shadow, so the relief is drawn hard: every tile is the grey of the ground
with a white edge up and to the left and a dark one down and to the right, and
one that is on is pressed in and turns white. With dials."""
import json, math
sources, actions, data = {}, {}, {}
K, W, G, D = "#000000", "#FFFFFF", "#AAAAAA", "#555555"

def T(text, size, font="outfit", **m): return {"type": "text", "text": text, "font": font, "font_size": size, **m}
def V(key, size, font="outfit", **m): return {"type": "text", "bind": key, "font": font, "font_size": size, **m}
def I(name, size, **m): return {"type": "icon", "icon": name, "size": size, **m}
def B(x0, y0, w, h, kids=(), **m): return {"type": "box", "x": x0, "y": y0, "w": w, "h": h, "children": list(kids), **m}
def cap(text, **m): return T(text, 10, font="semibold", letter_space=2, **m)
def polar(cx, cy, r, deg): a = math.radians(deg); return [round(cx + r * math.cos(a), 1), round(cy + r * math.sin(a), 1)]
def ticks(cx, cy, r1, r2, n, start=135, sweep=270, every=5):
    return [{"type": "line", "width": 2 if i % every == 0 else 1, "color": K, "rounded": False,
             "points": [polar(cx, cy, r1 if i % every else r1 - 3, start + sweep * i / (n - 1)), polar(cx, cy, r2, start + sweep * i / (n - 1))]} for i in range(n)]

def raised(x, y, w, h, kids=(), r=16, **m):
    """Standing out of the ground."""
    return [B(x - 2, y - 2, w, h, radius=r, fill=W), B(x + 3, y + 3, w, h, radius=r, fill=D), B(x, y, w, h, kids, radius=r, fill=G, color=K, **m)]
def well(x, y, w, h, kids=(), r=12, fill=G, **m):
    """Pressed into it."""
    return [B(x - 2, y - 2, w, h, radius=r, fill=D), B(x + 2, y + 2, w, h, radius=r, fill=W), B(x, y, w, h, kids, radius=r, fill=fill, color=K, **m)]
def switch(x, y, w, h, key, kids, r=16, action=None, toggle=True, test=None, **m):
    """A tile that is pressed in, and white, while its value is on."""
    t = {"is": test} if test else {}
    return [B(x - 2, y - 2, w, h, radius=r, fill=W, bind=key, on={"fill": D}, **t), B(x + 3, y + 3, w, h, radius=r, fill=D, bind=key, on={"fill": W}, **t),
            B(x, y, w, h, kids, radius=r, fill=G, color=K, bind=key, action=action or key + ".tap", on={"fill": W}, down={"move": [1, 1]}, **({"toggle": True} if toggle else {}), **t, **m)]
def knob(x, y, size, icon, action, lit=False):
    return [B(x - 2, y - 2, size, size, radius="full", fill=W), B(x + 3, y + 3, size, size, radius="full", fill=D),
            B(x, y, size, size, [I(icon, size // 2, anchor="center")], radius="full", fill=W if lit else G, color=K, action=action, down={"move": [2, 2], "fill": W})]

# -- left: the time and the weather --------------------------------------------------
WX = {"sunny": ("sun", "Sunny"), "clear-night": ("moon", "Clear"), "partlycloudy": ("cloud-sun", "Partly cloudy"), "cloudy": ("cloud", "Cloudy"),
      "rainy": ("cloud-rain", "Rain"), "pouring": ("cloud-rain", "Heavy rain"), "snowy": ("cloud-snow", "Snow"), "fog": ("cloud", "Fog"),
      "lightning": ("cloud-lightning", "Storms"), "lightning-rainy": ("cloud-lightning", "Storms"), "windy": ("wind", "Windy")}
sources.update({"wx": {"ha": "weather.forecast_home", "attribute": "temperature"}, "wx_cond": {"ha": "weather.forecast_home"},
                "wx_hum": {"ha": "weather.forecast_home", "attribute": "humidity"}, "in_t": {"ha": "sensor.ir_repeater_temperature"}})
data.update({"wx": 14, "wx_cond": "partlycloudy", "wx_hum": 60, "in_t": 21.4})
clock = raised(16, 16, 188, 100, [{**T("", 58, x=14, y=4), "time": "24"}, {**T("", 13, x=16, y=72), "time": "date"}])
outside = raised(16, 132, 188, 190, [cap("OUTSIDE", x=16, y=12),
    *[I(icon, 22, anchor="top-right", x=-14, y=8, when="wx_cond", **{"is": c}) for c, (icon, _) in WX.items()],
    *ticks(94, 106, 66, 72, 28),
    {"type": "arc", "x": 36, "y": 48, "w": 116, "h": 116, "start": 135, "end": 45, "width": 9, "color": K, "track": W, "bind": "wx", "min": -5, "max": 40},
    V("wx", 40, anchor="top", y=80, unit="°", precision=0, w="content"),
    *[T(word, 12, anchor="bottom", y=-12, w="content", when="wx_cond", **{"is": c}) for c, (_, word) in WX.items()]])
def ring(x, key, label, icon, lo, hi, unit, precision=0):
    return raised(x, 338, 87, 126, [{"type": "arc", "x": 12, "y": 10, "w": 63, "h": 63, "start": 270, "end": 269, "width": 7, "color": K, "track": W, "bind": key, "min": lo, "max": hi},
        I(icon, 20, anchor="top", y=31), V(key, 17, anchor="bottom", y=-24, unit=unit, precision=precision, w="content"), cap(label, anchor="bottom", y=-9, w="content")])
rings = ring(16, "in_t", "INSIDE", "thermometer", 10, 32, "°", 1) + ring(117, "wx_hum", "HUMID", "drop", 0, 100, "%")

# -- middle: what is playing, and the blinds ---------------------------------------------
P = "media_player.living_room_spotify"
sources.update({"play": {"ha": P}, "play_title": {"ha": P, "attribute": "media_title"}, "play_artist": {"ha": P, "attribute": "media_artist"}, "art": {"picture": {"ha": P}}})
actions.update({"play.tap": {"ha": "media_player.media_play_pause", "entity_id": P}, "play.next": {"ha": "media_player.media_next_track", "entity_id": P},
                "play.prev": {"ha": "media_player.media_previous_track", "entity_id": P}})
data.update({"play": "idle", "play_title": "Nothing playing", "play_artist": "", "art": ""})
art = raised(218, 16, 204, 204) + well(230, 28, 180, 180, [{"type": "image", "bind": "art", "frame": False, "x": 0, "y": 0, "w": 180, "h": 180}], clip=True, fill=D)
player = raised(218, 236, 204, 108, [V("play_title", 15, x=14, y=10, w=176), V("play_artist", 11, font="regular", x=14, y=30, w=176)]) + \
    knob(240, 290, 40, "skip-back", "play.prev") + \
    [B(298, 284, 46, 46, radius="full", fill=W), B(303, 289, 46, 46, radius="full", fill=D),
     B(300, 286, 46, 46, [I("pause", 24, anchor="center", when="play", **{"is": "playing"}), I("play", 24, anchor="center", unless="play", **{"is": "playing"})],
       radius="full", fill=K, color=W, action="play.tap", down={"move": [2, 2]})] + knob(362, 290, 40, "skip-forward", "play.next")
def blind(i, key, name, entity):
    sources[key] = {"ha": entity}
    actions[key + ".tap"] = {"ha": "cover.toggle", "entity_id": entity}
    data[key] = "closed"
    return switch(230 + i * 62, 388, 56, 44, key, [T(name, 12, anchor="center", y=-7, w="content"), T("Open", 10, font="regular", anchor="center", y=8, w="content", when=key, **{"is": "open"}),
                  T("Shut", 10, font="regular", anchor="center", y=8, w="content", unless=key, **{"is": "open"})], r=12, toggle=False, test="open")
blinds = raised(218, 360, 204, 104, [cap("BLINDS", x=14, y=10), I("sun", 14, anchor="top-right", x=-12, y=8)]) + \
    blind(0, "bed_blind", "Bed", "cover.bedroom_blind") + blind(1, "lounge_blind", "Lounge", "cover.lounge_blind") + blind(2, "office_blind", "Office", "cover.office_blind")

# -- right: the lights and the air ----------------------------------------------------------
LIGHTS = [("bedside", "Bedside", "light.bedroom_bedside", "moon"), ("headboard", "Headboard", "light.bedroom_headboard", "lightbulb-filament"),
          ("tall", "Tall lamp", "light.living_room_tall_lamp", "lightbulb"), ("short", "Short lamp", "light.living_room_short_lamp", "lightbulb"),
          ("bar_l", "Bar left", "light.office_light_bar_left", "lightning"), ("bar_r", "Bar right", "light.office_light_bar_right", "lightning")]
lights = []
for i, (key, name, entity, icon) in enumerate(LIGHTS):
    sources[key] = {"ha": entity}
    actions[key + ".tap"] = {"ha": "light.toggle", "on": "light.turn_on", "off": "light.turn_off", "entity_id": entity}
    data[key] = False
    lights += switch(436 + (i % 2) * 101, 16 + (i // 2) * 76, 87, 62, key, [I(icon, 26, anchor="left", x=10, y=-8),
        B(0, 10, 10, 10, anchor="top-right", x=-10, radius="full", border=K, border_width=2, bind=key, on={"fill": K}),
        T(name, 12, anchor="bottom-left", x=10, y=-8)], r=14)
actions["all_off"] = {"ha": "light.turn_off", "entity_id": [l[2] for l in LIGHTS] + ["light.shooting_lights", "light.office_shooting_table"]}
AC = "climate.living_room_ac"
sources.update({"ac": {"ha": AC}, "ac_target": {"ha": AC, "attribute": "temperature"}})
actions.update({"ac.set": {"ha": "climate.set_temperature", "entity_id": AC, "value_key": "temperature"},
                "ac.tap": {"ha": "climate.toggle", "on": "climate.turn_on", "off": "climate.turn_off", "entity_id": AC}})
data.update({"ac": "off", "ac_target": 22})
aircon = raised(436, 244, 188, 172, [cap("AIR CON", x=14, y=10), *ticks(94, 80, 50, 55, 13, every=3),
    {"type": "arc", "x": 50, "y": 36, "w": 88, "h": 88, "start": 135, "end": 45, "width": 8, "color": K, "track": W, "bind": "ac_target", "min": 18, "max": 30},
    {"type": "stepper", "x": 14, "y": 122, "w": 160, "bind": "ac_target", "action": "ac.set", "min": 18, "max": 30, "step": 1, "unit": "°", "size": 38, "style": "title"}]) + \
    [  # pressed in and white while it runs: the test is for "off", so the looks are the other way about
     B(507, 301, 42, 42, radius=21, fill=D, bind="ac", on={"fill": W}, **{"is": "off"}), B(512, 306, 42, 42, radius=21, fill=W, bind="ac", on={"fill": D}, **{"is": "off"}),
     B(509, 303, 42, 42, [I("power", 20, anchor="center")], radius=21, fill=W, color=K, bind="ac", action="ac.tap", on={"fill": G}, down={"move": [1, 1]}, **{"is": "off"})]
alloff = raised(436, 432, 188, 32, [I("power", 16, anchor="left", x=14), T("All lights off", 13, anchor="left", x=38)], r=16, action="all_off", down={"move": [2, 2], "fill": W})

root = B(0, 0, "100%", "100%", [*clock, *outside, *rings, *art, *player, *blinds, *lights, *aircon, *alloff], fill=G)
# It tells the time, so it wakes each minute to keep it.
scene = {"scene": 0, "pad": 0, "theme": "light", "wake_every": 60, "pages": [{"id": "home", "root": root}], "data": data, "sources": sources, "actions": actions}
json.dump(scene, open("home-e1003-soft.json", "w"), indent=1, ensure_ascii=False)
print(len(json.dumps(scene)), "bytes")
