"""A three-room control page for a reTerminal Sticky, bound to Home Assistant."""
import json
sources, actions, data = {}, {}, {}
INK, PAPER = "#000000", "#ffffff"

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

def blind(key, name, entity):
    sources[key] = {"ha": entity}
    data[key] = "closed"
    keys = []
    for icon, service in (("arrow-up", "open_cover"), ("pause", "stop_cover"), ("arrow-down", "close_cover")):
        actions[f"{key}.{service}"] = {"ha": "cover." + service, "entity_id": entity}
        keys.append({"icon": icon, "action": f"{key}.{service}"})
    return {"type": "actions", "label": name, "icon": "garage", "bind": key, "keys": keys}

def page(pid, title, sub, mark, top, bottom):
    kids = [
        {"type": "text", "text": title, "x": 20, "y": 6, "font": "outfit", "font_size": 38, "color": INK},
        {"type": "text", "text": sub, "anchor": "top-right", "x": -80, "y": 24, "font": "semibold", "font_size": 12, "letter_space": 3, "color": INK},
        {"type": "box", "anchor": "top-right", "x": -20, "y": 8, "w": 46, "h": 46, "radius": "full", "fill": INK, "color": PAPER, "children": [
            {"type": "icon", "icon": mark, "size": 24, "anchor": "center"}]},
        {"type": "box", "x": 20, "y": 60, "w": 760, "h": 3, "fill": INK},
    ]
    for row_y, row_h, row in ((72, 152, top), (236, 218, bottom)):
        x = 20
        for width, node in row:
            kids.append({**node, "x": x, "y": row_y, "w": width, "h": row_h})
            x += width + 14
    return {"id": pid, "title": title, "root": {"type": "box", "fill": PAPER, "children": kids}}

# the player
P = "media_player.living_room_spotify"
sources.update({"play": {"ha": P}, "play_title": {"ha": P, "attribute": "media_title"}, "play_artist": {"ha": P, "attribute": "media_artist"},
                "play_art": {"picture": {"ha": P}}})
actions.update({"play.tap": {"ha": "media_player.media_play_pause", "entity_id": P}, "play.next": {"ha": "media_player.media_next_track", "entity_id": P},
                "play.prev": {"ha": "media_player.media_previous_track", "entity_id": P}})
data.update({"play": "idle", "play_title": "Nothing playing", "play_artist": ""})
player = {"type": "media", "label": "Spotify", "icon": "music-notes", "bind": "play", "title": "play_title", "artist": "play_artist", "art": "play_art",
          "action": "play.tap", "action_next": "play.next", "action_previous": "play.prev"}
# heating
AC = "climate.living_room_ac"
sources.update({"ac": {"ha": AC, "attribute": "current_temperature"}, "ac_target": {"ha": AC, "attribute": "temperature"}})
actions["ac.set"] = {"ha": "climate.set_temperature", "entity_id": AC, "value_key": "temperature"}
data.update({"ac": 21, "ac_target": 18})
ac = {"type": "climate", "label": "Air con", "icon": "snowflake", "bind": "ac", "target": "ac_target", "unit": "°", "step": 1, "min": 16, "max": 30, "action": "ac.set"}
# weather
sources.update({"wx": {"ha": "weather.forecast_home", "attribute": "temperature"}, "wx_cond": {"ha": "weather.forecast_home"}, "wx_fc": {"forecast": "weather.forecast_home"}})
data.update({"wx": 12, "wx_cond": "partlycloudy", "wx_fc": []})
weather = {"type": "weather", "label": "Outside", "icon": "sun-horizon", "bind": "wx", "unit": "°", "condition": "wx_cond", "forecast": "wx_fc"}
actions["filming"] = {"ha": "scene.turn_on", "entity_id": "scene.filming"}

W3 = 244  # three across: 3*244 + 2*14 = 760
pages = [
    page("living", "Living room", "LAMPS · BLINDS · MUSIC", "television",
         [(W3, light("tall", "Tall lamp", "light.living_room_tall_lamp", "lightbulb-filament")),
          (W3, light("short", "Short lamp", "light.living_room_short_lamp", "lightbulb")),
          (W3, blind("lounge_blind", "Blinds", "cover.lounge_blind"))],
         [(502, player), (W3, ac)]),
    page("bedroom", "Bedroom", "LAMPS · BLINDS · OUTSIDE", "moon",
         [(W3, light("bedside", "Bedside", "light.bedroom_bedside", "lightbulb")),
          (W3, light("headboard", "Headboard", "light.bedroom_headboard", "lightbulb-filament")),
          (W3, blind("bed_blind", "Blinds", "cover.bedroom_blind"))],
         [(373, {"type": "clock", "label": "Now", "icon": "clock", "hours": "24"}), (373, weather)]),
    page("office", "Office", "LIGHT BARS · SHOOTING · BLINDS", "camera",
         [(W3, light("bar_l", "Light bar left", "light.office_light_bar_left", "lightbulb")),
          (W3, light("bar_r", "Light bar right", "light.office_light_bar_right", "lightbulb")),
          (W3, light("shoot", "Shooting lights", "light.shooting_lights", "camera"))],
         [(W3, light("strip", "Light strip", "light.office_shooting_table", "lightning")),
          (W3, blind("office_blind", "Blinds", "cover.office_blind")),
          (W3, {"type": "button", "label": "Filming", "icon": "camera", "action": "filming"})]),
]
scene = {"scene": 0, "pad": 0, "pages": pages, "data": data, "sources": sources, "actions": actions}
json.dump(scene, open("home.json", "w"), indent=1, ensure_ascii=False)
print(len(json.dumps(scene)), "bytes")
