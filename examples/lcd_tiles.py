"""Three pages in the bright tile idiom of Home Assistant wall panels: a pale
ground, white cards, an icon badge tinted by what the thing is. Drawn with our
own faces and icons, with more air, softer depth and a clearer order of type."""
import json
PAGE, CARD, INK, MUTED, FAINT = "#F2F0EB", "#FFFFFF", "#1C1D22", "#7B7F8C", "#E6E3DC"
HUES = {"light": ("#F2A900", "#FFF0C2"), "heat": ("#FF6A2B", "#FFE2D2"), "media": ("#2F7CF6", "#DCE9FF"),
        "air": ("#10B3AC", "#D3F2F0"), "blind": ("#8A68F5", "#E8E0FF"), "ok": ("#1FAE6B", "#D8F2E4"), "power": ("#3D5AFE", "#E0E5FF")}

def T(text, x0, y0, size, color=INK, font="semibold", **more):
    node = {"type": "text", "text": text, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; node.update(more)
    return {k: v for k, v in node.items() if v is not None}
def B(x0, y0, w, h, **more):
    node = {"type": "box", "x": x0, "y": y0, "w": w, "h": h}; node.update(more); return node
def I(name, size, **more): return {"type": "icon", "icon": name, "size": size, **more}
def card(x, y, w, h, kids, **more):
    return B(x, y, w, h, radius=22, fill=CARD, shadow="#8C8572", shadow_blur=22, shadow_y=6, shadow_opa=14, children=kids, **more)
def badge(hue, glyph, on=True, size=46):
    strong, pale = HUES[hue]
    return B(14, 0, size, size, anchor="left", radius=15, fill=strong if on else pale, color="#FFFFFF" if on else strong, children=[I(glyph, size // 2 + 1, anchor="center")])
def bar(x, y, w, hue, share, h=30):
    strong, pale = HUES[hue]
    return B(x, y, w, h, radius=h // 2, fill=pale, clip=True, children=[B(0, 0, int(w * share), h, radius=h // 2, fill=strong, children=[B(0, 0, 4, h - 14, anchor="right", x=-9, radius=2, fill="#FFFFFF")])])
def topbar(title, glyph):
    return [B(16, 12, 40, 40, radius=13, fill=INK, color="#FFFFFF", children=[I(glyph, 22, anchor="center")]),
            T(title, 68, 14, 28, INK, font="outfit"),
            B(0, 14, 250, 36, anchor="top-right", x=-16, radius=18, fill=CARD, children=[
                I("thermometer-simple", 18, anchor="left", x=14, color=MUTED), T("16.8°", 36, 0, 15, INK, anchor="left"),
                I("house", 18, anchor="left", x=96, color=MUTED), T("2 home", 118, 0, 15, INK, anchor="left"),
                T("10:08", 0, 0, 16, INK, font="outfit", anchor="right", x=-16)])]
def dots(n, at):
    w = n * 16 + 10
    return B(0, 0, w, 10, anchor="bottom", y=-12, children=[B(i * 16, 0, 22 if i == at else 8, 8, radius=4, fill=INK if i == at else "#C9C5BB") if i <= at else B(i * 16 + 14, 0, 8, 8, radius=4, fill="#C9C5BB") for i in range(n)])
def save(name, root, accent, data, actions, theme="light", extra=None):
    palette = {"accent": accent, "text": INK, "muted": MUTED, "line": FAINT, "page": PAGE, "card": CARD, "card_down": "#F2F0EB", "on_accent": "#FFFFFF"}
    if extra: palette.update(extra)
    json.dump({"scene": 0, "pad": 0, "theme": theme, "palette": palette, "pages": [{"id": name, "root": root}], "data": data, "actions": actions},
              open(f"scenes/lcd-tiles-{name}.json", "w"), indent=1, ensure_ascii=False)

# ---- 1. home -------------------------------------------------------------------
def tile(x, y, w, key, hue, glyph, name, on_word, off_word, on, extra=()):
    strong, pale = HUES[hue]
    return B(x, y, w, 86, radius=22, fill=CARD, shadow="#8C8572", shadow_blur=22, shadow_y=6, shadow_opa=14, bind=key, toggle=True, action=key,
             on={"fill": pale, "border": strong, "border_width": 2}, down={"move": [0, 2]}, children=[
        B(14, 0, 46, 46, anchor="left", radius=15, fill=strong, color="#FFFFFF", when=key, children=[I(glyph, 24, anchor="center")]),
        B(14, 0, 46, 46, anchor="left", radius=15, fill=pale, color=strong, unless=key, children=[I(glyph, 24, anchor="center")]),
        T(name, 74, 20, 17, INK), T(on_word, 74, 45, 14, MUTED, font="regular", when=key), T(off_word, 74, 45, 14, MUTED, font="regular", unless=key), *extra])
days = [("Tu", "cloud-sun", "19°", "11°"), ("We", "sun", "22°", "12°"), ("Th", "cloud-rain", "16°", "10°"), ("Fr", "cloud", "17°", "9°")]
forecast = [B(196 + i * 68, 14, 60, 80, radius=16, fill="#F6F4EF" if i else "#FFF0C2", children=[
    T(d, 0, 8, 12, MUTED, anchor="top"), I(g, 22, anchor="center", y=-2, color="#F2A900" if g == "sun" else "#5E8BD8"),
    T(hi, 0, -8, 13, INK, anchor="bottom", x=-12), T(lo, 0, -8, 13, MUTED, font="regular", anchor="bottom", x=14)]) for i, (d, g, hi, lo) in enumerate(days)]
home = B(0, 0, "100%", "100%", fill=PAGE, children=[
    *topbar("Kitchen", "house"),
    card(16, 66, 480, 108, [B(16, 0, 60, 60, anchor="left", radius=20, fill="#DCE9FF", color="#2F7CF6", children=[I("cloud-sun", 34, anchor="center")]),
        T("18°", 90, 20, 44, INK, font="outfit"), T("Partly cloudy", 92, 70, 14, MUTED, font="regular"), *forecast]),
    card(512, 66, 272, 108, [T("10:08", 20, 12, 52, INK, font="outfit"), T("Tuesday 15 September", 22, 74, 14, MUTED, font="regular"),
        {"type": "arc", "anchor": "right", "x": -18, "w": 62, "h": 62, "start": 270, "end": 269, "width": 6, "color": "#2F7CF6", "track": "#E6E3DC", "bind": "day", "min": 0, "max": 100, "rounded": True}]),
    tile(16, 190, 246, "lamp", "light", "lightbulb-filament", "Kitchen lamp", "On · 90%", "Off", True),
    tile(277, 190, 246, "coffee", "heat", "fire", "Coffee machine", "Brewing", "Off", True),
    card(538, 190, 246, 86, [badge("power", "lightning", False), T("Power", 74, 14, 14, MUTED, font="regular"),
        {"type": "text", "bind": "power", "x": 74, "y": 32, "font": "outfit", "font_size": 28, "color": INK},
        T("W", 146, 42, 14, MUTED, font="regular"),
        {"type": "graph", "x": 172, "y": 22, "w": 60, "h": 42, "history": "power_h"}]),
    card(16, 290, 380, 86, [badge("heat", "thermometer-hot"), T("Heating", 74, 20, 17, INK), T("Now 20.5° · to 21.5°", 74, 45, 14, MUTED, font="regular"),
        B(0, 0, 46, 46, anchor="right", x=-70, radius=23, fill="#FF6A2B", color="#FFFFFF", action="heat", children=[I("fire", 24, anchor="center")]),
        B(0, 0, 46, 46, anchor="right", x=-14, radius=23, fill="#F2F0EB", color=INK, action="heat", children=[I("snowflake", 24, anchor="center")])]),
    card(412, 290, 372, 86, [badge("air", "fan"), T("Ceiling fan", 74, 20, 17, INK), T("On · 60%", 74, 45, 14, MUTED, font="regular"), bar(196, 28, 160, "air", 0.6)]),
    card(16, 390, 768, 58, [B(8, 0, 42, 42, anchor="left", radius=14, fill="#DCE9FF", color="#2F7CF6", children=[I("music-notes", 22, anchor="center")]),
        {"type": "text", "bind": "track", "x": 64, "y": 0, "anchor": "left", "font": "semibold", "font_size": 17, "color": INK},
        T("So What · Miles Davis", 200, 0, 14, MUTED, font="regular", anchor="left"), bar(420, 14, 170, "media", 0.32),
        *[B(0, 0, 42, 42, anchor="right", x=-8 - i * 50, radius=21, fill="#F2F0EB" if g != "pause" else INK, color=INK if g != "pause" else "#FFFFFF", action="play", children=[I(g, 20, anchor="center")]) for i, g in enumerate(["skip-forward", "pause", "skip-back"])]]),
    dots(5, 1)])
save("home", home, "#2F7CF6", {"lamp": True, "coffee": True, "power": 1249, "power_h": [600, 640, 580, 900, 1400, 1180, 1249], "track": "Radio", "day": 42},
     {"lamp": {"set": "lamp"}, "coffee": {"set": "coffee"}, "heat": {"set": "mode"}, "play": {"set": "playing"}})

# ---- 2. heating -----------------------------------------------------------------
def mode(x, glyph, word, value):
    return B(x, 250, 138, 72, radius=22, fill=CARD, color=INK, shadow="#8C8572", shadow_blur=22, shadow_y=6, shadow_opa=14, bind="mode", **{"is": value}, action="mode." + value,
             on={"fill": "#FF6A2B", "color": "#FFFFFF", "shadow": "#FF6A2B", "shadow_opa": 40}, down={"move": [0, 2]},
             children=[I(glyph, 26, anchor="left", x=18), T(word, 54, 0, 16, None, anchor="left")])
heat = B(0, 0, "100%", "100%", fill=PAGE, children=[
    B(16, 12, 44, 44, radius=22, fill=CARD, color=INK, action="back", children=[I("arrow-left", 22, anchor="center")]),
    T("Living room", 0, 16, 26, INK, font="outfit", anchor="top"), T("Heating to 21.5°", 0, 46, 13, MUTED, font="regular", anchor="top"),
    B(0, 12, 44, 44, anchor="top-right", x=-16, radius=22, fill="#FFE2D2", color="#FF6A2B", action="power", children=[I("power", 22, anchor="center")]),
    card(16, 76, 446, 158, [
        {"type": "arc", "anchor": "left", "x": 22, "w": 118, "h": 118, "start": 135, "end": 45, "width": 12, "color": "#FF6A2B", "track": "#FFE2D2", "bind": "target", "min": 16, "max": 28, "rounded": True},
        {"type": "text", "bind": "now", "unit": "°", "precision": 1, "x": 50, "y": -6, "anchor": "left", "font": "outfit", "font_size": 26, "color": INK},
        T("now", 68, 20, 12, MUTED, font="regular", anchor="left"),
        T("Set to", 172, 22, 14, MUTED, font="regular"),
        {"type": "stepper", "x": 166, "y": 54, "w": 262, "bind": "target", "action": "target", "min": 16, "max": 28, "step": 0.5, "unit": "°", "size": 64, "style": "number"}]),
    mode(16, "fire", "Heat", "heat"), mode(170, "snowflake", "Cool", "cool"), mode(324, "wind", "Auto", "auto"),
    card(16, 338, 446, 110, [T("Fan", 20, 14, 14, MUTED, font="regular"), I("fan", 20, x=396, y=12, color=MUTED),
        {"type": "segments", "x": 16, "y": 42, "w": 414, "bind": "fan", "action": "fan", "size": 52, "options": ["Auto", "Low", "Medium", "High"]}]),
    card(478, 76, 306, 246, [T("Last 24 hours", 20, 16, 14, MUTED, font="regular"), {"type": "text", "bind": "now", "unit": "°", "precision": 1, "x": 20, "y": 36, "font": "outfit", "font_size": 34, "color": INK},
        {"type": "graph", "x": 20, "y": 92, "w": 266, "h": 134, "history": "temp_h", "history2": "target_h", "range": True, "unit": "°"}]),
    card(478, 338, 145, 110, [B(14, 14, 36, 36, radius=12, fill="#DCE9FF", color="#2F7CF6", children=[I("drop", 20, anchor="center")]), T("Humidity", 14, 58, 13, MUTED, font="regular"), T("46%", 14, 74, 22, INK, font="outfit")]),
    card(639, 338, 145, 110, [B(14, 14, 36, 36, radius=12, fill="#D8F2E4", color="#1FAE6B", children=[I("sun-horizon", 20, anchor="center")]), T("Outside", 14, 58, 13, MUTED, font="regular"), T("12°", 14, 74, 22, INK, font="outfit")])])
save("heating", heat, "#FF6A2B", {"target": 21.5, "now": 20.5, "mode": "heat", "fan": "Auto",
     "temp_h": [19, 18.6, 18.4, 18.9, 19.6, 20.2, 20.8, 21.2, 21.4, 21.1, 20.7, 20.5], "target_h": [18, 18, 18, 18, 21.5, 21.5, 21.5, 21.5, 21.5, 21.5, 21.5, 21.5]},
     {"target": {"set": "target"}, "fan": {"set": "fan"}, "back": {"set": "x"}, "power": {"set": "x"},
      **{"mode." + m: {"set": "mode", "to": m} for m in ("heat", "cool", "auto")}})

# ---- 3. music, after dark ---------------------------------------------------------
D0, D1, DI, DM, GOLD = "#1B1420", "#2A1E33", "#FBF4EC", "#B3A3B8", "#FFB86B"
sun = B(22, 22, 236, 236, radius=28, fill="#3A2A5C", fill_to="#E0674F", clip=True, shadow="#000000", shadow_blur=36, shadow_y=14, shadow_opa=45, children=[
    B(0, 0, 120, 120, anchor="center", y=18, radius="full", fill="#FFD27A", fill_to="#FF9A5A"),
    B(0, 0, "100%", 74, anchor="bottom", fill="#2B1B3D", fill_opa=92), B(-20, 0, 150, 60, anchor="bottom-left", y=-44, radius=60, fill="#3B2550"),
    B(0, 0, 180, 70, anchor="bottom-right", x=30, y=-34, radius=70, fill="#34204A")])
music = B(0, 0, "100%", "100%", fill=D0, clip=True, children=[
    B(380, -220, 560, 560, radius="full", fill="#E0674F", fill_opa=14), B(-180, 240, 460, 460, radius="full", fill="#6B4BD6", fill_opa=14),
    B(16, 12, 44, 44, radius=22, fill="#FFFFFF", fill_opa=10, color=DI, action="back", children=[I("arrow-left", 22, anchor="center")]),
    T("Living room speakers", 0, 22, 17, DI, anchor="top"),
    B(0, 12, 44, 44, anchor="top-right", x=-16, radius=22, fill="#FFFFFF", fill_opa=10, color=DI, action="back", children=[I("speaker-high", 22, anchor="center")]),
    B(16, 70, 768, 280, radius=30, fill=D1, fill_opa=80, children=[sun,
        T("NOW PLAYING", 286, 34, 12, GOLD, letter_space=3),
        {"type": "text", "bind": "track", "x": 284, "y": 54, "font": "outfit", "font_size": 44, "color": DI},
        {"type": "text", "bind": "artist", "x": 286, "y": 108, "font": "regular", "font_size": 19, "color": DM},
        {"type": "bar", "x": 286, "y": 150, "w": 456, "bind": "progress", "size": 8},
        T("1:21", 286, 166, 13, DM, font="regular"), T("4:34", 0, 166, 13, DM, font="regular", anchor="top-right", x=-26),
        B(390, 190, 56, 56, radius=28, fill="#FFFFFF", fill_opa=10, color=DI, action="skip", children=[I("skip-back", 26, anchor="center")]),
        B(466, 180, 76, 76, radius=38, fill=GOLD, fill_to="#FF8A5B", color="#2B1B3D", shadow="#FF8A5B", shadow_blur=30, shadow_y=8, shadow_opa=45, bind="playing", toggle=True, action="play", down={"move": [0, 2]},
          children=[I("pause", 36, anchor="center", when="playing"), I("play", 36, anchor="center", unless="playing")]),
        B(562, 190, 56, 56, radius=28, fill="#FFFFFF", fill_opa=10, color=DI, action="skip", children=[I("skip-forward", 26, anchor="center")])]),
    B(16, 366, 500, 82, radius=26, fill=D1, fill_opa=80, children=[I("speaker-high", 26, anchor="left", x=22, color=GOLD),
        {"type": "bar", "anchor": "left", "x": 66, "w": 350, "bind": "volume", "action": "volume", "size": 18},
        {"type": "text", "bind": "volume", "unit": "%", "anchor": "right", "x": -22, "font": "outfit", "font_size": 22, "color": DI}]),
    *[B(532 + i * 126, 366, 118, 82, radius=26, fill=D1, fill_opa=80, color=DM, bind=k, toggle=True, action=k, on={"fill": GOLD, "color": "#2B1B3D", "fill_opa": 100},
        children=[I(g, 26, anchor="top", y=14), T(w, 0, -12, 13, None, anchor="bottom")]) for i, (k, g, w) in enumerate([("room_k", "television", "Lounge"), ("room_b", "moon", "Bedroom")])]])
save("music", music, GOLD, {"playing": True, "track": "Evening Drive", "artist": "Nova Coast · Low Sun", "progress": 30, "volume": 32, "room_k": True, "room_b": False},
     {"play": {"set": "playing"}, "skip": {"set": "x"}, "back": {"set": "x"}, "volume": {"set": "volume"}, "room_k": {"set": "room_k"}, "room_b": {"set": "room_b"}},
     theme="dark", extra={"text": DI, "muted": DM, "line": "#3A2C45", "page": D0, "card": D1, "on_accent": "#2B1B3D"})
print("ok")
