"""Four tile pages after four schools of design: Bauhaus, a blueprint,
Art Deco and the new brutalism. All free drawing over the same parts."""
import json, math
def T(text, x0, y0, size, color, font="semibold", **m):
    n = {"type": "text", "text": text, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m)
    return {k: v for k, v in n.items() if v is not None}
def V(key, x0, y0, size, color, font="outfit", **m):
    n = {"type": "text", "bind": key, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m); return n
def B(x0, y0, w, h, **m):
    n = {"type": "box", "x": x0, "y": y0, "w": w, "h": h}; n.update(m); return n
def I(name, size, **m): return {"type": "icon", "icon": name, "size": size, **m}
def L(points, color, width=2, **m): return {"type": "line", "points": points, "color": color, "width": width, "rounded": False, **m}
def polar(cx, cy, r, deg): a = math.radians(deg); return [cx + r * math.cos(a), cy + r * math.sin(a)]
def save(name, base, kids, palette, data, actions, theme="light"):
    root = B(0, 0, "100%", "100%", fill=base, children=kids)
    json.dump({"scene": 0, "pad": 0, "theme": theme, "palette": palette, "pages": [{"id": name, "root": root}], "data": data, "actions": actions},
              open(f"scenes/lcd-{name}.json", "w"), indent=1, ensure_ascii=False)
def sets(*keys): return {k: {"set": k} for k in keys}

# ---- 1. bauhaus ---------------------------------------------------------------------
cream, k, red, blue, yel = "#F1E9D6", "#1A1A1A", "#D8352A", "#1F4E9C", "#F2B81E"
def lamp(x, y, key, name, glyph, fill, ink):
    return B(x, y, 124, 107, fill=cream, border=k, border_width=3, color=k, bind=key, toggle=True, action=key, on={"fill": fill, "color": ink}, down={"move": [2, 2]}, children=[
        I(glyph, 30, x=14, y=12), B(0, 12, 22, 22, anchor="top-right", x=-14, radius="full", border=k, border_width=3, bind=key, on={"fill": k}),
        T(name, 14, 0, 16, None, font="outfit", anchor="bottom-left", y=-12)])
save("bauhaus", cream, [
    B(20, 20, 220, 440, fill=blue, clip=True, children=[
        T("haus", 20, 10, 60, "#FFFFFF", font="outfit"),
        B(30, 110, 160, 160, radius="full", fill=yel, children=[V("time", 0, 0, 46, k, anchor="center")]),
        L([[20, 300], [200, 300]], "#FFFFFF", 3),
        B(0, 330, 110, 110, clip=True, children=[B(-110, 0, 220, 220, radius="full", fill=red)]),
        T("thursday", 124, 352, 18, "#FFFFFF", font="outfit"), T("3 december", 124, 376, 14, "#FFFFFF", font="regular"), B(124, 404, 40, 6, fill=yel)]),
    B(246, 20, 254, 214, fill=red, clip=True, children=[
        T("inside", 18, 14, 16, "#FFFFFF", font="outfit"), V("temp", 16, 46, 76, "#FFFFFF", unit="°", precision=1),
        B(190, -44, 108, 108, radius="full", fill=k), L([[18, 150], [236, 150]], "#FFFFFF", 3),
        T("humidity", 18, 164, 13, "#FFFFFF", font="regular"), V("humidity", 0, 162, 14, "#FFFFFF", anchor="top-right", x=-18, unit=" %", font="semibold"),
        {"type": "bar", "x": 18, "y": 186, "w": 218, "size": 10, "bind": "humidity", "color": "#FFFFFF", "track": "#A8231B"}]),
    B(506, 20, 274, 214, fill=cream, border=k, border_width=3, children=[
        T("energy", 16, 10, 16, k, font="outfit"), T("kwh by day", 16, 32, 12, "#6B655A", font="regular"),
        B(0, 12, 34, 34, anchor="top-right", x=-14, radius="full", fill=yel), B(0, 12, 34, 34, anchor="top-right", x=-34, fill=blue, fill_opa=90),
        {"type": "graph", "x": 16, "y": 62, "w": 240, "h": 134, "history": "week", "kind": "bars", "base": True}]),
    lamp(246, 240, "living", "living", "lightbulb", yel, k), lamp(376, 240, "kitchen", "kitchen", "fire", red, "#FFFFFF"),
    lamp(246, 353, "study", "study", "lightbulb-filament", blue, "#FFFFFF"), lamp(376, 353, "porch", "porch", "door", yel, k),
    B(506, 240, 274, 107, fill=yel, clip=True, children=[
        {"type": "arc", "x": 14, "y": 12, "w": 84, "h": 84, "start": 270, "end": 269, "width": 12, "color": k, "track": "#D9A312", "bind": "solar", "max": 4},
        T("solar", 114, 16, 16, k, font="outfit"), V("solar", 114, 36, 40, k, unit=" kW", precision=1), B(234, 62, 110, 110, radius="full", fill=red)]),
    B(506, 353, 274, 107, fill=cream, border=k, border_width=3, children=[
        T("target", 16, 10, 16, k, font="outfit"), {"type": "stepper", "x": 16, "y": 40, "w": 240, "bind": "target", "action": "target", "min": 16, "max": 26, "step": 0.5, "unit": "°", "size": 52, "style": "strong"}]),
], {"accent": k, "on_accent": cream, "text": k, "muted": "#6B655A", "line": "#D9CFB8", "page": cream, "card": cream, "card_down": "#E2D8C0"},
   {"time": "09:41", "temp": 21.4, "humidity": 46, "week": [9, 12, 8, 14, 11, 7, 10], "solar": 2.6, "target": 21.5, "living": True, "kitchen": False, "study": True, "porch": False},
   sets("living", "kitchen", "study", "porch", "target"))

# ---- 2. blueprint -------------------------------------------------------------------
bg, w, dim, hi = "#103B6E", "#EAF3FF", "#6F9BD1", "#FFD95A"
grid = [L([[x, 0], [x, 480]], "#174781", 1) for x in range(40, 800, 40)] + [L([[0, y], [800, y]], "#174781", 1) for y in range(40, 480, 40)]
def cap(t, x, y, **m): return T(t, x, y, 10, dim, letter_space=3, **m)
def room(name, key, x, y): return [cap(name, x, y), V(key, x, y + 14, 22, w, unit="°", precision=1)]
def bulb(key, x, y):
    return B(x, y, 34, 34, radius="full", border=w, border_width=2, color=w, bind=key, toggle=True, action=key, on={"fill": hi, "color": bg, "border": hi}, children=[I("lightbulb", 18, anchor="center")])
def sheet(x, y, bw, h, kids): return B(x, y, bw, h, border=w, border_width=1, fill=bg, children=[
    L([[0, 8], [0, 0], [8, 0]], w, 3), L([[bw - 9, 0], [bw - 1, 0], [bw - 1, 8]], w, 3), *kids])
save("blueprint", bg, [B(0, 0, 800, 480, children=grid), B(0, 0, 800, 480, children=[
    cap("GROUND FLOOR", 30, 22), T("House systems", 30, 36, 24, w, font="outfit"),
    L([[30, 84], [470, 84]], dim, 1), L([[30, 78], [30, 90]], dim, 1), L([[470, 78], [470, 90]], dim, 1), B(214, 76, 72, 16, fill=bg, children=[T("12.40 m", 0, 0, 11, dim, font="regular", anchor="center")]),
    L([[30, 104], [470, 104], [470, 440], [30, 440], [30, 104]], w, 4),
    L([[270, 104], [270, 200]], w, 3), L([[270, 250], [270, 440]], w, 3), L([[270, 270], [390, 270]], w, 3), L([[430, 270], [470, 270]], w, 3),
    L([[30, 300], [120, 300]], w, 3), L([[160, 300], [270, 300]], w, 3),
    {"type": "arc", "x": 230, "y": 210, "w": 80, "h": 80, "start": 180, "end": 270, "width": 1, "color": dim},
    {"type": "arc", "x": 350, "y": 230, "w": 80, "h": 80, "start": 0, "end": 90, "width": 1, "color": dim},
    L([[210, 440], [250, 440]], bg, 6), L([[210, 440], [210, 400]], dim, 1),
    *room("LIVING", "t_living", 48, 122), *room("KITCHEN", "t_kitchen", 288, 122), *room("BEDROOM", "t_bed", 288, 288), *room("STUDY", "t_study", 48, 318),
    bulb("l_living", 214, 120), bulb("l_kitchen", 418, 120), bulb("l_bed", 418, 390), bulb("l_study", 214, 390),
    B(70, 200, 120, 60, border=dim, border_width=1), cap("SOFA", 108, 224), B(310, 190, 60, 40, border=dim, border_width=1), B(300, 350, 90, 70, border=dim, border_width=1), cap("BED", 330, 378)]),
    sheet(500, 22, 280, 128, [cap("POWER DRAW", 16, 14), V("power", 16, 30, 44, w, unit=" W"),
        {"type": "arc", "anchor": "right", "x": -18, "w": 84, "h": 84, "start": 135, "end": 45, "width": 6, "color": hi, "track": "#1D4F8A", "bind": "power", "max": 3000},
        T("of 3 kW", 16, 92, 12, dim, font="regular")]),
    sheet(500, 162, 280, 136, [cap("WATER · LITRES BY HOUR", 16, 14), {"type": "graph", "x": 16, "y": 36, "w": 248, "h": 84, "history": "water", "kind": "line", "range": True}]),
    sheet(500, 310, 136, 80, [cap("FRONT DOOR", 14, 12), B(14, 32, 108, 36, border=w, border_width=2, color=w, bind="door", toggle=True, action="door", on={"fill": w, "color": bg}, children=[
        I("lock", 18, anchor="left", x=10, when="door"), I("lock-open", 18, anchor="left", x=10, unless="door"), T("LOCKED", 36, 0, 11, None, anchor="left", letter_space=2, when="door"), T("OPEN", 36, 0, 11, None, anchor="left", letter_space=2, unless="door")])]),
    sheet(644, 310, 136, 80, [cap("VENTILATION", 14, 12), {"type": "bar", "x": 14, "y": 44, "w": 108, "size": 14, "bind": "vent", "action": "vent", "color": hi, "track": "#1D4F8A"}]),
    B(500, 402, 280, 56, border=w, border_width=2, children=[L([[140, 0], [140, 56]], w, 1), L([[140, 28], [280, 28]], w, 1),
        cap("DRAWING", 12, 8), T("Systems, live", 12, 24, 15, w), cap("SHEET 01", 152, 9), cap("SCALE 1:100", 152, 37)]),
], {"accent": "#9FD4FF", "on_accent": bg, "text": w, "muted": dim, "line": "#1D4F8A", "page": bg, "card": bg, "card_down": "#174781"},
   {"t_living": 21.4, "t_kitchen": 22.8, "t_bed": 19.2, "t_study": 20.6, "l_living": True, "l_kitchen": False, "l_bed": False, "l_study": True, "power": 1249, "vent": 55, "door": True,
    "water": [2, 1, 1, 0, 0, 3, 14, 22, 9, 4, 3, 6, 11, 5, 3, 2]}, sets("l_living", "l_kitchen", "l_bed", "l_study", "door", "vent"), theme="dark")

# ---- 3. art deco --------------------------------------------------------------------
night, gold, pale, dusk = "#0D0F14", "#D4AF6A", "#F3E9D2", "#8C7A55"
def frame(x, y, fw, h, kids=()): return [B(x, y, fw, h, border=gold, border_width=2), B(x + 6, y + 6, fw - 12, h - 12, border=dusk, border_width=1, children=list(kids))]
def deco(t, x, y, size=11, color=gold, **m): return T(t, x, y, size, color, letter_space=4, **m)
rays = [L([[138, 196], polar(138, 196, 250, 180 + i * 10)], dusk if i % 2 else gold, 1) for i in range(1, 18)]
def mood(i, name):
    return B(14, 44 + i * 50, 196, 42, border=dusk, border_width=1, color=pale, bind="mood", action="mood", value=name, on={"fill": gold, "color": night, "border": gold}, down={"move": [0, 1]}, **{"is": name},
             children=[B(12, 0, 10, 10, anchor="left", fill=gold, bind="mood", on={"fill": night}, **{"is": name}), T(name.upper(), 34, 0, 13, None, anchor="left", letter_space=4)])
def knob(x, glyph, action, big=False):
    s = 60 if big else 46
    return B(x, 0, s, s, anchor="left", radius="full", border=gold, border_width=2, color=night if big else gold, fill=gold if big else None, action=action, down={"move": [0, 2]}, children=[I(glyph, s // 2, anchor="center")])
save("deco", night, [
    *frame(20, 20, 290, 300, [B(0, 0, 276, 196, clip=True, children=[*rays, B(68, 126, 140, 140, radius="full", fill=night, border=gold, border_width=2)]),
        L([[0, 196], [276, 196]], gold, 2), V("time", 0, 140, 34, gold, anchor="top"),
        deco("THURSDAY", 0, 212, anchor="top"), T("The third of December", 0, 234, 16, pale, font="regular", anchor="top"), L([[108, 264], [168, 264]], gold, 1)]),
    *frame(326, 20, 230, 300, [deco("NOW PLAYING", 16, 14), V("track", 16, 40, 30, pale), V("artist", 16, 80, 15, dusk, font="regular"),
        {"type": "arc", "x": 180, "y": 8, "w": 24, "h": 24, "start": 0, "end": 250, "width": 2, "color": gold, "spin": {"bind": "playing", "period": 4000}},
        {"type": "bar", "x": 16, "y": 128, "w": 186, "size": 6, "bind": "progress", "action": "progress", "color": gold, "track": "#2A2620"},
        T("2:10", 16, 142, 11, dusk, font="regular"), T("5:27", 0, 142, 11, dusk, font="regular", anchor="top-right", x=-16),
        B(16, 180, 186, 64, children=[knob(0, "skip-back", "prev"), knob(63, "pause", "playing", True), knob(140, "skip-forward", "next")]),
        L([[16, 262], [202, 262]], dusk, 1)]),
    *frame(572, 20, 208, 300, []), deco("THE ROOM", 592, 40), *[{**mood(i, n), "x": 586, "y": 68 + i * 58, "w": 180, "h": 48} for i, n in enumerate(["Cocktail", "Dinner", "Cinema", "Late"])],
    *frame(20, 336, 182, 124, [deco("CELLAR", 14, 12), V("cellar", 14, 34, 44, pale, unit="°", precision=1), T("steady since noon", 14, 88, 11, dusk, font="regular")]),
    *frame(218, 336, 182, 124, [deco("FIRE", 14, 12), {"type": "arc", "x": 98, "y": 34, "w": 60, "h": 60, "start": 180, "end": 0, "width": 5, "color": gold, "track": "#2A2620", "bind": "fire"},
        *[L([polar(128, 64, 35, 180 + i * 30), polar(128, 64, 41, 180 + i * 30)], gold, 1) for i in range(7)], V("fire", 14, 44, 32, pale, unit="%")]),
    *frame(416, 336, 364, 124, [deco("LAMPS", 14, 12), {"type": "segments", "x": 14, "y": 40, "w": 324, "size": 52, "bind": "lamps", "action": "lamps", "options": ["Low", "Warm", "Bright", "Off"]}]),
], {"accent": gold, "on_accent": night, "text": pale, "muted": dusk, "line": "#2A2620", "page": night, "card": night, "card_down": "#1A1D25"},
   {"time": "20:45", "track": "Blue in Green", "artist": "Miles Davis", "playing": True, "progress": 40, "mood": "Cocktail", "cellar": 12.5, "fire": 60, "lamps": "Warm"},
   sets("mood", "progress", "playing", "lamps", "prev", "next"), theme="dark")

# ---- 4. the new brutalism -----------------------------------------------------------
paper, pink, lime, cyan, sun, lilac = "#FFFDF5", "#FF6B9D", "#B8F23A", "#5CE1E6", "#FFD93D", "#A78BFA"
def slab(x, y, sw, h, fill, kids=(), d=6, r=12, **m):
    return [B(x + d, y + d, sw, h, radius=r, fill=k), B(x, y, sw, h, radius=r, fill=fill, border=k, border_width=3, color=k, children=list(kids), **m)]
def press(x, y, sw, h, fill, kids, **m): return slab(x, y, sw, h, fill, kids, down={"move": [6, 6]}, **m)
def todo(i, key, text):
    return [B(16, 50 + i * 42, 28, 28, radius=6, fill=paper, border=k, border_width=3, color=k, bind=key, toggle=True, action=key, on={"fill": lime}, children=[I("check", 18, anchor="center", when=key)]),
            T(text, 56, 54 + i * 42, 16, k)]
days = [("FRI", "sun", 9), ("SAT", "cloud-sun", 7), ("SUN", "cloud-rain", 6)]
save("brutal", paper, [
    T("TODAY", 24, 10, 54, k, font="outfit"), *slab(224, 26, 150, 40, lime, [T("THU 3 DEC", 0, 0, 16, None, anchor="center")], d=4, r=20),
    *slab(24, 92, 300, 236, pink, [T("TO DO", 16, 12, 20, None, font="outfit"), B(0, 12, 56, 28, anchor="top-right", x=-14, radius=14, fill=k, color=paper, children=[T("2 / 4", 0, 0, 13, None, anchor="center")]),
        *[el for i, (key, t) in enumerate([("t1", "Water the tomatoes"), ("t2", "Post the parcel"), ("t3", "Call the dentist"), ("t4", "Bins out tonight")]) for el in todo(i, key, t)]]),
    *slab(344, 92, 210, 236, sun, [T("OUTSIDE", 16, 12, 20, None, font="outfit"), I("cloud-sun", 60, x=14, y=44), V("out", 0, 40, 64, k, anchor="top-right", x=-14, unit="°"),
        L([[16, 122], [194, 122]], k, 3), *[el for i, (d, g, t) in enumerate(days) for el in (T(d, 20 + i * 62, 134, 13, k), I(g, 28, x=20 + i * 62, y=154), T(f"{t}°", 22 + i * 62, 190, 18, k, font="outfit"))]]),
    *slab(574, 92, 196, 236, cyan, [T("FOCUS", 16, 12, 20, None, font="outfit"),
        {"type": "arc", "anchor": "top", "y": 50, "w": 130, "h": 130, "start": 270, "end": 269, "width": 16, "color": k, "track": paper, "bind": "focus", "max": 25},
        V("focus", 0, 92, 34, k, anchor="top"), T("MIN LEFT", 0, 132, 10, k, anchor="top", letter_space=2), T("round 3 of 4", 0, 0, 13, k, anchor="bottom", y=-14)]),
    *slab(24, 350, 300, 104, lilac, [T("STEPS", 16, 10, 20, None, font="outfit"), V("steps", 16, 40, 40, k), {"type": "graph", "x": 150, "y": 14, "w": 134, "h": 76, "history": "walk", "kind": "bars"}]),
    *press(344, 350, 130, 104, paper, [I("lightbulb", 34, anchor="top", y=14), T("LIGHTS", 0, 0, 14, None, anchor="bottom", y=-14)], bind="lights", toggle=True, action="lights", on={"fill": sun}),
    *press(494, 350, 130, 104, paper, [I("lock", 34, anchor="top", y=14, when="door"), I("lock-open", 34, anchor="top", y=14, unless="door"), T("DOOR", 0, 0, 14, None, anchor="bottom", y=-14)], bind="door", toggle=True, action="door", on={"fill": lime}),
    *press(644, 350, 126, 104, pink, [I("play", 34, anchor="top", y=14), T("START", 0, 0, 14, None, anchor="bottom", y=-14)], action="start"),
], {"accent": k, "on_accent": paper, "text": k, "muted": "#555555", "line": "#D8D4C8", "page": paper, "card": paper, "card_down": "#EEE9DA"},
   {"t1": True, "t2": True, "t3": False, "t4": False, "out": 8, "focus": 17, "steps": 6412, "walk": [3, 5, 4, 8, 6, 9, 6], "lights": True, "door": True}, sets("t1", "t2", "t3", "t4", "lights", "door", "start"))
print("ok")
