"""Four more pages in the bright tile idiom: energy, security, today, rooms."""
import json
PAGE, CARD, INK, MUTED, FAINT, SOFT = "#F2F0EB", "#FFFFFF", "#1C1D22", "#7B7F8C", "#E6E3DC", "#F6F4EF"
HUES = {"light": ("#F2A900", "#FFF0C2"), "heat": ("#FF6A2B", "#FFE2D2"), "media": ("#2F7CF6", "#DCE9FF"), "air": ("#10B3AC", "#D3F2F0"),
        "blind": ("#8A68F5", "#E8E0FF"), "ok": ("#1FAE6B", "#D8F2E4"), "power": ("#3D5AFE", "#E0E5FF"), "warn": ("#E5484D", "#FFE0E1")}
def T(text, x0, y0, size, color=INK, font="semibold", **m):
    n = {"type": "text", "text": text, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m)
    return {k: v for k, v in n.items() if v is not None}
def V(key, x0, y0, size, color=INK, font="outfit", **m):
    n = {"type": "text", "bind": key, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m); return n
def B(x0, y0, w, h, **m):
    n = {"type": "box", "x": x0, "y": y0, "w": w, "h": h}; n.update(m); return n
def I(name, size, **m): return {"type": "icon", "icon": name, "size": size, **m}
SH = dict(shadow="#8C8572", shadow_blur=22, shadow_y=6, shadow_opa=14)
def card(x, y, w, h, kids, **m): return B(x, y, w, h, radius=22, fill=CARD, children=kids, **SH, **m)
def chip(hue, glyph, size=44, on=False, **m):
    strong, pale = HUES[hue]
    return B(0, 0, size, size, radius=size // 3, fill=strong if on else pale, color="#FFFFFF" if on else strong, children=[I(glyph, size // 2 + 1, anchor="center")], **m)
def meter(x, y, w, hue, share, h=10):
    strong, pale = HUES[hue]
    return B(x, y, w, h, radius=h // 2, fill=pale, clip=True, children=[B(0, 0, max(h, int(w * share)), h, radius=h // 2, fill=strong)])
def topbar(title, glyph, note):
    return [B(16, 12, 40, 40, radius=13, fill=INK, color="#FFFFFF", children=[I(glyph, 22, anchor="center")]), T(title, 68, 14, 28, INK, font="outfit"),
            B(0, 14, 250, 36, anchor="top-right", x=-16, radius=18, fill=CARD, children=[T(note, 16, 0, 14, MUTED, font="regular", anchor="left"), T("10:08", 0, 0, 16, INK, font="outfit", anchor="right", x=-16)])]
def dots(n, at):
    return B(0, 0, n * 16 + 14, 8, anchor="bottom", y=-12, children=[B(i * 16 + (14 if i > at else 0), 0, 22 if i == at else 8, 8, radius=4, fill=INK if i == at else "#C9C5BB") for i in range(n)])
def save(name, kids, accent, data, actions=None):
    root = B(0, 0, "100%", "100%", fill=PAGE, children=kids)
    palette = {"accent": accent, "text": INK, "muted": MUTED, "line": FAINT, "page": PAGE, "card": CARD, "card_down": PAGE, "on_accent": "#FFFFFF"}
    json.dump({"scene": 0, "pad": 0, "theme": "light", "palette": palette, "pages": [{"id": name, "root": root}], "data": data, "actions": actions or {}},
              open(f"scenes/lcd-tiles-{name}.json", "w"), indent=1, ensure_ascii=False)
def switch_tile(x, y, w, h, key, hue, glyph, name, on_word, off_word):
    strong, pale = HUES[hue]
    return B(x, y, w, h, radius=22, fill=CARD, bind=key, toggle=True, action=key, on={"fill": pale, "border": strong, "border_width": 2}, down={"move": [0, 2]}, **SH, children=[
        chip(hue, glyph, on=True, anchor="left", x=14, when=key), chip(hue, glyph, anchor="left", x=14, unless=key),
        T(name, 72, -11, 17, INK, anchor="left"), T(on_word, 72, 11, 14, MUTED, font="regular", anchor="left", when=key), T(off_word, 72, 11, 14, MUTED, font="regular", anchor="left", unless=key)])

# ---- energy ---------------------------------------------------------------------
def flow(x, hue, glyph, label, key, unit, note):
    return card(x, 66, 180, 180, [chip(hue, glyph, 48, on=True, x=16, y=16), T(label, 16, 76, 14, MUTED, font="regular"),
        V(key, 16, 94, 36, unit=unit, precision=1), T(note, 16, 142, 13, HUES[hue][0])])
def appliance(x, hue, glyph, name, state, share):
    return card(x, 358, 180, 90, [chip(hue, glyph, 40, x=14, y=14), T(name, 64, 14, 15, INK), T(state, 64, 34, 13, MUTED, font="regular"), meter(14, 68, 152, hue, share, 8)])
save("energy", [*topbar("Energy", "lightning", "Tuesday 15 Sep"),
    card(16, 66, 384, 276, [T("Using now", 20, 16, 14, MUTED, font="regular"), V("power", 18, 34, 60, unit=" W"),
        B(0, 22, 108, 30, anchor="top-right", x=-18, radius=15, fill="#D8F2E4", children=[I("arrow-down", 16, anchor="left", x=12, color="#1FAE6B"), T("12% today", 32, 0, 13, "#1FAE6B", anchor="left")]),
        {"type": "graph", "x": 20, "y": 118, "w": 344, "h": 118, "history": "today", "kind": "bars"},
        T("00", 20, 244, 12, MUTED, font="regular"), T("12", 0, 244, 12, MUTED, font="regular", anchor="top"), T("now", 0, 244, 12, MUTED, font="regular", anchor="top-right", x=-20)]),
    flow(416, "light", "sun", "Solar", "solar", " kW", "Peak at 13:20"), flow(604, "ok", "plug", "Grid", "grid", " kW", "Exporting"),
    card(416, 262, 368, 80, [{"type": "arc", "anchor": "left", "x": 16, "w": 56, "h": 56, "start": 270, "end": 269, "width": 7, "color": "#1FAE6B", "track": "#D8F2E4", "bind": "battery", "rounded": True},
        I("battery-charging", 22, anchor="left", x=33, color="#1FAE6B"), T("Home battery", 88, -11, 16, INK, anchor="left"), T("Charging · full by 15:40", 88, 11, 13, MUTED, font="regular", anchor="left"),
        V("battery", 0, 0, 30, unit="%", anchor="right", x=-18)]),
    appliance(16, "media", "washing-machine", "Washer", "42 min left", 0.55), appliance(212, "power", "car", "Car", "Charging · 64%", 0.64),
    appliance(408, "heat", "fire", "Heating", "Idle", 0.08), appliance(604, "air", "fan", "Dryer", "Finished", 1.0), dots(5, 2)],
    "#3D5AFE", {"power": 1249, "solar": 2.4, "grid": 0.6, "battery": 78, "today": [180, 160, 150, 150, 170, 320, 640, 520, 410, 380, 900, 1249]})

# ---- security -------------------------------------------------------------------
save("security", [*topbar("Security", "shield-check", "2 people home"),
    B(16, 66, 384, 150, radius=22, fill="#1FAE6B", fill_to="#17986A", color="#FFFFFF", shadow="#1FAE6B", shadow_blur=26, shadow_y=8, shadow_opa=32, children=[
        B(20, 20, 56, 56, radius=18, fill="#FFFFFF", fill_opa=22, children=[I("shield-check", 32, anchor="center")]),
        T("All secure", 92, 20, 30, None, font="outfit"), T("Doors locked · no motion since 08:14", 92, 60, 14, None, font="regular"),
        {"type": "segments", "x": 20, "y": 92, "w": 344, "size": 42, "bind": "mode", "action": "mode", "options": ["Home", "Away", "Night"]}]),
    B(416, 66, 368, 150, radius=22, fill="#2A2D36", fill_to="#14161B", clip=True, **SH, children=[
        B(-40, 60, 260, 160, radius=80, fill="#3B4250"), B(180, 84, 240, 140, radius=70, fill="#4A5262"), B(250, 20, 56, 56, radius="full", fill="#FFE8A8", fill_opa=90),
        B(14, 14, 86, 28, radius=14, fill="#000000", fill_opa=45, children=[B(0, 0, 8, 8, anchor="left", x=12, radius=4, fill="#FF5A52"), T("LIVE", 26, 0, 12, "#FFFFFF", anchor="left", letter_space=2)]),
        T("Porch", 16, -34, 18, "#FFFFFF", anchor="bottom-left"), T("Motion 12 min ago", 16, -14, 13, "#D5D8E0", font="regular", anchor="bottom-left")]),
    switch_tile(16, 232, 248, 86, "front", "ok", "lock", "Front door", "Locked", "Unlocked"),
    switch_tile(276, 232, 248, 86, "back", "ok", "lock", "Back door", "Locked", "Unlocked"),
    card(536, 232, 248, 86, [chip("warn", "warning", on=True, anchor="left", x=14), T("Windows", 72, -11, 17, INK, anchor="left"), T("2 open upstairs", 72, 11, 14, "#E5484D", font="regular", anchor="left")]),
    card(16, 334, 378, 114, [chip("blind", "garage", 40, anchor="top-left", x=14, y=10), T("Garage", 66, 10, 17, INK), T("Closed · hold to open", 66, 32, 13, MUTED, font="regular"),
        *[B(0, 0, 108, 40, anchor="bottom-left", x=14 + i * 120, y=-10, radius=14, fill=PAGE if i else INK, color=INK if i else "#FFFFFF", action="garage", hold=(i == 0),
            children=[I(g, 20, anchor="left", x=14), T(w, 40, 0, 14, None, anchor="left")]) for i, (g, w) in enumerate([("arrow-up", "Open"), ("pause", "Stop"), ("arrow-down", "Close")])]]),
    card(410, 334, 374, 114, [T("At home", 18, 14, 14, MUTED, font="regular"),
        *[B(18 + i * 118, 40, 108, 60, radius=18, fill=SOFT, children=[B(0, 0, 36, 36, anchor="left", x=10, radius=18, fill=c, color="#FFFFFF", children=[T(n[0], 0, 0, 16, None, anchor="center")]),
            T(n, 54, -9, 14, INK, anchor="left"), T(s, 54, 9, 12, MUTED, font="regular", anchor="left")]) for i, (n, s, c) in enumerate([("Alex", "Home", "#2F7CF6"), ("Sam", "Home", "#8A68F5"), ("Robin", "Away", "#C9C5BB")])]]),
    dots(5, 3)], "#17986A", {"mode": "Home", "front": True, "back": True},
    {"mode": {"set": "mode"}, "front": {"set": "front"}, "back": {"set": "back"}, "garage": {"set": "x"}})

# ---- today ------------------------------------------------------------------------
def event(i, time, title, where, hue):
    strong, pale = HUES[hue]
    return B(16, 48 + i * 62, 336, 54, radius=16, fill=SOFT, children=[B(0, 0, 5, 34, anchor="left", x=10, radius=3, fill=strong),
        T(time, 26, -9, 14, strong, anchor="left"), T(title, 86, -9, 15, INK, anchor="left"), T(where, 86, 10, 12, MUTED, font="regular", anchor="left")])
def mini(x, hue, glyph, top, big, small):
    return card(x, 358, 180, 90, [chip(hue, glyph, 40, x=14, y=14), T(top, 64, 12, 13, MUTED, font="regular"), T(big, 64, 30, 18, INK), T(small, 14, 64, 12, MUTED, font="regular")])
save("today", [*topbar("Today", "sun-horizon", "Good morning"),
    B(16, 66, 384, 276, radius=22, fill="#4F8DF7", clip=True, color="#FFFFFF", shadow="#4F8DF7", shadow_blur=26, shadow_y=8, shadow_opa=26, children=[
        B(240, -50, 200, 200, radius="full", fill="#FFD66B"), B(-70, 196, 300, 180, radius=90, fill="#7FACFA"), B(170, 216, 300, 170, radius=85, fill="#9CC0FB"),
        T("Tuesday 15 September", 22, 18, 14, None, font="regular"), V("out", 18, 38, 96, None, unit="°"), T("Partly cloudy", 24, 148, 20, None),
        T("High 22° · Low 11° · Rain 10%", 24, 176, 14, None, font="regular"),
        *[B(22 + i * 86, 212, 76, 46, radius=14, fill="#1D4FB8", fill_opa=38, children=[T(t, 0, -9, 12, None, font="regular", anchor="center"), T(v, 0, 9, 15, None, anchor="center")]) for i, (t, v) in enumerate([("09", "17°"), ("12", "21°"), ("15", "22°"), ("18", "18°")])]]),
    card(416, 66, 368, 276, [T("Agenda", 18, 14, 14, MUTED, font="regular"), T("3 events", 0, 14, 14, MUTED, font="regular", anchor="top-right", x=-18),
        event(0, "09:30", "Design review", "Studio · 45 min", "media"), event(1, "12:15", "Lunch with Sam", "Kitchen Table", "heat"), event(2, "17:00", "Pick up parcel", "Post office closes 18:00", "blind"),
        B(16, 236, 336, 26, children=[I("plus", 16, anchor="left", color=MUTED), T("Free after 18:00", 24, 0, 13, MUTED, font="regular", anchor="left")])]),
    mini(16, "media", "train", "Next train", "08:42", "Platform 2 · on time"), mini(212, "ok", "list-checks", "To do", "3 left", "Bins, plants, call Robin"),
    mini(408, "light", "sun-horizon", "Sunset", "19:26", "Sunrise 06:58"), mini(604, "blind", "package", "Deliveries", "1 today", "Out for delivery"), dots(5, 0)],
    "#2F7CF6", {"out": 18})

# ---- rooms ------------------------------------------------------------------------
def room(i, name, hue, temp, keys):
    strong, pale = HUES[hue]
    x, y = 16 + (i % 3) * 259, 66 + (i // 3) * 192
    made = []
    for k, (key, glyph, on) in enumerate(keys):
        made.append(B(14 + k * 74, 96, 64, 64, radius=22, fill=SOFT, color=MUTED, bind=key, toggle=True, action=key, on={"fill": strong, "color": "#FFFFFF"}, down={"move": [0, 2]}, children=[I(glyph, 28, anchor="center")]))
    return card(x, y, 249, 176, [B(0, 0, "100%", 80, radius=22, fill=pale), B(0, 58, "100%", 24, fill=CARD),
        T(name, 16, 14, 20, INK, font="outfit"), T(temp, 0, 14, 20, strong, font="outfit", anchor="top-right", x=-16), T(f"{sum(1 for _, _, on in keys if on)} on", 16, 40, 13, MUTED, font="regular"), *made]), keys
rooms, data, acts = [], {}, {}
for i, (name, hue, temp, keys) in enumerate([
    ("Living room", "light", "21.4°", [("l1", "lightbulb-filament", True), ("l2", "television", True), ("l3", "fan", False)]),
    ("Kitchen", "heat", "22.0°", [("k1", "lightbulb", True), ("k2", "fire", False), ("k3", "speaker-high", False)]),
    ("Bedroom", "blind", "19.2°", [("b1", "lightbulb", False), ("b2", "moon", True), ("b3", "fan", False)]),
    ("Office", "media", "20.6°", [("o1", "lightbulb", True), ("o2", "plug", True), ("o3", "speaker-high", False)]),
    ("Bathroom", "air", "23.1°", [("a1", "lightbulb", False), ("a2", "drop", False), ("a3", "wind", True)]),
    ("Garden", "ok", "16.8°", [("g1", "lightbulb", False), ("g2", "leaf", True), ("g3", "lock", True)])]):
    node, keys = room(i, name, hue, temp, keys); rooms.append(node)
    for key, _, on in keys: data[key] = on; acts[key] = {"set": key}
save("rooms", [*topbar("Rooms", "house", "6 rooms · 9 on"), *rooms, dots(5, 4)], "#1C1D22", data, acts)
print("ok")
