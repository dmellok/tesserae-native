"""A wrist terminal from an atomic-age future that never was: a green phosphor
tube in a worn steel case, with real knobs. Our own drawing, names and layout."""
import json, math
G, GD, GX, TUBE = "#3DFF7F", "#1E8A45", "#0E3D1F", "#04110A"
STEEL, STEEL2, RUST, DARK = "#55584A", "#33362C", "#B5562A", "#17180F"
def T(text, x0, y0, size, color=G, font="pixel-bold", **m):
    n = {"type": "text", "text": text, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m)
    return {k: v for k, v in n.items() if v is not None}
def V(key, x0, y0, size, color=G, font="pixel-bold", **m):
    n = {"type": "text", "bind": key, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m); return n
def B(x0, y0, w, h, **m):
    n = {"type": "box", "x": x0, "y": y0, "w": w, "h": h}; n.update(m); return n
def L(points, width=3, color=G, **m): return {"type": "line", "points": points, "width": width, "color": color, "rounded": False, **m}
def I(name, size, **m): return {"type": "icon", "icon": name, "size": size, **m}

ROOMS = [("living", "LIVING ROOM", True), ("kitchen", "KITCHEN", False), ("bedroom", "BEDROOM", False), ("porch", "PORCH", True)]
data = {"power": 412, "inside": 21.4, "humidity": 46, "water": 78, "track": "WEIGHTLESS", "playing": True, "heat": True, "lamp": True}
actions = {"heat": {"set": "heat"}, "lamp": {"set": "lamp"}, "playing": {"set": "playing"}}
for key, _, on in ROOMS: data[key] = on; actions[key] = {"set": key}

# the house, drawn in lines: a lamp in each room that is lit
def house(x, y):
    w = [L([[x, y + 70], [x + 90, y], [x + 180, y + 70]], 4), L([[x + 14, y + 62], [x + 14, y + 190], [x + 166, y + 190], [x + 166, y + 62]], 4),
         L([[x + 14, y + 126], [x + 166, y + 126]], 3, GD), L([[x + 90, y + 62], [x + 90, y + 190]], 3, GD),
         L([[x + 128, y + 18], [x + 128, y - 6], [x + 150, y - 6], [x + 150, y + 36]], 4)]
    for (key, _, _), (cx, cy) in zip(ROOMS, [(52, 94), (128, 94), (52, 158), (128, 158)]):
        w.append(B(x + cx - 17, y + cy - 15, 34, 30, fill=G, when=key))
        w.append(B(x + cx - 17, y + cy - 15, 34, 30, border=GD, border_width=2, unless=key))
    return w

def stat(i, label, key, unit, lo, hi, precision=0):
    y = 78 + i * 44
    return [T(label, 272, y, 16, GD), V(key, 0, y, 16, G, anchor="top-right", x=-22, unit=unit, precision=precision),
            {"type": "bar", "x": 272, "y": y + 22, "w": 306, "bind": key, "min": lo, "max": hi, "size": 10, "color": G, "track": GX}]

def row(i, key, name):
    y = 262 + i * 26
    return B(266, y, 318, 24, bind=key, toggle=True, action=key, color=G, on={"fill": G, "color": TUBE}, children=[
        T(">", 6, 4, 16, None), T(name, 28, 4, 16, None), T("ON", 0, 4, 16, None, anchor="top-right", x=-8, when=key), T("--", 0, 4, 16, None, anchor="top-right", x=-8, unless=key)])

tabs = []
for i, (word, x) in enumerate([("STATUS", 20), ("ROOMS", 144), ("DATA", 252), ("RADIO", 346)]):
    if i == 0: tabs += [B(x - 8, 10, 112, 34, border=G, border_width=3), B(x - 5, 41, 106, 6, fill=TUBE)]
    tabs.append(T(word, x + (4 if i == 0 else 0), 18, 16, G if i == 0 else GD))
screen = B(52, 30, 604, 420, radius=30, fill=TUBE, border="#000000", border_width=6, clip=True, children=[
    B(60, -120, 480, 360, radius="full", fill=G, fill_opa=5),                       # the tube's glow
    L([[0, 44], [8, 44]], 3), L([[116, 44], [600, 44]], 3), *tabs, T("19:41", 0, 18, 16, GD, anchor="top-right", x=-22),
    *house(36, 96), T("ALL SYSTEMS NOMINAL", 20, 300, 16, G), T("4 ROOMS . 2 LIT", 20, 322, 16, GD, font="pixel"),
    T("CONDITION", 272, 56, 16, G, letter_space=2),
    *stat(0, "POWER", "power", "W", 0, 1000), *stat(1, "HEAT", "inside", "", 10, 30, 1), *stat(2, "HUMID", "humidity", "%", 0, 100), *stat(3, "WATER", "water", "%", 0, 100),
    *[row(i, key, name) for i, (key, name, _) in enumerate(ROOMS)],
    B(14, 370, 576, 3, fill=GD),
    T("NOW", 20, 384, 16, GD, font="pixel"), V("track", 70, 384, 16, G), T("STN 02", 0, 384, 16, GD, font="pixel", anchor="top-right", x=-22),
    *[B(0, y, "100%", 2, fill="#000000", fill_opa=28) for y in range(0, 420, 6)]])     # scan lines

def screw(x, y): return B(x, y, 18, 18, radius="full", fill="#1F2019", border="#6B6E5C", border_width=2, children=[L([[4, 9], [14, 9]], 2, "#6B6E5C")])
def key(y, word, bind):
    return B(684, y, 92, 50, radius=8, fill="#6A6D5B", fill_to="#494C3D", border="#14150E", border_width=3, shadow="#0B0B07", shadow_y=5, color="#101108",
             bind=bind, toggle=True, action=bind, down={"move": [0, 4], "shadow": "#0B0B07", "shadow_y": 1}, on={"move": [0, 3], "shadow": "#0B0B07", "shadow_y": 2, "fill": "#8A8D76", "fill_to": "#62654F"},
             children=[T(word, 0, 0, 16, None, anchor="center", x=-10), B(0, 0, 10, 10, anchor="right", x=-10, radius="full", fill="#2A2B20", unless=bind),
                       B(0, 0, 10, 10, anchor="right", x=-10, radius="full", fill=G, shadow=G, shadow_blur=10, shadow_y=0, shadow_opa=80, when=bind)])
ticks = []
for i in range(9):
    a = math.radians(150 + i * 30); r1, r2 = 46, 54
    ticks.append(L([[58 + r1 * math.cos(a), 58 + r1 * math.sin(a)], [58 + r2 * math.cos(a), 58 + r2 * math.sin(a)]], 3, "#C9CBB5"))
dial = B(672, 44, 116, 116, children=[*ticks, B(18, 18, 80, 80, radius="full", fill="#2B2D24", fill_to="#14150F", border="#0C0C08", border_width=4, shadow="#0B0B07", shadow_y=6),
    B(34, 34, 48, 48, radius="full", fill="#6A6D5B", fill_to="#3F4234"), L([[58, 58], [80, 40]], 5, RUST)])
root = B(0, 0, "100%", "100%", fill=STEEL, fill_to=STEEL2, children=[
    B(8, 8, 784, 464, radius=34, border="#20211A", border_width=4), B(40, 18, 628, 444, radius=38, fill=DARK, shadow="#0B0B07", shadow_blur=18, shadow_y=0, shadow_opa=70),
    screen, screw(18, 18), screw(18, 444), screw(764, 18), screw(764, 444),
    B(14, 150, 22, 180, radius=6, fill=RUST, fill_opa=22), 
    dial, T("TUNE", 0, 166, 16, "#1B1C14", anchor="top-right", x=-50),
    key(206, "LAMP", "lamp"), key(270, "HEAT", "heat"), key(334, "PLAY", "playing"),
    B(686, 404, 88, 30, radius=6, fill="#14150E", children=[B(0, 0, 12, 12, anchor="left", x=12, radius="full", fill=G, shadow=G, shadow_blur=12, shadow_y=0, shadow_opa=90), T("PWR", 0, 0, 16, "#6B6E5C", font="pixel", anchor="right", x=-8)])])
scene = {"scene": 0, "pad": 0, "theme": "dark", "palette": {"accent": G, "text": G, "muted": GD, "line": GX, "page": STEEL2, "card": TUBE},
         "pages": [{"id": "unit", "root": root}], "data": data, "actions": actions}
json.dump(scene, open("scenes/lcd-wasteland.json", "w"), indent=1, ensure_ascii=False)
print(len(json.dumps(scene)), "bytes")
