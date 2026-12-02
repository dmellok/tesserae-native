"""The house on the reTerminal E1003, in the System 7 look: its 10.3 inches lying down, 3 x 2 windows a page."""
import json
sources, actions, data = {}, {}, {}
KEY = 50   # a key's side: a finger, not a stylus

def light(key, name, entity, icon="lightbulb", level=True):
    sources[key] = {"ha": entity}
    actions[key + ".tap"] = {"ha": "light.toggle", "on": "light.turn_on", "off": "light.turn_off", "entity_id": entity}
    data[key] = False
    node = {"type": "light", "label": name, "icon": icon, "bind": key, "action": key + ".tap"}
    if level:
        sources[key + "_level"] = {"ha": entity, "attribute": "brightness", "percent_of": 255}
        actions[key + ".level"] = {"ha": "light.turn_on", "entity_id": entity, "value_key": "brightness_pct"}
        data[key + "_level"] = 0
        node.update(level=key + "_level", action_level=key + ".level")
    return node

def keys_card(label, icon, state_key, keys):
    """A window with what something is, and a row of large keys under it."""
    return {"type": "card", "label": label, "icon": icon, "gap": 6, "children": [
        {"type": "state_line"} if False else {"type": "text", "bind": state_key, "style": "title"},
        {"type": "space"},
        {"type": "row", "align": "between", "cross": "center", "children": [
            {"type": "key", "icon": i, "size": KEY, "action": a, **extra} for i, a, extra in keys]}]}

def blind(key, name, entity):
    sources[key] = {"ha": entity}
    data[key] = "closed"
    made = []
    for icon, service in (("arrow-up", "open_cover"), ("pause", "stop_cover"), ("arrow-down", "close_cover")):
        actions[f"{key}.{service}"] = {"ha": "cover." + service, "entity_id": entity}
        made.append((icon, f"{key}.{service}", {}))
    return keys_card(name, "garage", key, made)

P = "media_player.living_room_spotify"
sources.update({"play": {"ha": P}, "play_title": {"ha": P, "attribute": "media_title"}, "play_artist": {"ha": P, "attribute": "media_artist"}})
actions.update({"play.tap": {"ha": "media_player.media_play_pause", "entity_id": P}, "play.next": {"ha": "media_player.media_next_track", "entity_id": P},
                "play.prev": {"ha": "media_player.media_previous_track", "entity_id": P}})
data.update({"play": "idle", "play_title": "Nothing playing", "play_artist": ""})
player = {"type": "card", "label": "Spotify", "icon": "music-notes", "gap": 2, "span": [2, 1], "children": [
    {"type": "text", "bind": "play_title", "style": "title"},
    {"type": "text", "bind": "play_artist"},
    {"type": "space"},
    {"type": "row", "align": "center", "cross": "center", "gap": 28, "children": [
        {"type": "key", "icon": "skip-back", "size": KEY, "action": "play.prev"},
        {"type": "key", "icon": "play", "icon_on": "pause", "bind": "play", "size": KEY + 12, "action": "play.tap"},
        {"type": "key", "icon": "skip-forward", "size": KEY, "action": "play.next"}]}]}

AC = "climate.living_room_ac"
sources["ac_target"] = {"ha": AC, "attribute": "temperature"}
data["ac_target"] = 18
def degree(n):
    actions[f"ac.{n}"] = {"ha": "climate.set_temperature", "entity_id": AC, "data": {"temperature": n}}
    return {"type": "box", "w": 38, "h": KEY, "radius": 8, "fill": "#ffffff", "border": "#000000", "border_width": 2, "color": "#000000",
            "bind": "ac_target", "is": n, "action": f"ac.{n}", "on": {"fill": "#000000", "color": "#ffffff"},
            "down": {"fill": "#000000", "color": "#ffffff"},
            "children": [{"type": "text", "text": f"{n}°", "anchor": "center", "font": "outfit", "font_size": 20}]}
ac = {"type": "card", "label": "Air con", "icon": "snowflake", "gap": 6, "children": [
    {"type": "text", "text": "Set to", "style": "title"},
    {"type": "space"},
    {"type": "row", "align": "between", "cross": "center", "children": [degree(n) for n in (18, 20, 22, 24)]}]}

sources.update({"wx": {"ha": "weather.forecast_home", "attribute": "temperature"}, "wx_cond": {"ha": "weather.forecast_home"}, "wx_fc": {"forecast": "weather.forecast_home"}})
data.update({"wx": 12, "wx_cond": "partlycloudy", "wx_fc": []})
weather = {"type": "weather", "label": "Outside", "icon": "sun-horizon", "bind": "wx", "unit": "°", "condition": "wx_cond", "forecast": "wx_fc"}
actions["filming"] = {"ha": "scene.turn_on", "entity_id": "scene.filming"}

def page(pid, title, cards):
    return {"id": pid, "title": title, "root": {"type": "grid", "cols": 3, "rows": 2, "gap": 12, "children": cards}}

LIGHTS = ["light.bedroom_bedside", "light.bedroom_headboard", "light.living_room_tall_lamp", "light.living_room_short_lamp",
          "light.office_light_bar_left", "light.office_light_bar_right", "light.shooting_lights", "light.office_shooting_table"]
actions["all_off"] = {"ha": "light.turn_off", "entity_id": LIGHTS}
pages = [
    page("bedroom", "Bedroom", [light("bedside", "Bedside", "light.bedroom_bedside"),
                                light("headboard", "Headboard", "light.bedroom_headboard", "lightbulb-filament"),
                                blind("bed_blind", "Bedroom blinds", "cover.bedroom_blind"),
                                {"type": "button", "label": "All lights off", "icon": "power", "action": "all_off"},
                                {**weather, "span": [2, 1]}]),
    page("living", "Living", [light("tall", "Tall lamp", "light.living_room_tall_lamp", "lightbulb-filament"),
                              light("short", "Short lamp", "light.living_room_short_lamp"),
                              blind("lounge_blind", "Lounge blinds", "cover.lounge_blind"), ac, player]),
    page("office", "Office", [light("bar_l", "Light bar left", "light.office_light_bar_left"),
                              light("bar_r", "Light bar right", "light.office_light_bar_right"),
                              blind("office_blind", "Office blinds", "cover.office_blind"),
                              light("shoot", "Shooting lights", "light.shooting_lights", "camera"),
                              light("strip", "Light strip", "light.office_shooting_table", "lightning"),
                              {"type": "button", "label": "Filming", "icon": "camera", "action": "filming"}]),
    page("house", "House", [blind("all_blinds", "All blinds", "cover.all_blinds"),
                            {"type": "clock", "label": "Now", "icon": "clock", "hours": "24", "date": True, "span": [2, 1]},
                            {"type": "button", "label": "All lights off", "icon": "power", "action": "all_off"},
                            {**weather, "span": [2, 1]}]),
]
scene = {"scene": 0, "look": "os7", "pages": pages, "data": data, "sources": sources, "actions": actions}
json.dump(scene, open("home-e1003.json", "w"), indent=1, ensure_ascii=False)
print(len(json.dumps(scene)), "bytes")
