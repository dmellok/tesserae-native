"""Four tile pages in soft relief: everything pressed out of, or into, one
surface, by a light from the top left. Between them they use nearly every part
the renderer has."""
import json, math
def T(text, x0, y0, size, color, font="semibold", **m):
    n = {"type": "text", "text": text, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m)
    return {k: v for k, v in n.items() if v is not None}
def V(key, x0, y0, size, color, font="outfit", **m):
    n = {"type": "text", "bind": key, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m); return n
def B(x0, y0, w, h, **m):
    n = {"type": "box", "x": x0, "y": y0, "w": w, "h": h}; n.update(m); return n
def I(name, size, **m): return {"type": "icon", "icon": name, "size": size, **m}
def polar(cx, cy, r, deg): a = math.radians(deg); return [cx + r * math.cos(a), cy + r * math.sin(a)]

class Soft:
    """A surface and its two shadows. raised(): a tile standing out of it;
    well(): a hollow pressed into it; key(): a tile that goes in when on."""
    def __init__(self, base, light, dark, sunk, ink, mute, accent):
        self.base, self.light, self.dark, self.sunk, self.ink, self.mute, self.accent = base, light, dark, sunk, ink, mute, accent
        self.data, self.actions = {}, {}
    def raised(self, x, y, w, h, kids=(), r=24, d=7, **m):
        return [B(x, y, w, h, radius=r, fill=self.base, shadow=self.light, shadow_x=-d, shadow_y=-d, shadow_blur=d * 2, shadow_opa=100),
                B(x, y, w, h, radius=r, fill=self.base, shadow=self.dark, shadow_x=d, shadow_y=d, shadow_blur=d * 2, shadow_opa=100, children=list(kids), **m)]
    def well(self, x, y, w, h, kids=(), r=18, **m):
        return [B(x, y, w, h, radius=r, fill=self.sunk, border=self.dark, border_width=1, children=[
            B(0, 0, "100%", 5, fill=self.dark, fill_opa=45), B(0, 0, 5, "100%", fill=self.dark, fill_opa=30), *kids], clip=True, **m)]
    def key(self, x, y, w, h, key, on, kids, r=22, d=6, hold=False):
        self.data[key] = on; self.actions[key] = {"set": key}
        flat = {"shadow_opa": 0, "fill": self.sunk}
        return [B(x, y, w, h, radius=r, fill=self.base, shadow=self.light, shadow_x=-d, shadow_y=-d, shadow_blur=d * 2, shadow_opa=100, bind=key, on=flat),
                B(x, y, w, h, radius=r, fill=self.base, shadow=self.dark, shadow_x=d, shadow_y=d, shadow_blur=d * 2, shadow_opa=100, color=self.mute,
                  bind=key, toggle=True, action=key, hold=hold, on={**flat, "color": self.accent, "border": self.dark, "border_width": 1}, down={"move": [1, 1]}, children=list(kids))]
    def push(self, x, y, size, glyph, action, primary=False):
        self.actions[action] = {"set": action}
        look = {"fill": self.accent, "color": "#FFFFFF"} if primary else {"fill": self.base, "color": self.ink}
        d = 6
        return [B(x, y, size, size, radius="full", fill=self.base, shadow=self.light, shadow_x=-d, shadow_y=-d, shadow_blur=d * 2, shadow_opa=100),
                B(x, y, size, size, radius="full", shadow=self.dark, shadow_x=d, shadow_y=d, shadow_blur=d * 2, shadow_opa=100, action=action,
                  down={"move": [2, 2], "shadow_opa": 0}, children=[I(glyph, size // 2, anchor="center")], **look)]
    def save(self, name, kids, theme="light"):
        root = B(0, 0, "100%", "100%", fill=self.base, children=kids)
        palette = {"accent": self.accent, "text": self.ink, "muted": self.mute, "line": self.sunk, "page": self.base, "card": self.base, "card_down": self.sunk, "on_accent": "#FFFFFF"}
        json.dump({"scene": 0, "pad": 0, "theme": theme, "palette": palette, "pages": [{"id": name, "root": root}], "data": self.data, "actions": self.actions},
                  open(f"scenes/lcd-soft-{name}.json", "w"), indent=1, ensure_ascii=False)

# ---- 1. climate (light) -------------------------------------------------------------
s = Soft("#E4E9F0", "#FFFFFF", "#B9C2D0", "#D8DEE8", "#2E3A4D", "#8492A6", "#5B7CFA")
s.data.update(target=21.5, now=20.4, humidity=46, mode="Heat", fan=40, temp_h=[19, 18.6, 18.4, 18.9, 19.6, 20.2, 20.8, 21.2, 21.4, 21.1, 20.7, 20.4], set_h=[18, 18, 18, 18, 21.5, 21.5, 21.5, 21.5, 21.5, 21.5, 21.5, 21.5])
s.actions.update(target={"set": "target"}, mode={"set": "mode"}, fan={"set": "fan"})
ticks = [{"type": "line", "width": 2, "color": s.mute if i % 5 else s.ink, "rounded": False, "points": [polar(125, 125, 108, 135 + i * 9), polar(125, 125, 116 if i % 5 else 120, 135 + i * 9)]} for i in range(31)]
rooms = [("living", "Living", "lightbulb-filament", True), ("kitchen", "Kitchen", "fire", False), ("bed", "Bedroom", "moon", False), ("office", "Office", "fan", True)]
s.save("climate", [
    T("Climate", 28, 18, 30, s.ink, font="outfit"), T("Living room · heating to 21.5°", 30, 60, 14, s.mute, font="regular"),
    *s.raised(28, 92, 250, 250, [*ticks,
        {"type": "arc", "x": 25, "y": 25, "w": 200, "h": 200, "start": 135, "end": 45, "width": 12, "color": s.accent, "track": s.sunk, "bind": "target", "min": 16, "max": 28, "rounded": True}], r=125, d=9),
    *s.well(73, 137, 160, 160, [V("target", 0, 0, 46, s.ink, anchor="center", y=-8, unit="°", precision=1), T("SET TO", 0, 0, 10, s.mute, anchor="center", y=32, letter_space=3)], r=80),
    *s.raised(28, 364, 250, 92, [{"type": "stepper", "anchor": "center", "w": 218, "bind": "target", "action": "target", "min": 16, "max": 28, "step": 0.5, "unit": "°", "size": 56, "style": "strong"}]),
    *s.raised(302, 92, 470, 76, [{"type": "segments", "anchor": "center", "w": 438, "size": 46, "bind": "mode", "action": "mode", "options": [{"label": "Heat", "value": "Heat", "icon": "fire"}, {"label": "Cool", "value": "Cool", "icon": "snowflake"}, {"label": "Auto", "value": "Auto", "icon": "wind"}, {"label": "Off", "value": "Off", "icon": "power"}]}]),
    *s.raised(302, 190, 300, 152, [T("LAST 24 HOURS", 18, 14, 10, s.mute, letter_space=3), V("now", 0, 10, 18, s.ink, anchor="top-right", x=-18, unit="°", precision=1)]),
    *s.well(318, 224, 268, 102, [{"type": "graph", "x": 10, "y": 8, "w": 250, "h": 86, "history": "temp_h", "history2": "set_h", "range": True, "unit": "°"}]),
    *s.raised(624, 190, 148, 152, [{"type": "arc", "anchor": "top", "y": 16, "w": 84, "h": 84, "start": 270, "end": 269, "width": 9, "color": "#3CC8A9", "track": s.sunk, "bind": "humidity", "rounded": True},
        I("drop", 26, anchor="top", y=45, color="#3CC8A9"), V("humidity", 0, 0, 20, s.ink, anchor="bottom", y=-28, unit="%"), T("HUMIDITY", 0, 0, 10, s.mute, anchor="bottom", y=-12, letter_space=3)]),
    *s.raised(302, 364, 196, 92, [I("fan", 26, x=18, y=14, color=s.accent), T("Fan", 52, 16, 15, s.ink), V("fan", 0, 16, 15, s.mute, anchor="top-right", x=-18, unit="%", font="semibold"),
        {"type": "bar", "x": 18, "y": 54, "w": 160, "bind": "fan", "action": "fan", "size": 16, "color": s.accent, "track": s.sunk}]),
    *[el for i, (k, name, g, on) in enumerate(rooms) for el in s.key(520 + (i % 2) * 130, 364 + (i // 2) * 50, 122, 42, k, on, [I(g, 20, anchor="left", x=14), T(name, 42, 0, 13, None, anchor="left")], r=16, d=4)]])

# ---- 2. media (dark) ----------------------------------------------------------------
s = Soft("#2B2E36", "#383C46", "#1B1D22", "#24272E", "#EDEFF4", "#8B92A3", "#FF8A4C")
s.data.update(playing=True, track="Weightless", artist="Marconi Union", progress=38, volume=62, source="Stream", eq=[4, 6, 8, 7, 5, 6, 9, 7, 5, 3, 4, 6])
s.actions.update(volume={"set": "volume"}, source={"set": "source"}, progress={"set": "progress"})
knob_ticks = [{"type": "line", "width": 2, "color": s.mute, "rounded": False, "points": [polar(74, 74, 62, 135 + i * 27), polar(74, 74, 70, 135 + i * 27)]} for i in range(11)]
s.save("media", [
    T("Listening", 28, 18, 30, s.ink, font="outfit"), V("artist", 30, 60, 14, s.mute, font="regular"),
    *s.raised(28, 96, 230, 230, [B(0, 0, 150, 150, anchor="center", radius="full", fill="#16181C"),
        {"type": "arc", "anchor": "center", "w": 124, "h": 124, "start": 20, "end": 120, "width": 3, "color": "#3A3E48", "spin": {"bind": "playing", "period": 2600}},
        {"type": "arc", "anchor": "center", "w": 96, "h": 96, "start": 200, "end": 300, "width": 3, "color": "#3A3E48", "spin": {"bind": "playing", "period": 2600}},
        B(0, 0, 54, 54, anchor="center", radius="full", fill=s.accent), B(0, 0, 10, 10, anchor="center", radius="full", fill="#16181C")], r=115, d=9),
    V("track", 286, 100, 38, s.ink), T("NOW PLAYING", 288, 150, 10, s.accent, letter_space=3),
    *s.well(286, 178, 486, 30, [{"type": "bar", "x": 8, "y": 8, "w": 470, "bind": "progress", "action": "progress", "size": 14, "color": s.accent, "track": s.sunk}], r=15),
    T("1:21", 288, 214, 12, s.mute, font="regular"), T("4:34", 0, 214, 12, s.mute, font="regular", anchor="top-right", x=-28),
    *s.push(300, 246, 64, "skip-back", "prev"),
    *s.key(388, 238, 80, 80, "playing", True, [I("pause", 38, anchor="center", when="playing"), I("play", 38, anchor="center", unless="playing")], r=40, d=7),
    *s.push(492, 246, 64, "skip-forward", "next"),
    *s.raised(604, 232, 168, 168, [*knob_ticks, {"type": "arc", "x": 20, "y": 20, "w": 108, "h": 108, "start": 135, "end": 45, "width": 8, "color": s.accent, "track": s.sunk, "bind": "volume", "rounded": True},
        V("volume", 0, 0, 26, s.ink, anchor="center", y=-4), T("VOL", 0, 0, 10, s.mute, anchor="center", y=22, letter_space=3)], r=84, d=8),
    *s.raised(28, 348, 330, 108, [T("EQUALISER", 18, 12, 10, s.mute, letter_space=3)]),
    *s.well(44, 376, 298, 66, [{"type": "graph", "x": 8, "y": 6, "w": 282, "h": 54, "history": "eq", "kind": "bars"}], r=14),
    *s.raised(378, 348, 204, 108, [T("SOURCE", 18, 12, 10, s.mute, letter_space=3), {"type": "segments", "x": 14, "y": 40, "w": 176, "size": 46, "bind": "source", "action": "source", "options": ["Stream", "Vinyl"]}]),
    *s.key(604, 416, 80, 40, "lounge", True, [T("Lounge", 0, 0, 12, None, anchor="center")], r=20, d=5),
    *s.key(692, 416, 80, 40, "bedroom", False, [T("Bedroom", 0, 0, 12, None, anchor="center")], r=20, d=5)], theme="dark")

# ---- 3. energy and habits (light) ---------------------------------------------------
s = Soft("#ECE7E1", "#FFFFFF", "#C9C1B6", "#E0DAD2", "#3B352E", "#958B7E", "#F2784B")
import random; random.seed(7)
s.data.update(power=1249, solar=2.4, battery=78, goal=12, boost=False, hours=[0.2, 0.2, 0.2, 0.3, 0.9, 1.1, 0.7, 0.6, 1.4, 1.2, 0.8, 0.9],
              year=[[max(0, int(random.gauss(3 + (w % 9 == 0) * 6, 3))) for _ in range(7)] for w in range(53)], speed=62)
s.actions.update(goal={"set": "goal"})
def gauge(x, key, lo, hi, unit, label, colour, deg):
    marks = [{"type": "line", "width": 2, "color": s.mute, "rounded": False, "points": [polar(74, 78, 56, 180 + i * 18), polar(74, 78, 64, 180 + i * 18)]} for i in range(11)]
    return s.raised(x, 92, 148, 148, [*marks, {"type": "arc", "x": 18, "y": 22, "w": 112, "h": 112, "start": 180, "end": 0, "width": 8, "color": colour, "track": s.sunk, "bind": key, "min": lo, "max": hi, "rounded": True},
        {"type": "line", "width": 4, "color": s.ink, "points": [[74, 78], polar(74, 78, 44, deg)]}, B(66, 70, 16, 16, radius="full", fill=s.ink),
        V(key, 0, 0, 22, s.ink, anchor="bottom", y=-30, unit=unit), T(label, 0, 0, 10, s.mute, anchor="bottom", y=-12, letter_space=3)])
apps = [("washer", "Washer", "washing-machine", True), ("car", "Car", "car", True), ("dryer", "Dryer", "wind", False)]
s.save("energy", [
    T("Energy", 28, 18, 30, s.ink, font="outfit"), T("The house today, and the year so far", 30, 60, 14, s.mute, font="regular"),
    *gauge(28, "power", 0, 2000, " W", "USING", s.accent, 180 + 1249 / 2000 * 180), *gauge(196, "solar", 0, 4, " kW", "SOLAR", "#E0A526", 180 + 2.4 / 4 * 180),
    *s.raised(364, 92, 408, 148, [T("BY THE HOUR", 18, 14, 10, s.mute, letter_space=3), T("11.8 kWh", 0, 10, 16, s.ink, anchor="top-right", x=-18)]),
    *s.well(380, 124, 376, 100, [{"type": "graph", "x": 10, "y": 8, "w": 356, "h": 84, "history": "hours", "kind": "bars", "base": True}]),
    *s.raised(28, 262, 480, 110, [T("A YEAR OF DAYS", 18, 12, 10, s.mute, letter_space=3),
        {"type": "heatmap", "x": 18, "y": 34, "w": 444, "h": 68, "rows": 7, "gap": 2, "radius": 3, "bind": "year", "color": s.accent, "empty": s.sunk}]),
    *s.raised(530, 262, 242, 110, [{"type": "arc", "x": 16, "y": 15, "w": 80, "h": 80, "start": 270, "end": 269, "width": 9, "color": "#3BAF7A", "track": s.sunk, "bind": "battery", "rounded": True},
        I("battery-charging", 26, x=43, y=42, color="#3BAF7A"), T("Home battery", 110, 22, 15, s.ink), V("battery", 110, 44, 30, s.ink, unit="%"), T("full by 15:40", 110, 82, 12, s.mute, font="regular")]),
    *[el for i, (k, name, g, on) in enumerate(apps) for el in s.key(28 + i * 110, 392, 100, 64, k, on, [I(g, 24, anchor="left", x=14), T(name, 44, 0, 13, None, anchor="left")], r=20, d=5)],
    *s.raised(364, 392, 230, 64, [T("Daily goal", 16, -8, 12, s.mute, font="regular", anchor="left"), T("kWh", 16, 9, 12, s.ink, anchor="left"), {"type": "stepper", "x": 84, "y": 12, "w": 134, "bind": "goal", "action": "goal", "min": 6, "max": 20, "step": 1, "size": 40, "style": "strong"}]),
    *s.key(612, 392, 160, 64, "boost", False, [I("lightning", 24, anchor="left", x=16), T("Hold to boost", 46, 0, 13, None, anchor="left")], r=20, d=5, hold=True)])

# ---- 4. the front door (light) ------------------------------------------------------
s = Soft("#E3E8EC", "#FFFFFF", "#B7C0C8", "#D6DCE2", "#2D3740", "#84909B", "#2FB37E")
s.data.update(mode="Home", code=3, cam="porch")
s.actions.update(mode={"set": "mode"})
pad = []
for i, d in enumerate(["1", "2", "3", "4", "5", "6", "7", "8", "9", "x", "0", "check"]):
    x, y = 28 + (i % 3) * 82, 168 + (i // 3) * 72
    s.actions["k" + d] = {"set": "code_key", "to": d}
    kid = I(d, 24, anchor="center") if d in ("x", "check") else T(d, 0, 0, 26, None, font="outfit", anchor="center")
    pad += [B(x, y, 70, 60, radius=18, fill=s.base, shadow=s.light, shadow_x=-5, shadow_y=-5, shadow_blur=10, shadow_opa=100),
            B(x, y, 70, 60, radius=18, fill=s.base, color=s.accent if d == "check" else s.ink, shadow=s.dark, shadow_x=5, shadow_y=5, shadow_blur=10, shadow_opa=100, action="k" + d,
              down={"move": [1, 1], "shadow_opa": 0, "fill": s.sunk}, children=[kid])]
people = [("A", "Alex", "Home", "#5B7CFA"), ("S", "Sam", "Home", "#B476F0"), ("R", "Robin", "Away", "#B7C0C8")]
s.save("door", [
    T("Front door", 28, 18, 30, s.ink, font="outfit"), T("Locked · armed for home", 30, 60, 14, s.mute, font="regular"),
    *s.well(28, 96, 234, 54, [*[B(28 + i * 46, 0, 18, 18, anchor="left", radius="full", fill=s.ink if i < 3 else None, border=s.mute, border_width=2) for i in range(4)]], r=20),
    *pad,
    *s.raised(290, 96, 482, 76, [{"type": "segments", "anchor": "center", "w": 450, "size": 46, "bind": "mode", "action": "mode", "options": [{"label": "Home", "value": "Home", "icon": "house"}, {"label": "Away", "value": "Away", "icon": "lock"}, {"label": "Night", "value": "Night", "icon": "moon"}]}]),
    *s.raised(290, 194, 264, 168, []),
    *s.well(302, 206, 240, 144, [{"type": "image", "bind": "cam", "frame": False, "x": 0, "y": 0, "w": 240, "h": 144},
        B(10, 10, 70, 24, radius=12, fill="#000000", fill_opa=50, children=[B(0, 0, 8, 8, anchor="left", x=10, radius=4, fill="#FF5A52"), T("LIVE", 24, 0, 10, "#FFFFFF", anchor="left", letter_space=2)]),
        T("Porch", 12, 0, 14, "#FFFFFF", anchor="bottom-left", y=-10)], r=16),
    *s.key(574, 194, 198, 76, "front", True, [I("lock", 28, anchor="left", x=18, when="front"), I("lock-open", 28, anchor="left", x=18, unless="front"), T("Front door", 56, -9, 15, None, anchor="left"),
        T("Locked", 56, 10, 12, s.mute, font="regular", anchor="left", when="front"), T("Unlocked", 56, 10, 12, s.mute, font="regular", anchor="left", unless="front")]),
    *s.key(574, 286, 198, 76, "garage", False, [I("garage", 28, anchor="left", x=18), T("Garage", 56, -9, 15, None, anchor="left"), T("Hold to open", 56, 10, 12, s.mute, font="regular", anchor="left")], hold=True),
    *s.raised(290, 384, 482, 72, [T("AT HOME", 18, 10, 10, s.mute, letter_space=3),
        *[B(110 + i * 122, 0, 112, 44, anchor="left", children=[B(0, 0, 36, 36, anchor="left", radius="full", fill=c, color="#FFFFFF", children=[T(a, 0, 0, 15, None, anchor="center")]),
            T(n, 44, -8, 13, s.ink, anchor="left"), T(st, 44, 9, 11, s.mute, font="regular", anchor="left")]) for i, (a, n, st, c) in enumerate(people)]])])
print("ok")
