"""A nixie clock: six glass tubes on a walnut base, the lit numeral in front of
the dark ones stacked behind it, a wire mesh across the glass."""
import json
HOT, CORE, EMBER, GLASS, DIMN = "#FF8A2B", "#FFD9A0", "#FF5A00", "#15100C", "#3A2314"
def T(text, x0, y0, size, color, font="regular", **m):
    n = {"type": "text", "text": text, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m)
    return {k: v for k, v in n.items() if v is not None}
def V(key, x0, y0, size, color, font="regular", **m):
    n = {"type": "text", "bind": key, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m); return n
def B(x0, y0, w, h, **m):
    n = {"type": "box", "x": x0, "y": y0, "w": w, "h": h}; n.update(m); return n

def tube(x, key, w=96, h=216, size=124):
    return B(x, 62, w, h + 12, children=[
        B(w // 2 - 9, 0, 18, 24, radius=9, fill="#241A13", border="#4A3A2C", border_width=2),                       # the pip the air was drawn out by
        B(0, 12, w, h, radius=w // 2 - 6, fill="#1D1611", fill_to="#0C0806", border="#4A3A2C", border_width=2, clip=True, children=[
            B(0, 0, w - 26, h - 70, anchor="center", y=6, radius=40, fill=EMBER, fill_opa=16, shadow=EMBER, shadow_blur=46, shadow_y=0, shadow_opa=55),  # the glow in the gas
            *[T(d, dx, 0, size, DIMN, anchor="center", y=4) for d, dx in (("8", -3), ("0", 3))],                    # the numerals not lit, behind
            V(key, 0, 0, size, HOT, anchor="center", y=4), V(key, 1, 0, size, CORE, anchor="center", y=4, font="regular", font_size=size - 2),
            *[B(0, y, "100%", 1, fill="#000000", fill_opa=30) for y in range(34, h - 30, 5)],                        # the mesh
            B(12, 34, 5, h - 96, radius=3, fill="#FFFFFF", fill_opa=9), B(w - 20, 60, 3, h - 150, radius=2, fill="#FFFFFF", fill_opa=6),   # light on the glass
            B(0, 0, "100%", 26, anchor="bottom", fill="#0A0705", fill_opa=85)]),
        *[B(w // 2 - 22 + i * 12, h + 8, 4, 12, fill="#8E7B55") for i in range(4)]])                                # its pins
def colon(x):
    return [B(x, y, 12, 12, radius="full", fill=CORE, shadow=EMBER, shadow_blur=18, shadow_y=0, shadow_opa=90) for y in (146, 206)]
def small(x, key, unit, label, w=150):
    return B(x, 388, w, 64, radius=10, fill="#0E0A07", border="#3A2D22", border_width=2, children=[
        B(0, 0, w - 30, 30, anchor="center", y=-6, radius=14, fill=EMBER, fill_opa=10, shadow=EMBER, shadow_blur=22, shadow_y=0, shadow_opa=40),
        V(key, 0, 0, 30, HOT, anchor="center", y=-8, unit=unit), T(label, 0, 0, 10, "#8E7B55", font="semibold", anchor="bottom", y=-7, letter_space=3)])
def toggle(x, key, word):
    return B(x, 388, 74, 64, children=[
        B(0, 0, 34, 34, anchor="top", radius="full", fill="#C9B27A", fill_to="#8E7B55", border="#4A3A2C", border_width=2, bind=key, toggle=True, action=key),
        B(0, -6, 10, 30, anchor="top", radius=5, fill="#E8E2D0", fill_to="#9C9686", when=key), B(0, 12, 10, 30, anchor="top", radius=5, fill="#B9B3A2", fill_to="#6E6A5E", unless=key),
        T(word, 0, 0, 10, "#8E7B55", font="semibold", anchor="bottom", y=-2, letter_space=3)])

xs = [47, 157, 311, 421, 575, 685]
root = B(0, 0, "100%", "100%", fill="#0A0705", clip=True, children=[
    B(100, 20, 600, 320, radius="full", fill=EMBER, fill_opa=7), B(220, 90, 360, 200, radius="full", fill=EMBER, fill_opa=6),      # the room, lit by it
    *[tube(x, k) for x, k in zip(xs, ["h1", "h2", "m1", "m2", "s1", "s2"])], *colon(276), *colon(540),
    B(26, 292, 748, 74, radius=12, fill="#4A2C17", fill_to="#2C190C", border="#1A0E06", border_width=3, shadow="#000000", shadow_blur=24, shadow_y=10, shadow_opa=80, children=[
        B(0, 0, "100%", 6, fill="#C9B27A", fill_opa=70), B(14, 16, 720, 2, fill="#5C3A20"), B(14, 40, 720, 2, fill="#3A2110"),
        B(0, 0, 250, 30, anchor="center", y=8, radius=4, fill="#C9B27A", fill_to="#9A8556", border="#4A3A2C", border_width=2, children=[T("TESSERAE  ·  MODEL N-6", 0, 0, 11, "#2C190C", font="semibold", anchor="center", letter_space=3)])]),
    small(26, "inside", "°", "INSIDE"), small(188, "humidity", "%", "HUMIDITY"), small(350, "power", " W", "POWER", 170),
    toggle(552, "lamp", "LAMP"), toggle(626, "dim", "DIM"), toggle(700, "chime", "CHIME")])
data = {"h1": "1", "h2": "9", "m1": "4", "m2": "1", "s1": "0", "s2": "7", "inside": 21.4, "humidity": 46, "power": 412, "lamp": True, "dim": False, "chime": True}
scene = {"scene": 0, "pad": 0, "theme": "dark", "palette": {"accent": HOT, "text": HOT, "page": "#0A0705", "card": GLASS, "line": "#3A2D22", "muted": "#8E7B55"},
         "pages": [{"id": "nixie", "root": root}], "data": data, "actions": {k: {"set": k} for k in ("lamp", "dim", "chime")}}
json.dump(scene, open("scenes/lcd-nixie.json", "w"), indent=1, ensure_ascii=False)
print(len(json.dumps(scene)), "bytes")
