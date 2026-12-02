"""The house on the reTerminal E1003 as a bento of tiles: white on a grey
ground, a tile going black when what it stands for is on. One page, drawn free."""
import json
sources, actions, data = {}, {}, {}
K, W, G, D = "#000000", "#FFFFFF", "#AAAAAA", "#555555"
R = 16

def T(text, size, font="outfit", **m): return {"type": "text", "text": text, "font": font, "font_size": size, **m}
def V(key, size, font="outfit", **m): return {"type": "text", "bind": key, "font": font, "font_size": size, **m}
def I(name, size, **m): return {"type": "icon", "icon": name, "size": size, **m}
def B(x0, y0, w, h, kids=(), **m): return {"type": "box", "x": x0, "y": y0, "w": w, "h": h, "children": list(kids), **m}
def tile(x0, y0, w, h, kids=(), **m): return B(x0, y0, w, h, kids, **{"radius": R, "fill": W, "color": K, **m})
def cap(text, **m): return T(text, 10, font="semibold", color=D, letter_space=2, **m)

def light(x, y, key, name, entity, icon):
    sources[key] = {"ha": entity}
    actions[key + ".tap"] = {"ha": "light.toggle", "on": "light.turn_on", "off": "light.turn_off", "entity_id": entity}
    data[key] = False
    return tile(x, y, 91, 91, [I(icon, 30, x=12, y=12),
        B(0, 14, 26, 14, [B(2, 0, 10, 10, anchor="left", radius="full", fill=D, bind=key, on={"fill": K, "move": [12, 0]})], anchor="top-right", x=-12, radius="full", fill=G, bind=key, on={"fill": W}),
        T(name, 14, anchor="bottom-left", x=12, y=-26), T("On", 11, font="regular", anchor="bottom-left", x=12, y=-11, when=key),
        T("Off", 11, font="regular", color=D, anchor="bottom-left", x=12, y=-11, unless=key)],
        bind=key, toggle=True, action=key + ".tap", on={"fill": K, "color": W}, down={"fill": G})

def blind(x, y, w, key, name, entity):
    sources[key] = {"ha": entity}
    actions[key + ".tap"] = {"ha": "cover.toggle", "entity_id": entity}
    data[key] = "closed"
    return B(x, y, w, 40, [T(name, 12, anchor="center", y=-7), T("Open", 10, font="regular", anchor="center", y=9, when=key, **{"is": "open"}),
                           T("Closed", 10, font="regular", anchor="center", y=9, unless=key, **{"is": "open"})],
             radius=12, fill=K, color=W, bind=key, action=key + ".tap", on={"fill": W, "color": K, "border": K, "border_width": 2}, down={"fill": D}, **{"is": "open"})

# -- left: the time, the weather, the room ----------------------------------------
WX = {"sunny": ("sun", "Sunny"), "clear-night": ("moon", "Clear"), "partlycloudy": ("cloud-sun", "Partly cloudy"), "cloudy": ("cloud", "Cloudy"),
      "rainy": ("cloud-rain", "Rain"), "pouring": ("cloud-rain", "Heavy rain"), "snowy": ("cloud-snow", "Snow"), "fog": ("cloud", "Fog"),
      "lightning": ("cloud-lightning", "Storms"), "lightning-rainy": ("cloud-lightning", "Storms"), "windy": ("wind", "Windy")}
sources.update({"wx": {"ha": "weather.forecast_home", "attribute": "temperature"}, "wx_cond": {"ha": "weather.forecast_home"},
                "wx_hum": {"ha": "weather.forecast_home", "attribute": "humidity"}, "wx_wind": {"ha": "weather.forecast_home", "attribute": "wind_speed"},
                "in_t": {"ha": "sensor.ir_repeater_temperature"}, "in_h": {"history": "sensor.ir_repeater_temperature", "hours": 24, "points": 48}})
data.update({"wx": 14, "wx_cond": "partlycloudy", "wx_hum": 60, "wx_wind": 12, "in_t": 21.4, "in_h": []})
weather = tile(14, 164, 196, 150, [cap("OUTSIDE", x=16, y=14),
    *[I(icon, 54, anchor="top-right", x=-16, y=14, when="wx_cond", **{"is": c}) for c, (icon, _) in WX.items()],
    V("wx", 60, x=14, y=30, unit="°", precision=0),
    *[T(word, 14, x=16, y=100, when="wx_cond", **{"is": c}) for c, (_, word) in WX.items()],
    I("drop", 13, x=16, y=124, color=D), V("wx_hum", 11, font="regular", x=32, y=123, unit=" %", color=D),
    I("wind", 13, x=84, y=124, color=D), V("wx_wind", 11, font="regular", x=100, y=123, unit=" km/h", precision=0, color=D)])
inside = tile(14, 324, 196, 142, [cap("INSIDE · 24 H", x=16, y=14), V("in_t", 40, x=14, y=28, unit="°", precision=1),
    {"type": "graph", "x": 14, "y": 84, "w": 168, "h": 46, "history": "in_h", "kind": "line"}])
clock = tile(14, 14, 196, 140, [{**T("", 70, x=14, y=10), "time": "24"}, {**T("", 15, x=16, y=96), "time": "weekday"},
    {**T("", 12, font="regular", color=D, x=16, y=115), "time": "day"}])

# -- middle: what is playing, and the air ---------------------------------------------
P = "media_player.living_room_spotify"
sources.update({"play": {"ha": P}, "play_title": {"ha": P, "attribute": "media_title"}, "play_artist": {"ha": P, "attribute": "media_artist"}, "art": {"picture": {"ha": P}}})
actions.update({"play.tap": {"ha": "media_player.media_play_pause", "entity_id": P}, "play.next": {"ha": "media_player.media_next_track", "entity_id": P},
                "play.prev": {"ha": "media_player.media_previous_track", "entity_id": P}})
data.update({"play": "idle", "play_title": "Nothing playing", "play_artist": "", "art": ""})
def key(x, icon, action, size=44, **m):
    return B(x, 0, size, size, [I(icon, size // 2, anchor="center")], anchor="left", radius="full", fill=W, color=K, border=K, border_width=2, action=action, down={"fill": K, "color": W}, **m)
art = tile(220, 14, 206, 206, [{"type": "image", "bind": "art", "frame": False, "x": 0, "y": 0, "w": 206, "h": 206}], clip=True, fill=D)
player = tile(220, 230, 206, 110, [V("play_title", 16, x=14, y=12, w=178), V("play_artist", 11, font="regular", color=D, x=14, y=33, w=178),
    B(14, 54, 178, 46, [key(8, "skip-back", "play.prev"),
        B(66, 0, 46, 46, [I("pause", 24, anchor="center", when="play", **{"is": "playing"}), I("play", 24, anchor="center", unless="play", **{"is": "playing"})],
          anchor="left", radius="full", fill=K, color=W, action="play.tap", down={"fill": D}),
        key(126, "skip-forward", "play.next")])])
AC = "climate.living_room_ac"
sources.update({"ac": {"ha": AC}, "ac_target": {"ha": AC, "attribute": "temperature"}})
actions.update({"ac.set": {"ha": "climate.set_temperature", "entity_id": AC, "value_key": "temperature"},
                "ac.tap": {"ha": "climate.toggle", "on": "climate.turn_on", "off": "climate.turn_off", "entity_id": AC}})
data.update({"ac": "off", "ac_target": 22})
aircon = tile(220, 350, 206, 116, [cap("AIR CON", x=16, y=14),
    B(0, 10, 58, 22, [T("Off", 11, anchor="center", when="ac", **{"is": "off"}), T("On", 11, anchor="center", unless="ac", **{"is": "off"})],
      anchor="top-right", x=-12, radius="full", fill=K, color=W, bind="ac", action="ac.tap", on={"fill": G, "color": K}, **{"is": "off"}),
    {"type": "stepper", "x": 14, "y": 46, "w": 178, "bind": "ac_target", "action": "ac.set", "min": 18, "max": 30, "step": 1, "unit": "°", "size": 52, "style": "title"}])

# -- right: the lights, the blinds ------------------------------------------------------
LIGHTS = [("bedside", "Bedside", "light.bedroom_bedside", "moon"), ("headboard", "Headboard", "light.bedroom_headboard", "lightbulb-filament"),
          ("tall", "Tall lamp", "light.living_room_tall_lamp", "lightbulb"), ("short", "Short lamp", "light.living_room_short_lamp", "lightbulb"),
          ("bar_l", "Bar left", "light.office_light_bar_left", "lightning"), ("bar_r", "Bar right", "light.office_light_bar_right", "lightning")]
lights = [light(436 + (i % 2) * 99, 14 + (i // 2) * 99, *l) for i, l in enumerate(LIGHTS)]
actions["all_off"] = {"ha": "light.turn_off", "entity_id": [l[2] for l in LIGHTS] + ["light.shooting_lights", "light.office_shooting_table"]}
blinds = tile(436, 311, 190, 98, [cap("BLINDS", x=16, y=14), I("sun", 14, anchor="top-right", x=-14, y=12, color=D),
    blind(10, 46, 52, "bed_blind", "Bed", "cover.bedroom_blind"), blind(68, 46, 54, "lounge_blind", "Lounge", "cover.lounge_blind"),
    blind(128, 46, 52, "office_blind", "Office", "cover.office_blind")])
alloff = tile(436, 419, 190, 47, [I("power", 20, anchor="left", x=16), T("All lights off", 14, anchor="left", x=46)], fill=K, color=W, action="all_off", down={"fill": D})

root = B(0, 0, "100%", "100%", [clock, weather, inside, art, player, aircon, *lights, blinds, alloff], fill=G)
# It tells the time, so it wakes each minute to keep it.
scene = {"scene": 0, "pad": 0, "theme": "light", "wake_every": 60, "pages": [{"id": "home", "root": root}], "data": data, "sources": sources, "actions": actions}
json.dump(scene, open("home-e1003-bento.json", "w"), indent=1, ensure_ascii=False)
print(len(json.dumps(scene)), "bytes")
