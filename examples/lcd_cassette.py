"""A late-seventies personal cassette player: blue and silver, with one orange
key. A homage in its colours and proportions, with our own name on it."""
import json, math
BLUE, BLUE2, NAVY, SILVER, SILVER2, STEEL, ORANGE, INKY, CREAM = "#2F4F96", "#3A5DAA", "#1C2F63", "#D3D7DE", "#B4BAC4", "#7F8794", "#F27A1A", "#14161B", "#F2ECDD"
def T(text, x0, y0, size, color, font="semibold", **m):
    n = {"type": "text", "text": text, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m)
    return {k: v for k, v in n.items() if v is not None}
def V(key, x0, y0, size, color, font="semibold", **m):
    n = {"type": "text", "bind": key, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m); return n
def B(x0, y0, w, h, **m):
    n = {"type": "box", "x": x0, "y": y0, "w": w, "h": h}; n.update(m); return n
def I(name, size, **m): return {"type": "icon", "icon": name, "size": size, **m}
def screw(x, y, c="#9AA1AD"): return B(x, y, 12, 12, radius="full", fill=c, border="#5E6570", border_width=1, children=[B(2, 5, 8, 2, fill="#5E6570")])

def reel(x):
    spokes = []
    for k in range(3):
        a = math.radians(k * 60)
        spokes.append({"type": "line", "width": 5, "color": INKY, "points": [[36 - 24 * math.cos(a), 36 - 24 * math.sin(a)], [36 + 24 * math.cos(a), 36 + 24 * math.sin(a)]],
                       "spin": {"bind": "playing", "period": 2400, "origin": [36, 36]}})
    return B(x, 44, 72, 72, radius="full", fill="#FAFAF7", border=INKY, border_width=3, children=[*spokes, B(0, 0, 18, 18, anchor="center", radius="full", fill=INKY)])
cassette = B(22, 20, 316, 150, radius=10, fill="#2A2C33", border="#0C0D10", border_width=2, children=[
    B(14, 10, 288, 30, radius=4, fill=CREAM, children=[B(0, 0, 8, "100%", fill=ORANGE), V("track", 16, 0, 14, INKY, anchor="left"), T("A", 0, 0, 16, INKY, font="outfit", anchor="right", x=-10)]),
    B(56, 40, 204, 80, radius=8, fill="#0B0C0F", children=[reel(10 - 56 + 56), reel(122), B(0, 0, 44, 34, anchor="center", radius=4, fill="#5B3A22", border="#2A1A0E", border_width=2)]),
    V("artist", 14, 0, 12, "#C9CDD6", font="regular", anchor="bottom-left", y=-8), T("C-60", 0, 0, 12, "#C9CDD6", anchor="bottom-right", x=-14, y=-8),
    *[B(x, 126, 10, 10, radius="full", fill="#0B0C0F") for x in (130, 176)]])
# the reel positions inside the tape window
cassette["children"][1]["children"][0]["x"] = 10
cassette["children"][1]["children"][0]["y"] = 4
cassette["children"][1]["children"][1]["y"] = 4

door = B(46, 100, 444, 338, radius=16, fill=BLUE2, border=NAVY, border_width=3, shadow="#0E1A3D", shadow_y=4, shadow_opa=70, children=[
    B(10, 8, 420, 3, radius=2, fill="#5C7CC4"),                                             # light along the top edge
    B(40, 40, 360, 190, radius=14, fill=INKY, border=SILVER2, border_width=4, clip=True, children=[cassette, B(0, 0, "100%", 36, fill="#FFFFFF", fill_opa=5)]),
    T("STEREO", 42, 248, 22, SILVER, font="outfit", letter_space=8), B(190, 258, 150, 3, fill=ORANGE), B(350, 258, 50, 3, fill=SILVER),
    B(42, 288, 200, 28, radius=4, fill=SILVER, fill_to=SILVER2, border=STEEL, border_width=1, children=[T("TESSERAE   TP-S 2", 0, 0, 11, "#2A2F38", anchor="center", letter_space=3)]),
    {"type": "bar", "x": 262, "y": 298, "w": 138, "bind": "progress", "size": 8, "color": ORANGE, "track": NAVY},
    screw(14, 14, "#5C7CC4"), screw(418, 14, "#5C7CC4"), screw(14, 312, "#5C7CC4"), screw(418, 312, "#5C7CC4")])

def key(x, glyph, action, bind=None, w=50):
    k = B(x, 0, w, 70, radius=7, fill="#EEF0F4", fill_to=SILVER2, border=STEEL, border_width=2, shadow="#5E6570", shadow_y=6, color="#23272F", action=action,
          down={"move": [0, 5], "shadow": "#5E6570", "shadow_y": 1}, children=[B(6, 6, w - 12, 5, radius=2, fill="#FFFFFF", fill_opa=70), I(glyph, 24, anchor="center", y=6)])
    if bind:
        k.update(bind=bind, toggle=True, on={"move": [0, 4], "shadow": "#5E6570", "shadow_y": 2, "fill": "#DDE1E8", "fill_to": "#9FA6B2"})
        k["children"] = [B(6, 6, w - 12, 5, radius=2, fill="#FFFFFF", fill_opa=70), I("pause", 24, anchor="center", y=6, when=bind), I("play", 24, anchor="center", y=6, unless=bind)]
    return k
def fader(y, word, bind):
    return B(16, y, 216, 44, children=[T(word, 0, 0, 10, "#4A505C", letter_space=3), V(bind, 0, 0, 11, "#4A505C", anchor="top-right"),
        B(0, 18, 216, 22, radius=6, fill="#3A3F49", border="#23272F", border_width=2, children=[
            {"type": "bar", "x": 6, "y": 4, "w": 200, "bind": bind, "action": bind, "size": 10, "color": BLUE2, "track": "#191C22"}])])
panel = B(506, 100, 250, 338, radius=16, fill=SILVER, border=STEEL, border_width=2, shadow="#0E1A3D", shadow_y=4, shadow_opa=70, children=[
    *[B(8, y, 232, 1, fill="#FFFFFF", fill_opa=38) for y in range(14, 330, 9)],                 # brushed metal
    B(16, 16, 216, 84, children=[key(0, "skip-back", "prev"), key(56, "play", "play", "playing"), key(112, "skip-forward", "next"),
        B(168, 0, 48, 70, radius=7, fill=ORANGE, fill_to="#D9630C", border="#9A4406", border_width=2, shadow="#7A3605", shadow_y=6, color="#FFFFFF", bind="talk", toggle=True, action="talk",
          down={"move": [0, 5], "shadow": "#7A3605", "shadow_y": 1}, on={"move": [0, 4], "shadow": "#7A3605", "shadow_y": 2},
          children=[B(6, 6, 36, 5, radius=2, fill="#FFFFFF", fill_opa=45), I("chat-circle", 24, anchor="center", y=6)])]),
    T("REW", 22, 106, 9, "#4A505C", letter_space=2), T("PLAY", 76, 106, 9, "#4A505C", letter_space=2), T("FF", 150, 106, 9, "#4A505C", letter_space=2), T("TALK", 190, 106, 9, ORANGE, letter_space=2),
    fader(132, "VOLUME  L", "vol_l"), fader(186, "VOLUME  R", "vol_r"),
    B(16, 250, 216, 72, children=[
        *[B(x, 6, 40, 40, radius="full", fill="#23272F", border=STEEL, border_width=3, children=[B(0, 0, 14, 14, anchor="center", radius="full", fill="#05060A")]) for x in (0, 52)],
        T("A", 14, 52, 10, "#4A505C"), T("B", 66, 52, 10, "#4A505C"), T("PHONES", 104, 20, 10, "#4A505C", letter_space=3),
        B(0, 14, 22, 22, anchor="top-right", radius="full", fill="#3B1208", unless="playing"),
        B(0, 14, 22, 22, anchor="top-right", radius="full", fill=ORANGE, shadow=ORANGE, shadow_blur=14, shadow_y=0, shadow_opa=90, when="playing"),
        T("BATT", 0, 46, 9, "#4A505C", anchor="top-right", letter_space=2)])])
root = B(0, 0, "100%", "100%", fill="#0E1014", children=[
    B(18, 14, 764, 452, radius=30, fill=BLUE, border=NAVY, border_width=4, clip=True, shadow="#000000", shadow_blur=30, shadow_y=12, shadow_opa=80, children=[
        B(0, 0, "100%", 72, fill=SILVER, fill_to=SILVER2), B(0, 72, "100%", 3, fill=STEEL), B(0, 75, "100%", 2, fill="#5C7CC4"),
        *[B(0, y, "100%", 1, fill="#FFFFFF", fill_opa=30) for y in range(6, 70, 7)],
        T("TESSERAE", 30, 14, 34, "#23272F", font="outfit", letter_space=6), T("STEREO CASSETTE PLAYER", 34, 52, 10, "#4A505C", letter_space=4),
        B(0, 22, 86, 28, anchor="top-right", x=-30, radius=14, fill=ORANGE, children=[T("TP-S 2", 0, 0, 12, "#FFFFFF", anchor="center", letter_space=2)]),
        B(0, 0, "100%", 5, anchor="bottom", fill=NAVY)]),
    door, panel])
scene = {"scene": 0, "pad": 0, "theme": "dark", "palette": {"accent": ORANGE, "text": "#FFFFFF", "page": "#0E1014", "card": BLUE, "line": NAVY, "muted": SILVER2},
         "pages": [{"id": "player", "root": root}],
         "data": {"playing": True, "talk": False, "track": "Weightless", "artist": "Marconi Union", "progress": 38, "vol_l": 62, "vol_r": 58},
         "actions": {k: {"set": k} for k in ("play", "prev", "next", "talk", "vol_l", "vol_r")} | {"play": {"set": "playing"}}}
json.dump(scene, open("scenes/lcd-cassette.json", "w"), indent=1, ensure_ascii=False)
print(len(json.dumps(scene)), "bytes")
