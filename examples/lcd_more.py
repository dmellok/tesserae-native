"""Five pages that are not house dashboards: a departure board, a printer
monitor, weather instruments, a hi-fi receiver and a month's calendar."""
import json, math
def T(text, x0, y0, size, color, font="semibold", **m):
    n = {"type": "text", "text": text, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m)
    return {k: v for k, v in n.items() if v is not None}
def V(key, x0, y0, size, color, font="outfit", **m):
    n = {"type": "text", "bind": key, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m); return n
def B(x0, y0, w, h, **m):
    n = {"type": "box", "x": x0, "y": y0, "w": w, "h": h}; n.update(m); return n
def L(points, width, color, **m): return {"type": "line", "points": points, "width": width, "color": color, **m}
def I(name, size, **m): return {"type": "icon", "icon": name, "size": size, **m}
def A(**m): return {"type": "arc", **m}
def polar(cx, cy, r, deg): a = math.radians(deg); return [cx + r * math.cos(a), cy + r * math.sin(a)]
def save(name, root, palette, data=None, actions=None, theme="dark"):
    json.dump({"scene": 0, "pad": 0, "theme": theme, "palette": palette, "pages": [{"id": name, "root": root}], "data": data or {}, "actions": actions or {}},
              open(f"scenes/lcd-{name}.json", "w"), indent=1, ensure_ascii=False)

# ---- 1. departures: a split-flap board ----------------------------------------
AM, OK, LATE, CELL = "#FFB81C", "#57E389", "#FF5A4F", "#1A1A1A"
def flap(x, y, w, text, color=AM, size=28):
    # The figures in a clean face: the pixel one's 2, 5 and 8 are too alike to read a time by.
    return B(x, y, w, 46, radius=5, fill="#232323", fill_to="#141414", clip=True, children=[T(text, 0, 0, size, color, font="outfit", anchor="center", letter_space=2), B(0, 22, "100%", 2, fill="#000000")])
rows = [("08:42", "CENTRAL", "2", "ON TIME", OK), ("08:51", "HARBOUR", "1", "ON TIME", OK), ("09:03", "AIRPORT", "4", "DELAYED 6", LATE), ("09:10", "NORTHFIELD", "2", "ON TIME", OK), ("09:24", "CENTRAL", "3", "ON TIME", OK)]
board = [T("DEPARTURES", 28, 20, 32, "#FFFFFF", font="pixel-bold"), I("train", 34, x=262, y=18, color=AM), T("RIVERSIDE STATION", 310, 28, 16, "#8A8A8A", font="pixel"),
         flap(660, 14, 112, "08:37", "#FFFFFF"),
         *[T(w, x, 84, 16, "#8A8A8A", font="pixel") for w, x in (("TIME", 30), ("DESTINATION", 150), ("PLAT", 478), ("STATUS", 572))]]
for i, (t, dest, plat, status, col) in enumerate(rows):
    y = 108 + i * 58
    board += [flap(24, y, 112, t), flap(144, y, 318, dest), flap(470, y, 86, plat), flap(564, y, 212, status, col, 22)]
board += [B(24, 406, 752, 2, fill="#333333"), I("info", 22, x=28, y=424, color=AM), T("MIND THE GAP . NEXT FAST SERVICE TO CENTRAL 08:42", 62, 426, 16, AM, font="pixel")]
save("departures", B(0, 0, "100%", "100%", fill="#0B0B0B", children=board), {"accent": AM, "text": AM, "page": "#0B0B0B", "card": CELL, "line": "#333333", "muted": "#8A8A8A"})

# ---- 2. a 3D printer at work ------------------------------------------------------
BG, PN, TL, TX, MU, HOT = "#101418", "#1A2026", "#2DE0C8", "#EEF3F6", "#7C8894", "#FF7A45"
def temp(x, label, key, target):
    return B(x, 62, 196, 96, radius=18, fill=PN, children=[T(label, 16, 12, 13, MU, font="regular"), V(key, 16, 30, 40, TX, unit="°"), T(f"of {target}°", 0, 56, 13, MU, font="regular", anchor="top-right", x=-16),
        {"type": "bar", "x": 16, "y": 80, "w": 164, "bind": key, "min": 0, "max": target, "size": 6, "color": HOT, "track": "#2A323A"}])
printer = B(0, 0, "100%", "100%", fill=BG, children=[
    T("X2D", 28, 16, 26, TX, font="outfit"), T("benchy_v3.3mf", 92, 24, 15, MU, font="regular"),
    B(0, 16, 112, 30, anchor="top-right", x=-28, radius=15, fill="#12352F", children=[B(0, 0, 8, 8, anchor="left", x=14, radius=4, fill=TL), T("PRINTING", 30, 0, 12, TL, anchor="left", letter_space=2)]),
    B(28, 62, 300, 300, radius=28, fill=PN, children=[
        A(anchor="center", w=236, h=236, start=270, end=269, width=18, color=TL, track="#23303A", bind="progress", rounded=True),
        V("progress", 0, 0, 76, TX, anchor="center", y=-10, unit="%"), T("layer 142 of 220", 0, 0, 14, MU, font="regular", anchor="center", y=40)]),
    temp(348, "Nozzle", "nozzle", 220), temp(556, "Bed", "bed", 60),
    B(348, 174, 404, 188, radius=18, fill=PN, children=[T("Temperatures, last hour", 16, 12, 13, MU, font="regular"),
        {"type": "graph", "x": 16, "y": 40, "w": 372, "h": 132, "history": "nozzle_h", "history2": "bed_h", "range": True, "unit": "°"}]),
    *[B(28 + i * 182, 378, 170, 74, radius=18, fill=PN, children=[I(g, 26, anchor="left", x=16, color=TL), T(a, 54, -10, 13, MU, font="regular", anchor="left"), T(b, 54, 10, 18, TX, anchor="left")])
      for i, (g, a, b) in enumerate([("timer", "Time left", "1 h 12 m"), ("package", "Filament", "PLA · 38 g")])],
    B(392, 378, 174, 74, radius=18, fill="#23303A", color=TX, action="pause", children=[I("pause", 26, anchor="left", x=22), T("Pause", 60, 0, 18, None, anchor="left")]),
    B(578, 378, 174, 74, radius=18, fill="#3A1D1A", color="#FF8A7A", action="stop", hold=True, children=[I("x", 26, anchor="left", x=22), T("Hold to stop", 60, 0, 16, None, anchor="left")])])
ramp = lambda top: [25] * 3 + [min(top, 25 + i * (top - 25) / 5) for i in range(1, 6)] + [top] * 10
save("printer", printer, {"accent": TL, "text": TX, "muted": MU, "line": "#3A4650", "page": BG, "card": PN},
     {"progress": 64, "nozzle": 220, "bed": 60, "nozzle_h": ramp(220), "bed_h": ramp(60)}, {"pause": {"set": "x"}, "stop": {"set": "x"}})

# ---- 3. weather, as instruments -----------------------------------------------------
PA, NV, BR, RD = "#EFE7D3", "#1E2A44", "#B0842F", "#B83A2B"
def dial(x, title, sub, needle_deg, marks):
    cx = cy = 110
    ticks = [L([polar(cx, cy, 86 if i % 5 else 78, 135 + i * 9), polar(cx, cy, 94, 135 + i * 9)], 3 if i % 5 == 0 else 2, NV, rounded=False) for i in range(31)]
    words = [T(w, *[v - 12 for v in polar(cx, cy, 60, d)], 14, NV) for w, d in marks]
    return B(x, 70, 220, 300, children=[B(0, 0, 220, 220, radius="full", fill="#FBF6E9", border=BR, border_width=8, shadow="#8A7A55", shadow_blur=18, shadow_y=6, shadow_opa=40),
        *ticks, *words, L([polar(cx, cy, -18, needle_deg), polar(cx, cy, 80, needle_deg)], 5, RD), B(cx - 11, cy - 11, 22, 22, radius="full", fill=BR),
        T(title, 0, 232, 22, NV, font="outfit", anchor="top"), T(sub, 0, 262, 15, "#6B6657", font="regular", anchor="top")])
rose = B(290, 70, 220, 300, children=[B(0, 0, 220, 220, radius="full", fill="#FBF6E9", border=BR, border_width=8, shadow="#8A7A55", shadow_blur=18, shadow_y=6, shadow_opa=40),
    *[L([polar(110, 110, 84 if d % 90 == 0 else 70, d), polar(110, 110, 94, d)], 3, NV, rounded=False) for d in range(0, 360, 45)],
    *[T(w, x, y, 20, NV if w != "N" else RD, font="outfit") for w, x, y in (("N", 102, 30), ("E", 168, 98), ("S", 103, 164), ("W", 34, 98))],
    L([polar(110, 110, -26, 235), polar(110, 110, 66, 235)], 6, RD), L([polar(110, 110, 0, 235), polar(110, 110, -40, 235)], 6, NV), B(99, 99, 22, 22, radius="full", fill=BR),
    T("Wind", 0, 232, 22, NV, font="outfit", anchor="top"), T("SW · 18 km/h, gusts 31", 0, 262, 15, "#6B6657", font="regular", anchor="top")])
weather = B(0, 0, "100%", "100%", fill=PA, children=[
    B(16, 16, 768, 448, radius=10, border=NV, border_width=2), B(22, 22, 756, 436, radius=6, border=NV, border_width=1),
    T("WEATHER STATION", 0, 34, 15, NV, anchor="top", letter_space=6),
    dial(50, "1016 hPa", "Rising slowly", 262, (("980", 150), ("1000", 222), ("1020", 318), ("1040", 30))), rose,
    dial(530, "18.4 °C", "Feels like 17 · dew 9", 288, (("0", 150), ("10", 222), ("20", 306), ("30", 30))),
    B(60, 388, 680, 54, children=[T("Rain, next 12 hours", 0, 0, 14, "#6B6657", font="regular"),
        {"type": "graph", "x": 170, "y": 0, "w": 420, "h": 50, "history": "rain", "kind": "bars", "base": True}, T("2.4 mm", 0, 6, 22, NV, font="outfit", anchor="top-right")])])
save("weather", weather, {"accent": NV, "text": NV, "muted": "#6B6657", "line": "#D9CFB6", "page": PA, "card": "#FBF6E9"}, {"rain": [0, 0, 0.2, 0.6, 1.1, 0.4, 0.1, 0, 0, 0, 0, 0]}, theme="light")

# ---- 4. a hi-fi receiver -------------------------------------------------------------
WD, AL, AL2, BLK, WM = "#3A2415", "#D2CDC0", "#A9A497", "#16130F", "#FFE7B0"
def vu(x, word, deg):
    return B(x, 66, 232, 150, radius=8, fill=WM, fill_to="#F3D48E", border=BLK, border_width=4, clip=True, children=[
        A(x=26, y=40, w=180, h=180, start=215, end=325, width=3, color=BLK), A(x=26, y=40, w=180, h=180, start=295, end=325, width=8, color="#C0362C"),
        *[L([polar(116, 130, 82, d), polar(116, 130, 92, d)], 2, BLK, rounded=False) for d in range(215, 326, 11)],
        T("VU", 0, 20, 14, BLK, anchor="top"), T(word, 0, 108, 12, BLK, anchor="top", letter_space=3),
        L([polar(116, 130, 10, deg), polar(116, 130, 88, deg)], 3, "#1B1B1B"), B(96, 122, 40, 40, radius="full", fill=BLK)])
def knob(x, word, deg, size=70):
    return B(x, 0, size + 20, 124, children=[B(10, 0, size, size, radius="full", fill="#E7E3D8", fill_to="#9C978A", border="#6E6A5E", border_width=3, shadow="#3B372E", shadow_y=5, shadow_blur=8, shadow_opa=60),
        L([polar(10 + size / 2, size / 2, size * 0.14, deg), polar(10 + size / 2, size / 2, size * 0.42, deg)], 4, BLK), T(word, 0, size + 10, 12, "#3B372E", anchor="top", letter_space=2)])
scale = [L([[20 + i * 14.4, 30], [20 + i * 14.4, 30 - (16 if i % 5 == 0 else 8)]], 2, BLK, rounded=False) for i in range(51)]
hifi = B(0, 0, "100%", "100%", fill=WD, children=[
    B(0, 0, "100%", 26, fill="#2B1A0F"), B(0, 454, "100%", 26, fill="#2B1A0F"),
    B(20, 38, 760, 404, radius=10, fill=AL, border="#6E6A5E", border_width=2, shadow="#140C06", shadow_blur=20, shadow_y=8, shadow_opa=70, children=[
        T("TESSERAE", 26, 16, 20, BLK, font="outfit", letter_space=5), T("STEREO RECEIVER TR-800", 0, 22, 12, "#3B372E", anchor="top-right", x=-26, letter_space=3),
        vu(26, "LEFT", 262), vu(274, "RIGHT", 278),
        B(522, 66, 212, 150, radius=8, fill=BLK, children=[T("NOW PLAYING", 16, 14, 11, "#FFB23E", letter_space=3), V("track", 16, 34, 26, "#FFE7B0", font="outfit"), V("artist", 16, 70, 14, "#C9A869", font="regular"),
            {"type": "bar", "x": 16, "y": 104, "w": 180, "bind": "progress", "size": 6, "color": "#FFB23E", "track": "#3A2E1C"}, T("FM 98.6 · STEREO", 16, 120, 11, "#8E7748", letter_space=2)]),
        B(26, 232, 708, 46, radius=6, fill=WM, border=BLK, border_width=3, children=[*scale, *[T(str(88 + i * 4), 14 + i * 144, 28, 11, BLK) for i in range(6)], B(396, 4, 4, 34, fill="#C0362C")]),
        B(26, 290, 708, 110, children=[knob(0, "VOLUME", 300, 80), knob(120, "BASS", 250), knob(220, "TREBLE", 290), knob(320, "BALANCE", 270),
            {"type": "segments", "x": 436, "y": 10, "w": 272, "size": 46, "bind": "source", "action": "source", "options": ["Phono", "Tuner", "Aux"]},
            T("SOURCE", 0, 68, 12, "#3B372E", anchor="top-right", x=-116, letter_space=2)])])])
save("hifi", hifi, {"accent": BLK, "text": BLK, "muted": "#3B372E", "line": "#B9B4A6", "page": WD, "card": "#E7E3D8", "on_accent": WM},
     {"track": "So What", "artist": "Miles Davis", "progress": 42, "source": "Tuner"}, {"source": {"set": "source"}}, theme="light")

# ---- 5. a month ------------------------------------------------------------------------
INK, MUT, RED, PAP = "#1B1B1F", "#8A8C96", "#E5484D", "#FAFAF7"
cells = [T(d, 40 + i * 64, 112, 12, MUT, w=44, align="center", letter_space=1) for i, d in enumerate(["MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"])]
busy = {3: "#2F7CF6", 9: "#1FAE6B", 15: RED, 16: "#8A68F5", 22: "#2F7CF6", 27: "#F2A900"}
for day in range(1, 31):
    col, r = (day) % 7, (day) // 7          # the 1st falls on a Tuesday
    x, y = 40 + col * 64, 136 + r * 62
    today = day == 15
    cells.append(B(x, y, 44, 44, radius=22, fill=RED if today else None, children=[T(str(day), 0, 0, 20, "#FFFFFF" if today else (MUT if col >= 5 else INK), font="outfit", anchor="center")]))
    if day in busy and not today: cells.append(B(x + 19, y + 46, 6, 6, radius=3, fill=busy[day]))
def item(i, when, what, colour):
    return B(0, 54 + i * 70, 264, 60, children=[B(0, 6, 4, 46, radius=2, fill=colour), T(when, 16, 4, 13, MUT, font="regular"), T(what, 16, 24, 18, INK)])
month = B(0, 0, "100%", "100%", fill=PAP, children=[
    T("September", 36, 22, 54, INK, font="outfit"), T("2026", 318, 46, 26, MUT, font="outfit"), *cells,
    B(500, 28, 1, 424, fill="#E4E2DB"),
    B(524, 28, 264, 424, children=[T("TUESDAY 15", 0, 6, 13, RED, letter_space=3), T("Today", 0, 22, 26, INK, font="outfit"),
        item(0, "09:30 · 45 min", "Design review", "#2F7CF6"), item(1, "12:15", "Lunch with Sam", "#F2A900"), item(2, "17:00", "Pick up parcel", "#8A68F5"),
        B(0, 276, 264, 1, fill="#E4E2DB"), T("TOMORROW", 0, 292, 13, MUT, letter_space=3), item(4, "All day", "Robin's birthday", RED)])])
save("month", month, {"accent": RED, "text": INK, "muted": MUT, "line": "#E4E2DB", "page": PAP, "card": "#FFFFFF"}, theme="light")
print("ok")
