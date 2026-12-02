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
    """A theme from a cover, read pixel by pixel.

    The ground takes the hue the cover has most of, weighted by how coloured
    each pixel is, and only as much colour as the cover has: a black and white
    cover gets a near-neutral page. The accent is the most vivid hue on the
    cover that stands apart from the ground, even when it is a small detail,
    and it is not made more saturated than it was. A cover with no vivid colour
    gets its own light tone as the accent instead of an invented bright one."""
    img = Image.open(path).convert("RGB").resize((128, 128))
    px = [img.getpixel((x, y)) for y in range(128) for x in range(128)]
    n = len(px)
    def chroma(c): return (max(c) - min(c)) / 255
    def hue_gap(a, b): d = abs(a - b); return min(d, 1 - d)
    chromas = sorted(chroma(c) for c in px)
    mean_chroma = sum(chromas) / n
    peak = chromas[int(n * 0.996)]        # how coloured the cover's most coloured hundredth is
    # the ground
    bins = [0.0] * 24
    for c in px: bins[int(hls(c)[0] * 24) % 24] += chroma(c)
    gh = (max(range(24), key=bins.__getitem__) + 0.5) / 24
    mono = peak < 0.2                    # nothing on it is more than tinted
    gs = 0.05 if mono else min(0.42, mean_chroma * 1.7 + 0.06)
    q = img.quantize(colors=8, method=Image.Quantize.MEDIANCUT)
    pal = q.getpalette()[:24]
    swatches = [(k / n, tuple(pal[i * 3:i * 3 + 3])) for k, i in sorted(q.getcolors(), reverse=True)]
    if mono:
        lights = [c for share, c in swatches if hls(c)[1] > 0.6 and share > 0.03]
        if lights: gh = hls(lights[0])[0]
    page, card = rgb(gh, 0.08, gs), rgb(gh, 0.145, gs * 0.9)
    # the accent: vivid pixels by hue, a small bright detail counting for more than its size
    # "Vivid" is by the cover's own measure: a muted cover's strongest colour still counts.
    floor = max(0.16, peak * 0.55)
    vivid = [c for c in px if chroma(c) > floor and 0.2 < hls(c)[1] < 0.85]
    hb = [[] for _ in range(36)]
    for c in vivid: hb[int(hls(c)[0] * 36) % 36].append(c)
    def score(b):
        if len(hb[b]) < n * 0.0015: return 0.0
        strength = sum(chroma(c) ** 2 for c in hb[b]) / len(hb[b])
        return (len(hb[b]) / n) ** 0.35 * strength * (0.45 + 2.2 * hue_gap((b + 0.5) / 36, gh))
    best = max(range(36), key=score)
    if not mono and score(best) > 0:
        group = hb[best]
        ah = (best + 0.5) / 36
        src_sat = sorted(hls(c)[2] for c in group)[len(group) // 2]
        asat, al = min(1.0, max(0.42, src_sat * 1.05)), 0.62
    else:
        # nothing vivid: the cover's own light tone, kept quiet
        lights = sorted((c for share, c in swatches if share > 0.02), key=lambda c: -hls(c)[1])
        ah, _, s0 = hls(lights[0]) if lights else (gh, 0, 0)
        asat, al = min(0.32, s0), 0.86
    accent = rgb(ah, al, asat)
    while contrast(accent, card) < 3.4 and hls(accent)[1] < 0.95: accent = rgb(ah, hls(accent)[1] + 0.03, asat)
    dark = (20, 16, 24)
    on_accent = dark if contrast(accent, dark) >= contrast(accent, (255, 255, 255)) else (255, 255, 255)
    return {"page": page, "card": card, "accent": accent, "accent2": rgb((ah + 0.035) % 1, hls(accent)[1] - 0.07, asat), "on_accent": on_accent,
            "text": (250, 246, 240), "muted": rgb(gh, 0.70, min(0.14, gs)), "line": rgb(gh, 0.24, gs * 0.8), "glow": rgb(ah, 0.5, min(0.7, asat)),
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
