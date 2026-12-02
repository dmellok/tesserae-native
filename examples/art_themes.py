"""A page's colours taken from an album's cover: sample the cover, make a
readable theme of it, draw the player in that theme. What a server would do
when the track changes. Run with: uv run --with pillow python examples/art_themes.py"""
import colorsys, json, subprocess, sys
from pathlib import Path
from PIL import Image, ImageDraw

def lum(rgb):   # relative luminance, for contrast
    f = lambda c: (c / 255 / 12.92) if c / 255 <= 0.03928 else ((c / 255 + 0.055) / 1.055) ** 2.4
    r, g, b = (f(c) for c in rgb); return 0.2126 * r + 0.7152 * g + 0.0722 * b
def contrast(a, b):
    la, lb = sorted((lum(a), lum(b)), reverse=True); return (la + 0.05) / (lb + 0.05)
def hls(rgb): return colorsys.rgb_to_hls(*(c / 255 for c in rgb))
def rgb(h, l, s): return tuple(round(c * 255) for c in colorsys.hls_to_rgb(h, max(0, min(1, l)), max(0, min(1, s))))
def hexa(c): return "#%02X%02X%02X" % c

def theme_of(path):
    """Eight colours of the cover by how much of it they are; the ground from
    the most common one that has a hue, the accent from the most vivid that
    stands apart from the ground. Both are then moved until text reads."""
    img = Image.open(path).convert("RGB").resize((96, 96))
    q = img.quantize(colors=8, method=Image.Quantize.MEDIANCUT)
    pal = q.getpalette()[:24]
    counts = sorted(q.getcolors(), reverse=True)
    swatches = [(n / 9216, tuple(pal[i * 3:i * 3 + 3])) for n, i in counts]
    def weight_ground(s):
        share, c = s; h, l, sat = hls(c); return share * (0.4 + sat)
    ground_src = max(swatches, key=weight_ground)[1]
    gh, gl, gs = hls(ground_src)
    page = rgb(gh, 0.085, min(gs, 0.45))            # dark enough for white text, still of the cover's hue
    card = rgb(gh, 0.15, min(gs, 0.40))
    def hue_gap(a, b): d = abs(a - b); return min(d, 1 - d)
    def weight_accent(s):
        share, c = s; h, l, sat = hls(c)
        return (sat * (1 - abs(l - 0.55) * 1.4)) * (0.35 + hue_gap(h, gh) * 2.2) * (0.3 + share ** 0.5)
    ah, al, asat = hls(max(swatches, key=weight_accent)[1])
    if asat < 0.18: ah, asat = gh, 0.5              # a cover with no colour to speak of: a lighter tone of its own
    accent = rgb(ah, 0.64, max(asat, 0.62))
    while contrast(accent, card) < 3.2: accent = rgb(ah, hls(accent)[1] + 0.03, max(asat, 0.62))
    on_accent = (20, 16, 24) if contrast(accent, (20, 16, 24)) >= contrast(accent, (255, 255, 255)) else (255, 255, 255)
    return {"page": page, "card": card, "accent": accent, "accent2": rgb((ah + 0.04) % 1, 0.56, max(asat, 0.62)), "on_accent": on_accent,
            "text": (250, 246, 240), "muted": rgb(gh, 0.70, 0.14), "line": rgb(gh, 0.24, min(gs, 0.35)), "glow": rgb(ah, 0.5, 0.7),
            "swatches": [c for _, c in swatches]}

def scene(t, track, artist):
    c = {k: hexa(v) for k, v in t.items() if k != "swatches"}
    def T(text, x0, y0, size, color, font="semibold", **m):
        return {"type": "text", "text": text, "x": x0, "y": y0, "font": font, "font_size": size, "color": color, **m}
    def B(x0, y0, w, h, **m):
        return {"type": "box", "x": x0, "y": y0, "w": w, "h": h, **m}
    I = lambda n, s, **m: {"type": "icon", "icon": n, "size": s, **m}
    root = B(0, 0, "100%", "100%", fill=c["page"], clip=True, children=[
        B(380, -220, 560, 560, radius="full", fill=c["glow"], fill_opa=13), B(-180, 240, 460, 460, radius="full", fill=c["glow"], fill_opa=9),
        B(16, 12, 44, 44, radius=22, fill="#FFFFFF", fill_opa=10, color=c["text"], children=[I("arrow-left", 22, anchor="center")]),
        T("Living room speakers", 0, 22, 17, c["text"], anchor="top"),
        B(0, 12, 44, 44, anchor="top-right", x=-16, radius=22, fill="#FFFFFF", fill_opa=10, color=c["text"], children=[I("speaker-high", 22, anchor="center")]),
        B(16, 70, 768, 280, radius=30, fill=c["card"], children=[
            B(22, 22, 236, 236, radius=28, fill=c["line"], shadow="#000000", shadow_blur=36, shadow_y=14, shadow_opa=45),
            T("NOW PLAYING", 286, 34, 12, c["accent"], letter_space=3),
            T(track, 284, 54, 40, c["text"], font="outfit", w=470), T(artist, 286, 108, 19, c["muted"], font="regular"),
            {"type": "bar", "x": 286, "y": 150, "w": 456, "bind": "progress", "size": 8},
            T("1:21", 286, 166, 13, c["muted"], font="regular"), T("4:34", 0, 166, 13, c["muted"], font="regular", anchor="top-right", x=-26),
            B(390, 190, 56, 56, radius=28, fill="#FFFFFF", fill_opa=10, color=c["text"], children=[I("skip-back", 26, anchor="center")]),
            B(466, 180, 76, 76, radius=38, fill=c["accent"], fill_to=c["accent2"], color=c["on_accent"], shadow=c["accent2"], shadow_blur=30, shadow_y=8, shadow_opa=45,
              children=[I("pause", 36, anchor="center")]),
            B(562, 190, 56, 56, radius=28, fill="#FFFFFF", fill_opa=10, color=c["text"], children=[I("skip-forward", 26, anchor="center")])]),
        B(16, 366, 500, 82, radius=26, fill=c["card"], children=[I("speaker-high", 26, anchor="left", x=22, color=c["accent"]),
            {"type": "bar", "anchor": "left", "x": 66, "w": 350, "bind": "volume", "size": 18},
            T("32%", 0, 0, 22, c["text"], font="outfit", anchor="right", x=-22)]),
        B(532, 366, 118, 82, radius=26, fill=c["accent"], color=c["on_accent"], children=[I("television", 26, anchor="top", y=14), T("Lounge", 0, -12, 13, None, anchor="bottom")]),
        B(658, 366, 126, 82, radius=26, fill=c["card"], color=c["muted"], children=[I("moon", 26, anchor="top", y=14), T("Bedroom", 0, -12, 13, None, anchor="bottom")])])
    def strip(n):
        if isinstance(n, dict): return {k: strip(v) for k, v in n.items() if v is not None}
        return [strip(x) for x in n] if isinstance(n, list) else n
    return {"scene": 0, "pad": 0, "theme": "dark", "pages": [{"id": "music", "root": strip(root)}], "data": {"progress": 30, "volume": 32},
            "palette": {"accent": c["accent"], "text": c["text"], "muted": c["muted"], "line": c["line"], "page": c["page"], "card": c["card"], "on_accent": c["on_accent"]}}

COVERS = [("miles_davis_kind_of_blue", "Blue in Green", "Miles Davis · Kind of Blue"), ("daft_punk_discovery", "Digital Love", "Daft Punk · Discovery"),
          ("fleetwood_mac_rumours", "Dreams", "Fleetwood Mac · Rumours"), ("tame_impala_currents", "Let It Happen", "Tame Impala · Currents")]
out = Path("out"); shots = []
for name, track, artist in COVERS:
    cover = Image.open(out / "art" / f"{name}.jpg").convert("RGB")
    t = theme_of(out / "art" / f"{name}.jpg")
    (out / "_art.json").write_text(json.dumps(scene(t, track, artist)))
    subprocess.run(["./build/tn-render", str(out / "_art.json"), str(out / f"art-{name}.png"), "--at", "2500"], check=True)
    page = Image.open(out / f"art-{name}.png").convert("RGB")
    # The cover itself, where the device would be handed it as a picture.
    art = cover.resize((236, 236), Image.LANCZOS); mask = Image.new("L", (236, 236), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, 235, 235), 28, fill=255); page.paste(art, (38, 92), mask)
    # What was sampled, as a strip under the page, to see where the theme came from.
    full = Image.new("RGB", (800, 510), (24, 24, 24)); full.paste(page, (0, 0))
    d = ImageDraw.Draw(full)
    for i, c in enumerate(t["swatches"]): d.rectangle((8 + i * 34, 486, 36 + i * 34, 504), fill=c)
    for i, k in enumerate(["page", "card", "accent", "muted"]): d.rectangle((500 + i * 74, 486, 566 + i * 74, 504), fill=t[k])
    full.save(out / f"art-{name}.png"); shots.append(full)
    print(name, {k: hexa(t[k]) for k in ("page", "card", "accent", "on_accent")}, "text on card %.1f, accent on card %.1f" % (contrast(t["text"], t["card"]), contrast(t["accent"], t["card"])))
sheet = Image.new("RGB", (1616, 1036), (24, 24, 24))
for i, s in enumerate(shots): sheet.paste(s, (8 + (i % 2) * 808, 8 + (i // 2) * 518))
sheet.save(out / "art-themes.png")
