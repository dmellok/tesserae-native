"""The house on the reTerminal E1003: System 7 windows without the pixel faces,
and inside them tiles of the scene's own drawing. 10.3 inches, lying down."""
import json
sources, actions, data = {}, {}, {}
K, W, G, D = "#000000", "#FFFFFF", "#AAAAAA", "#555555"

def T(text, size, font="outfit", **m): return {"type": "text", "text": text, "font": font, "font_size": size, **m}
def tile(kids, **m):
    return {"type": "box", "radius": 10, "fill": W, "border": K, "border_width": 2, "color": K, "down": {"fill": G}, "children": kids, **m}

def light_tile(key, name, entity, icon="lightbulb"):
    sources[key] = {"ha": entity}
    actions[key + ".tap"] = {"ha": "light.toggle", "on": "light.turn_on", "off": "light.turn_off", "entity_id": entity}
    data[key] = False
    return tile([{"type": "icon", "icon": icon, "size": 36, "x": 10, "y": 10},
                 {"type": "box", "anchor": "top-right", "x": -10, "y": 12, "w": 14, "h": 14, "radius": "full", "border": K, "border_width": 2, "bind": key, "on": {"fill": W, "border": W}},
                 T(name, 13, anchor="bottom-left", x=10, y=-24), T("On", 12, font="regular", anchor="bottom-left", x=10, y=-8, when=key),
                 T("Off", 12, font="regular", anchor="bottom-left", x=10, y=-8, unless=key)],
                bind=key, toggle=True, action=key + ".tap", on={"fill": K, "color": W})

def light_card(key, name, entity, icon="lightbulb"):
    sources[key] = {"ha": entity}
    actions[key + ".tap"] = {"ha": "light.toggle", "on": "light.turn_on", "off": "light.turn_off", "entity_id": entity}
    sources[key + "_level"] = {"ha": entity, "attribute": "brightness", "percent_of": 255}
    actions[key + ".level"] = {"ha": "light.turn_on", "entity_id": entity, "value_key": "brightness_pct"}
    data.update({key: False, key + "_level": 0})
    return {"type": "light", "label": name, "icon": icon, "bind": key, "action": key + ".tap", "level": key + "_level", "action_level": key + ".level"}

def blind_tile(key, name, entity):
    sources[key] = {"ha": entity}
    actions[key + ".tap"] = {"ha": "cover.toggle", "entity_id": entity}
    data[key] = "closed"
    o = {"when": key, "is": "open"}; c = {"unless": key, "is": "open"}
    return tile([{"type": "icon", "icon": "sun", "size": 24, "anchor": "left", "x": 10, **o}, {"type": "icon", "icon": "moon", "size": 24, "anchor": "left", "x": 10, **c},
                 T(name, 14, anchor="left", x=42, y=-8), T("Blind open", 11, font="regular", anchor="left", x=42, y=8, **o),
                 T("Blind closed", 11, font="regular", anchor="left", x=42, y=8, **c)],
                bind=key, action=key + ".tap", fill=G, on={"fill": W}, **{"is": "open"})

def push(name, icon, action):
    return tile([{"type": "icon", "icon": icon, "size": 34, "x": 10, "y": 8}, T(name, 15, anchor="bottom-left", x=10, y=-10)], action=action, down={"fill": K, "color": W})

def window(label, icon, child, **m):
    return {"type": "card", "label": label, "icon": icon, "children": [{**child, "grow": 1}], **m}

LIGHTS = [("bedside", "Bedside", "light.bedroom_bedside", "moon"), ("headboard", "Headboard", "light.bedroom_headboard", "lightbulb-filament"),
          ("tall", "Tall lamp", "light.living_room_tall_lamp", "lightbulb"), ("short", "Short lamp", "light.living_room_short_lamp", "lightbulb"),
          ("bar_l", "Bar left", "light.office_light_bar_left", "lightning"), ("bar_r", "Bar right", "light.office_light_bar_right", "lightning"),
          ("shoot", "Shooting", "light.shooting_lights", "camera"), ("strip", "Strip", "light.office_shooting_table", "star")]
actions["all_off"] = {"ha": "light.turn_off", "entity_id": [e for _, _, e, _ in LIGHTS]}
actions["filming"] = {"ha": "scene.turn_on", "entity_id": "scene.filming"}

AC = "climate.living_room_ac"
sources.update({"ac": {"ha": AC}, "ac_target": {"ha": AC, "attribute": "temperature"}})
actions.update({"ac.set": {"ha": "climate.set_temperature", "entity_id": AC, "value_key": "temperature"},
                "ac.tap": {"ha": "climate.toggle", "on": "climate.turn_on", "off": "climate.turn_off", "entity_id": AC}})
data.update({"ac": "off", "ac_target": 22})
aircon = {"type": "card", "label": "Air con", "icon": "snowflake", "gap": 6, "children": [
    {"type": "stepper", "bind": "ac_target", "action": "ac.set", "min": 18, "max": 30, "step": 1, "unit": "°", "size": 32, "style": "title"},
    {**tile([{"type": "icon", "icon": "power", "size": 22, "anchor": "left", "x": 12}, T("Cooling", 14, anchor="left", x=42, unless="ac", **{"is": "off"}), T("Off", 14, anchor="left", x=42, when="ac", **{"is": "off"})],
            bind="ac", action="ac.tap", fill=K, color=W, on={"fill": W, "color": K}, **{"is": "off"}), "grow": 1}]}

sources.update({"wx": {"ha": "weather.forecast_home", "attribute": "temperature"}, "wx_cond": {"ha": "weather.forecast_home"}, "wx_fc": {"forecast": "weather.forecast_home"},
                "in_t": {"ha": "sensor.ir_repeater_temperature"}, "in_h": {"history": "sensor.ir_repeater_temperature", "hours": 24, "points": 48}})
data.update({"wx": 12, "wx_cond": "partlycloudy", "wx_fc": [], "in_t": 21.4, "in_h": []})
weather = {"type": "weather", "label": "Outside", "icon": "sun-horizon", "bind": "wx", "unit": "°", "condition": "wx_cond", "forecast": "wx_fc"}
inside = {"type": "chart", "label": "Inside, 24 h", "icon": "thermometer", "bind": "in_t", "unit": "°", "precision": 1, "history": "in_h", "kind": "line"}

P = "media_player.living_room_spotify"
sources.update({"play": {"ha": P}, "play_title": {"ha": P, "attribute": "media_title"}, "play_artist": {"ha": P, "attribute": "media_artist"}, "art": {"picture": {"ha": P}}})
actions.update({"play.tap": {"ha": "media_player.media_play_pause", "entity_id": P}, "play.next": {"ha": "media_player.media_next_track", "entity_id": P},
                "play.prev": {"ha": "media_player.media_previous_track", "entity_id": P}})
data.update({"play": "idle", "play_title": "Nothing playing", "play_artist": "", "art": ""})
player = {"type": "card", "label": "Spotify", "icon": "music-notes", "gap": 4, "children": [
    {"type": "text", "bind": "play_title", "style": "title"}, {"type": "text", "bind": "play_artist"}, {"type": "space"},
    {"type": "row", "align": "center", "cross": "center", "gap": 26, "children": [
        {"type": "key", "icon": "skip-back", "size": 64, "action": "play.prev"},
        {"type": "key", "icon": "play", "icon_on": "pause", "bind": "play", "size": 84, "action": "play.tap"},
        {"type": "key", "icon": "skip-forward", "size": 64, "action": "play.next"}]}]}

def grid(cols, rows, kids, gap=8): return {"type": "grid", "cols": cols, "rows": rows, "gap": gap, "children": kids}
def page(pid, title, cols, rows, cards): return {"id": pid, "title": title, "root": grid(cols, rows, cards, 10)}

wide = tile([{"type": "icon", "icon": "power", "size": 24, "anchor": "left", "x": 10}, T("All off", 14, anchor="left", x=42, y=-8), T("Every light", 11, font="regular", anchor="left", x=42, y=8)], action="all_off", down={"fill": K, "color": W})
home = page("home", "Home", 4, 12, [
    {"type": "clock", "label": "Now", "icon": "clock", "hours": "24", "date": True, "span": [2, 5]},
    {**weather, "span": [2, 5]},
    window("Lights", "lightbulb", grid(3, 2, [light_tile(*l) for l in LIGHTS[:6]]), span=[2, 7]),
    window("House", "house", grid(1, 4, [blind_tile("bed_blind", "Bedroom", "cover.bedroom_blind"), blind_tile("lounge_blind", "Lounge", "cover.lounge_blind"),
                                         blind_tile("office_blind", "Office", "cover.office_blind"), wide], 6), span=[1, 7]),
    {**inside, "span": [1, 3]}, {**aircon, "span": [1, 4]}])
music = page("music", "Music", 4, 3, [
    {"type": "image", "label": "Now playing", "icon": "music-notes", "bind": "art", "span": [2, 3]},
    {**player, "span": [2, 2]},
    window("Scenes", "star", grid(2, 1, [push("Filming", "camera", "filming"), push("All lights off", "power", "all_off")]), span=[2, 1])])
office = page("office", "Office", 3, 2, [
    light_card("bar_l", "Light bar left", "light.office_light_bar_left"), light_card("bar_r", "Light bar right", "light.office_light_bar_right"),
    light_card("shoot", "Shooting lights", "light.shooting_lights", "camera"), light_card("strip", "Light strip", "light.office_shooting_table", "lightning"),
    light_card("tall", "Tall lamp", "light.living_room_tall_lamp", "lightbulb-filament"), light_card("short", "Short lamp", "light.living_room_short_lamp")])
scene = {"scene": 0, "look": "os7", "pixel_type": False, "pages": [home, music, office], "data": data, "sources": sources, "actions": actions}
json.dump(scene, open("home-e1003.json", "w"), indent=1, ensure_ascii=False)
print(len(json.dumps(scene)), "bytes")
