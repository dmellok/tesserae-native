"""Five more pages for a lit screen, each in a style of its own. All are drawn
from the same free parts; nothing here needs a renderer or firmware change."""
import json, math

def T(text, x0, y0, size, color, font="semibold", **more):
    node = {"type": "text", "text": text, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}
    node.update(more)   # a keyword x or y, with an anchor, takes the place of the positional one
    return {k: v for k, v in node.items() if v is not None}
def B(x0, y0, w, h, **more):
    node = {"type": "box", "x": x0, "y": y0, "w": w, "h": h}
    node.update(more)
    return node
def icon(name, size, **more):
    return {"type": "icon", "icon": name, "size": size, **more}
ROOMS = [("living", "Living room", "lightbulb-filament", True), ("kitchen", "Kitchen", "lightbulb", False),
         ("bedroom", "Bedroom", "moon", False), ("porch", "Porch", "door", True)]
BASE = {"playing": True, "track": "Weightless", "artist": "Marconi Union", "inside": 21.4, "humidity": 46, "power": 412,
        "target": 21.5, "outside": 12, "temp_h": [19, 19.4, 20, 20.6, 21, 21.3, 21.6, 21.4, 21.1, 21.4],
        "power_h": [220, 180, 160, 240, 520, 430, 380, 610, 412, 390, 440, 412]}
def finish(name, root, palette, theme="dark"):
    data = dict(BASE); actions = {"play": {"set": "playing"}, "skip": {"set": "skip"}, "target": {"set": "target"}}
    for key, _, _, on in ROOMS:
        data[key] = on; actions[key] = {"set": key}
    scene = {"scene": 0, "pad": 0, "theme": theme, "palette": palette, "pages": [{"id": name, "root": root}], "data": data, "actions": actions}
    json.dump(scene, open(f"scenes/lcd-{name}.json", "w"), indent=1, ensure_ascii=False)

# 1. Print: a Swiss poster. Paper, black grotesque, one red.
P, K, R = "#F1EEE4", "#111111", "#E3002B"
rows = []
for i, (key, name, _, _) in enumerate(ROOMS):
    y = 96 + i * 64
    rows.append(B(440, y, 328, 64, bind=key, toggle=True, action=key, color=K, down={"fill": "#E4E0D2"}, children=[
        B(0, 0, 328, 2, fill=K),
        T(f"0{i + 1}", 0, 20, 13, R, letter_space=2), T(name, 44, 13, 26, None),
        B(0, 0, 30, 30, anchor="right", x=-2, radius="full", fill=R, when=key),
        B(0, 0, 30, 30, anchor="right", x=-2, radius="full", border=K, border_width=3, unless=key)]))
print_root = B(0, 0, "100%", "100%", fill=P, children=[
    B(32, 28, 736, 6, fill=K), T("HOME", 32, 44, 15, K, letter_space=5), T("WED 02.12", 0, 44, 15, K, anchor="top-right", x=-32, letter_space=3),
    T("Inside", 34, 84, 22, R),
    {"type": "text", "bind": "inside", "precision": 1, "x": 24, "y": 96, "font": "display", "font_size": 176, "color": K},
    T("°C", 356, 128, 34, K, font="display"),
    {"type": "graph", "x": 34, "y": 296, "w": 366, "h": 70, "history": "temp_h", "range": True, "unit": "°"},
    *rows, B(440, 352, 328, 2, fill=K),
    B(0, 384, "100%", 96, fill=K, color=P, children=[
        T("NOW PLAYING", 34, 18, 12, R, letter_space=3),
        {"type": "text", "bind": "track", "x": 34, "y": 38, "font": "semibold", "font_size": 30},
        {"type": "text", "bind": "artist", "x": 240, "y": 50, "font": "regular", "font_size": 17, "color": "#B8B4A6"},
        B(0, 0, 60, 60, anchor="right", x=-34, radius="full", fill=R, color="#FFFFFF", bind="playing", toggle=True, action="play", children=[
            icon("pause", 30, anchor="center", when="playing"), icon("play", 30, anchor="center", unless="playing")]),
        B(0, 0, 48, 48, anchor="right", x=-108, radius="full", border=P, border_width=2, action="skip", children=[icon("skip-forward", 24, anchor="center")])])])
finish("print", print_root, {"accent": K, "text": K, "muted": "#6B675C", "line": "#D8D4C6", "page": P, "card": P}, "light")

# 2. Terminal: phosphor green on black, set in the pixel faces.
G, GD, BK = "#3BFF8A", "#167A41", "#030705"
def frame(x, y, w, h, title, kids):
    # A bar across the top with the title cut out of it, and the rest under it.
    return B(x, y, w, h, border=GD, border_width=2, children=[
        B(0, 0, "100%", 22, fill=GD), T(title, 10, 3, 16, BK, font="pixel-bold"), B(0, 22, "100%", h - 26, children=kids)])
term_rows = []
for i, (key, name, _, _) in enumerate(ROOMS):
    y = 8 + i * 38
    term_rows.append(B(14, y, 322, 34, bind=key, toggle=True, action=key, color=G, on={"fill": G, "color": BK}, children=[
        T("[", 8, 8, 16, None, font="pixel-bold"), T("X", 22, 8, 16, None, font="pixel-bold", when=key), T("]", 36, 8, 16, None, font="pixel-bold"),
        T(name.upper(), 60, 8, 16, None, font="pixel-bold"),
        T("ON", 0, 8, 16, None, font="pixel-bold", anchor="top-right", x=-10, when=key), T("OFF", 0, 8, 16, GD, font="pixel-bold", anchor="top-right", x=-10, unless=key)]))
term_root = B(0, 0, "100%", "100%", fill=BK, children=[
    T("TESSERAE//HOME", 24, 18, 32, G, font="pixel-bold"), T("19:41:07  LINK OK", 0, 28, 16, GD, font="pixel", anchor="top-right", x=-24),
    B(24, 62, 752, 2, fill=GD),
    frame(24, 92, 350, 184, "LIGHTS", term_rows),
    frame(398, 92, 378, 184, "CLIMATE", [
        {"type": "text", "bind": "inside", "precision": 1, "x": 18, "y": 14, "font": "pixel-bold", "font_size": 64, "color": G},
        T("HUM", 232, 20, 16, GD, font="pixel"), {"type": "text", "bind": "humidity", "unit": "%", "x": 286, "y": 20, "font": "pixel-bold", "font_size": 16, "color": G},
        T("OUT", 232, 46, 16, GD, font="pixel"), {"type": "text", "bind": "outside", "unit": " C", "x": 286, "y": 46, "font": "pixel-bold", "font_size": 16, "color": G},
        {"type": "graph", "x": 18, "y": 90, "w": 342, "h": 58, "history": "temp_h"}]),
    frame(24, 300, 482, 156, "AUDIO", [
        {"type": "text", "bind": "track", "x": 18, "y": 10, "font": "pixel-bold", "font_size": 32, "color": G},
        {"type": "text", "bind": "artist", "x": 18, "y": 48, "font": "pixel", "font_size": 16, "color": GD},
        *[B(18 + i * 112, 78, 100, 40, border=G, border_width=2, color=G, action=("play" if i == 1 else "skip"), down={"fill": G, "color": BK},
            **({"bind": "playing", "toggle": True} if i == 1 else {}), children=[T(w, 0, 0, 16, None, font="pixel-bold", anchor="center")])
          for i, w in enumerate(["<< PREV", "PLAY", "NEXT >>"])]]),
    frame(530, 300, 246, 156, "POWER", [
        {"type": "text", "bind": "power", "unit": " W", "x": 18, "y": 8, "font": "pixel-bold", "font_size": 32, "color": G},
        {"type": "graph", "x": 18, "y": 50, "w": 210, "h": 68, "history": "power_h", "kind": "bars"}])])
finish("terminal", term_root, {"accent": G, "text": G, "muted": GD, "line": GD, "page": BK, "card": BK})

# 3. Blocks: flat colour, thick black lines, hard shadows.
Y, PK, BL, GN, W = "#FFD93B", "#FF6FAE", "#4D6BFF", "#19C79A", "#FFFFFF"
def slab(x, y, w, h, fill, kids, **more):
    return B(x, y, w, h, fill=fill, border=K, border_width=4, radius=18, shadow=K, shadow_x=7, shadow_y=7, children=kids, **more)
blocks = []
for i, ((key, name, glyph, _), colour) in enumerate(zip(ROOMS, [PK, BL, GN, "#FF8A3D"])):
    blocks.append(slab(28 + i * 190, 300, 172, 150, W, [
        icon(glyph, 40, x=16, y=14), T(name, 16, -40, 21, None, anchor="bottom-left"),
        T("ON", 16, -14, 15, None, anchor="bottom-left", when=key), T("OFF", 16, -14, 15, None, anchor="bottom-left", unless=key)],
        color=K, bind=key, toggle=True, action=key, on={"fill": colour}, down={"move": [5, 5], "shadow": K, "shadow_x": 2, "shadow_y": 2}))
blocks_root = B(0, 0, "100%", "100%", fill=Y, children=[
    T("HELLO,", 30, 14, 30, K, font="outfit"), T("HOME!", 30, 44, 76, K, font="outfit"),
    slab(300, 28, 220, 232, BL, [T("INSIDE", 20, 16, 15, W, letter_space=3),
        {"type": "text", "bind": "inside", "precision": 1, "x": 16, "y": 38, "font": "outfit", "font_size": 76, "color": W},
        {"type": "stepper", "x": 16, "y": 150, "w": 188, "bind": "target", "action": "target", "min": 16, "max": 28, "step": 0.5, "unit": "°", "size": 56}]),
    slab(548, 28, 224, 232, PK, [T("NOW PLAYING", 20, 16, 15, K, letter_space=2),
        {"type": "text", "bind": "track", "x": 20, "y": 44, "w": 190, "font": "outfit", "font_size": 30, "color": K},
        {"type": "text", "bind": "artist", "x": 20, "y": 84, "font": "semibold", "font_size": 16, "color": K},
        B(20, 132, 84, 72, fill=K, color=Y, radius=14, bind="playing", toggle=True, action="play", children=[icon("pause", 38, anchor="center", when="playing"), icon("play", 38, anchor="center", unless="playing")]),
        B(118, 132, 84, 72, fill=W, color=K, border=K, border_width=4, radius=14, action="skip", children=[icon("skip-forward", 34, anchor="center")])]),
    slab(28, 140, 244, 120, W, [T("POWER", 18, 14, 15, K, letter_space=3),
        {"type": "text", "bind": "power", "unit": " W", "x": 18, "y": 36, "font": "outfit", "font_size": 40, "color": K},
        {"type": "graph", "x": 132, "y": 22, "w": 96, "h": 78, "history": "power_h", "kind": "bars"}]),
    *blocks])
finish("blocks", blocks_root, {"accent": K, "text": K, "muted": K, "line": "#E9E9E9", "page": Y, "card": W}, "light")

# 4. Calm: pale, airy, one soft ring to turn the heat by.
SL, MUT, CO = "#2D3142", "#8B90A8", "#FF7A6B"
def cloud(x, y, w, h, kids, **more):
    return B(x, y, w, h, radius=32, fill="#FFFFFF", fill_opa=78, shadow="#B9A6C9", shadow_blur=36, shadow_y=12, shadow_opa=40, children=kids, **more)
calm_rows = []
for i, (key, name, glyph, _) in enumerate(ROOMS):
    calm_rows.append(B(20, 20 + i * 64, 248, 54, radius=20, color=SL, bind=key, toggle=True, action=key, on={"fill": CO, "color": "#FFFFFF"}, children=[
        icon(glyph, 26, anchor="left", x=16), T(name, 54, 0, 18, None, font="regular", anchor="left"),
        B(0, 0, 10, 10, anchor="right", x=-18, radius="full", fill="#FFFFFF", when=key), B(0, 0, 10, 10, anchor="right", x=-18, radius="full", fill="#D6D8E4", unless=key)]))
calm_root = B(0, 0, "100%", "100%", fill="#F4EAEC", clip=True, children=[
    B(-120, -160, 420, 420, radius="full", fill="#FFD0C2", fill_opa=55), B(520, 240, 460, 460, radius="full", fill="#CFC8FF", fill_opa=50),
    T("Good evening", 40, 34, 34, SL, font="regular"), T("Wednesday, 2 December · 12° outside", 42, 80, 16, MUT, font="regular"),
    cloud(40, 128, 288, 312, [
        {"type": "arc", "anchor": "top", "y": 26, "w": 196, "h": 196, "start": 135, "end": 45, "width": 14, "color": CO, "track": "#F0E4E6", "bind": "target", "min": 16, "max": 28, "rounded": True},
        {"type": "text", "bind": "target", "precision": 1, "unit": "°", "anchor": "top", "y": 86, "font": "outfit", "font_size": 54, "color": SL},
        T("heating to", 0, 152, 14, MUT, font="regular", anchor="top"),
        {"type": "stepper", "anchor": "bottom", "y": -18, "w": 232, "bind": "target", "action": "target", "min": 16, "max": 28, "step": 0.5, "unit": "°", "size": 50, "style": "strong"}]),
    cloud(352, 128, 288, 312, calm_rows + [T("46% humidity · 412 W", 0, -20, 14, MUT, font="regular", anchor="bottom")]),
    cloud(664, 128, 96, 312, [
        B(0, 20, 60, 60, anchor="top", radius="full", fill=CO, color="#FFFFFF", bind="playing", toggle=True, action="play", children=[icon("pause", 28, anchor="center", when="playing"), icon("play", 28, anchor="center", unless="playing")]),
        B(0, 96, 48, 48, anchor="top", radius="full", fill="#F1EEF8", color=SL, action="skip", children=[icon("skip-forward", 22, anchor="center")]),
        B(0, 156, 48, 48, anchor="top", radius="full", fill="#F1EEF8", color=SL, action="skip", children=[icon("skip-back", 22, anchor="center")]),
        icon("music-notes", 26, anchor="bottom", y=-24, color=MUT)])])
finish("calm", calm_root, {"accent": CO, "text": SL, "muted": MUT, "line": "#ECE8F4", "page": "#F7E9E4", "card": "#FFFFFF", "card_down": "#F1EEF8"}, "light")

# 5. Cluster: an instrument panel. Black glass, two dials, red needles.
RD, WH, GR = "#FF3B30", "#F5F5F5", "#5C5F66"
def dial(x, key, lo, hi, unit, precision, label):
    ticks = []
    for i in range(13):
        a = math.radians(135 + i * 22.5)
        r1, r2 = (112, 128) if i % 3 == 0 else (120, 128)
        ticks.append({"type": "line", "width": 3 if i % 3 == 0 else 2, "color": WH if i % 3 == 0 else GR, "rounded": False,
                      "points": [[134 + r1 * math.cos(a), 134 + r1 * math.sin(a)], [134 + r2 * math.cos(a), 134 + r2 * math.sin(a)]]})
    return B(x, 56, 268, 268, children=[
        B(0, 0, 268, 268, radius="full", fill="#101114", border="#2A2C31", border_width=3),
        {"type": "arc", "x": 14, "y": 14, "w": 240, "h": 240, "start": 135, "end": 45, "width": 10, "color": RD, "track": "#1E2024", "bind": key, "min": lo, "max": hi},
        *ticks,
        {"type": "text", "bind": key, "precision": precision, "anchor": "center", "y": -8, "font": "outfit", "font_size": 64, "color": WH},
        T(unit, 0, 40, 18, GR, anchor="center"), T(label, 0, 84, 13, RD, anchor="center", letter_space=4)])
lamps = []
for i, (key, name, glyph, _) in enumerate(ROOMS):
    lamps.append(B(300 + (i % 2) * 104, 96 + (i // 2) * 96, 96, 84, radius=14, fill="#15161A", border="#2A2C31", border_width=2, color=GR,
                   bind=key, toggle=True, action=key, on={"border": RD, "color": WH, "fill": "#2A0F0D"}, children=[
        icon(glyph, 30, anchor="top", y=12), T(name.split()[0].upper(), 0, -10, 11, None, anchor="bottom", letter_space=2)]))
cluster_root = B(0, 0, "100%", "100%", fill="#050506", children=[
    T("TESSERAE", 24, 18, 13, GR, letter_space=6), T("19:41", 0, 12, 24, WH, font="outfit", anchor="top"), T("12° OUT", 0, 18, 13, GR, anchor="top-right", x=-24, letter_space=3),
    dial(20, "inside", 10, 30, "°C", 1, "INSIDE"), dial(512, "power", 0, 1000, "W", 0, "POWER"), *lamps,
    B(24, 348, 752, 108, radius=18, fill="#101114", border="#2A2C31", border_width=2, children=[
        B(0, 0, 6, 60, anchor="left", x=18, radius=3, fill=RD),
        {"type": "text", "bind": "track", "x": 40, "y": 22, "font": "outfit", "font_size": 30, "color": WH},
        {"type": "text", "bind": "artist", "x": 40, "y": 62, "font": "regular", "font_size": 16, "color": GR},
        {"type": "graph", "x": 300, "y": 22, "w": 190, "h": 64, "history": "power_h"},
        B(0, 0, 60, 60, anchor="right", x=-170, radius="full", border="#2A2C31", border_width=2, color=WH, action="skip", children=[icon("skip-back", 26, anchor="center")]),
        B(0, 0, 72, 72, anchor="right", x=-88, radius="full", fill=RD, color=WH, bind="playing", toggle=True, action="play", children=[icon("pause", 34, anchor="center", when="playing"), icon("play", 34, anchor="center", unless="playing")]),
        B(0, 0, 60, 60, anchor="right", x=-18, radius="full", border="#2A2C31", border_width=2, color=WH, action="skip", children=[icon("skip-forward", 26, anchor="center")])])])
finish("cluster", cluster_root, {"accent": RD, "text": WH, "muted": GR, "line": "#2A2C31", "page": "#050506", "card": "#101114"})
print("ok")
