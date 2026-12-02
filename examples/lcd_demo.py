"""A page for a lit screen, drawn from scratch: an evening at home."""
import json
INK, SOFT, DIM = "#F6F4FF", "#B9BEDF", "#7F86B3"
CARD, CARD2 = "#232858", "#191C42"
AMBER, EMBER = "#FFC15A", "#FF7B3A"
NIGHT = "#12122E"
actions, data = {}, {"playing": True, "progress": 38, "track": "Weightless", "artist": "Marconi Union",
                     "inside": 21.4, "humidity": 46, "power": 412, "power_h": [220, 180, 160, 240, 520, 430, 380, 610, 412, 390, 440, 412],
                     "outside": 12, "target": 21.5}

def T(text, x, y, size, color=INK, font="semibold", **more):
    return {"type": "text", "text": text, "x": x, "y": y, "font": font, "font_size": size, "color": color, **more}

def tile(x, key, name, icon, on):
    data[key] = on
    actions[key + ".tap"] = {"set": key}
    return {"type": "box", "x": x, "y": 296, "w": 170, "h": 152, "radius": 28, "fill": CARD, "fill_to": CARD2, "color": INK,
            "bind": key, "toggle": True, "action": key + ".tap",
            "on": {"fill": AMBER, "fill_to": EMBER, "color": NIGHT, "shadow": EMBER, "shadow_blur": 34, "shadow_y": 10, "shadow_opa": 45},
            "down": {"move": [0, 3]},
            "children": [
                {"type": "icon", "icon": icon, "size": 34, "x": 20, "y": 20},
                # the little lamp that says which it is
                {"type": "box", "anchor": "top-right", "x": -20, "y": 24, "w": 38, "h": 22, "radius": "full", "fill": "#0B0C22", "fill_opa": 35, "children": [
                    {"type": "box", "anchor": "right", "x": -3, "w": 16, "h": 16, "radius": "full", "fill": "#FFFFFF", "when": key},
                    {"type": "box", "anchor": "left", "x": 3, "w": 16, "h": 16, "radius": "full", "fill": DIM, "unless": key}]},
                T(name, 20, -44, 20, None, anchor="bottom-left"),
                {"type": "text", "text": "On", "anchor": "bottom-left", "x": 20, "y": -20, "font": "regular", "font_size": 15, "when": key},
                {"type": "text", "text": "Off", "anchor": "bottom-left", "x": 20, "y": -20, "font": "regular", "font_size": 15, "color": DIM, "unless": key}]}

def chip(x, w, label, key, unit, precision=0):
    return {"type": "box", "x": x, "y": 214, "w": w, "h": 62, "radius": 20, "fill": CARD, "fill_opa": 70, "children": [
        T(label, 16, 10, 11, DIM, letter_space=2),
        {"type": "text", "bind": key, "unit": unit, "precision": precision, "x": 16, "y": 26, "font": "outfit", "font_size": 26, "color": INK}]}

def round_key(x, y, size, icon, action, primary=False):
    actions[action] = {"set": "playing"} if primary else {"set": "skip"}
    look = {"fill": AMBER, "fill_to": EMBER, "color": NIGHT} if primary else {"fill": "#FFFFFF", "fill_opa": 10, "color": INK}
    node = {"type": "box", "x": x, "y": y, "w": size, "h": size, "radius": "full", **look, "action": action, "down": {"move": [0, 2]},
            "children": [{"type": "icon", "icon": icon, "size": size // 2, "anchor": "center"}]}
    if primary:
        node.update(bind="playing", toggle=True)
        node["children"] = [{"type": "icon", "icon": "pause", "size": size // 2, "anchor": "center", "when": "playing"},
                            {"type": "icon", "icon": "play", "size": size // 2, "anchor": "center", "unless": "playing"}]
    return node

record = {"type": "box", "x": 18, "y": 18, "w": 118, "h": 118, "radius": 22, "fill": EMBER, "fill_to": "#C2357E", "clip": True, "children": [
    {"type": "box", "anchor": "center", "w": 92, "h": 92, "radius": "full", "fill": "#17102B"},
    {"type": "arc", "anchor": "center", "w": 74, "h": 74, "start": 20, "end": 110, "width": 3, "color": "#5B4A86", "spin": {"bind": "playing", "period": 2400}},
    {"type": "arc", "anchor": "center", "w": 56, "h": 56, "start": 200, "end": 300, "width": 3, "color": "#5B4A86", "spin": {"bind": "playing", "period": 2400}},
    {"type": "box", "anchor": "center", "w": 30, "h": 30, "radius": "full", "fill": AMBER},
    {"type": "box", "anchor": "center", "w": 8, "h": 8, "radius": "full", "fill": "#17102B"}]}

player = {"type": "box", "x": 420, "y": 112, "w": 344, "h": 154, "radius": 30, "fill": "#2C3270", "fill_to": "#1C1F4A",
          "shadow": "#05061A", "shadow_blur": 40, "shadow_y": 14, "shadow_opa": 60, "children": [
    record,
    T("NOW PLAYING", 154, 20, 11, AMBER, letter_space=2),
    {"type": "text", "bind": "track", "x": 154, "y": 36, "w": 176, "font": "semibold", "font_size": 24, "color": INK},
    {"type": "text", "bind": "artist", "x": 154, "y": 66, "w": 176, "font": "regular", "font_size": 15, "color": SOFT},
    round_key(154, 98, 40, "skip-back", "p.prev"),
    round_key(204, 92, 52, "play", "p.toggle", primary=True),
    round_key(266, 98, 40, "skip-forward", "p.next")]}

root = {"type": "box", "fill": "#11122E", "clip": True, "children": [
    # two soft lights behind everything
    {"type": "box", "x": 500, "y": -190, "w": 460, "h": 460, "radius": "full", "fill": EMBER, "fill_opa": 10},
    {"type": "box", "x": -160, "y": 260, "w": 420, "h": 420, "radius": "full", "fill": "#5A4BFF", "fill_opa": 11},
    T("GOOD EVENING", 38, 30, 13, AMBER, letter_space=4),
    T("19:41", 32, 40, 118, INK, font="outfit"),
    T("Wednesday 2 December", 38, 172, 19, SOFT, font="regular"),
    # outside
    {"type": "box", "anchor": "top-right", "x": -36, "y": 28, "w": 190, "h": 64, "radius": "full", "fill": "#FFFFFF", "fill_opa": 8, "children": [
        {"type": "icon", "icon": "cloud-sun", "size": 34, "anchor": "left", "x": 18, "color": AMBER},
        {"type": "text", "bind": "outside", "unit": "°", "anchor": "left", "x": 64, "y": -10, "font": "outfit", "font_size": 26, "color": INK},
        {"type": "text", "text": "Partly cloudy", "anchor": "left", "x": 64, "y": 14, "font": "regular", "font_size": 13, "color": SOFT}]},
    player,
    chip(36, 112, "INSIDE", "inside", "°", 1), chip(160, 100, "HUMIDITY", "humidity", "%"),
    {"type": "box", "x": 272, "y": 214, "w": 132, "h": 62, "radius": 20, "fill": CARD, "fill_opa": 70, "children": [
        T("POWER", 16, 10, 11, DIM, letter_space=2),
        {"type": "text", "bind": "power", "unit": " W", "x": 16, "y": 26, "font": "outfit", "font_size": 26, "color": INK}]},
    tile(36, "living", "Living room", "lightbulb-filament", True), tile(222, "kitchen", "Kitchen", "lightbulb", False),
    tile(408, "bedroom", "Bedroom", "moon", False), tile(594, "porch", "Porch", "door", True),
]}
scene = {"scene": 0, "pad": 0, "theme": "dark", "palette": {"accent": AMBER, "text": INK, "line": "#2E3470"},
         "pages": [{"id": "evening", "title": "Evening", "root": root}], "data": data, "actions": actions}
json.dump(scene, open("scenes/lcd-demo.json", "w"), indent=1, ensure_ascii=False)
print(len(json.dumps(scene)), "bytes")
