"""The E1003's console again, for a colour LCD and in another school: five
pages in the Bauhaus manner. Cream ground, red, blue and yellow blocks, black
rules, circles and quarter circles, lowercase type. A mock-up: the values are
sample data, though every key is one the live console reads."""
import json, math
C, K, R, BL, Y, LN = "#F1E9D6", "#1A1A1A", "#D8352A", "#1F4E9C", "#F2B81E", "#D9CFB8"
data, actions = {}, {}
def T(text, size, color=K, font="outfit", **m): return {"type": "text", "text": text, "font": font, "font_size": size, "color": color, **m}
def V(key, size, color=K, font="outfit", **m): return {"type": "text", "bind": key, "font": font, "font_size": size, "color": color, **m}
def I(name, size, **m): return {"type": "icon", "icon": name, "size": size, **m}
def B(x0, y0, w, h, kids=(), **m): return {"type": "box", "x": x0, "y": y0, "w": w, "h": h, "children": list(kids), **m}
def O(x0, y0, d, fill, kids=(), **m): return B(x0, y0, d, d, kids, radius="full", fill=fill, **m)
def cap(text, color=K, **m): return T(text, 11, color, font="semibold", letter_space=1, **m)
def quarter(x0, y0, r, fill, corner="bl"):
    dx, dy = {"bl": (-r, 0), "br": (0, 0), "tl": (-r, -r), "tr": (0, -r)}[corner]
    return B(x0, y0, r, r, [O(dx, dy, 2 * r, fill)], clip=True)
def arc(x0, y0, d, key, color, track, lo=0, hi=100, width=12, start=270, end=269):
    return {"type": "arc", "x": x0, "y": y0, "w": d, "h": d, "start": start, "end": end, "width": width, "color": color, "track": track, "bind": key, "min": lo, "max": hi}
def meter(x0, y0, w, label, key, lo, hi, unit, color=K, precision=0, ink=K):
    return [cap(label, ink, x=x0, y=y0), V(key, 13, ink, x=x0 + w - 60, y=y0 - 2, w=60, align="right", unit=unit, precision=precision),
            {"type": "bar", "x": x0, "y": y0 + 18, "w": w, "size": 8, "bind": key, "min": lo, "max": hi, "color": color, "track": LN}]
def sets(*keys): actions.update({k: {"set": k} for k in keys})

TABS = [("overview", "house"), ("fabrication", "package"), ("climate", "snowflake"), ("habitat", "heart"), ("systems", "chart-line")]
HUES = [Y, R, BL, Y, R]
def page(pid, kids):
    rail = [B(0, 0, 64, "100%", fill=K), B(14, 16, 36, 36, [O(0, 0, 18, R), B(18, 18, 18, 18, fill=BL), B(18, 0, 18, 18, fill=Y)])]
    for i, (p, icon) in enumerate(TABS):
        on = p == pid
        rail.append(O(10, 76 + i * 74, 44, HUES[i] if on else K, [I(icon, 22, anchor="center")], color=K if on else C,
                      **({} if on else {"opens": p, "border": "#444444", "border_width": 2, "down": {"fill": C, "color": K}})))
    head = [T(pid, 34, x=82, y=4), {**T("", 34, anchor="top-right", x=-14, y=4, w="content"), "time": "24"}, {**T("", 13, "#6B655A", font="regular", anchor="top-right", x=-112, y=24, w="content"), "time": "date"},
            B(82, 50, 704, 3, fill=K)]
    return {"id": pid, "root": B(0, 0, "100%", "100%", [*rail, *head, *kids], fill=C)}

# -- overview ----------------------------------------------------------------------------
data.update(wx=14, wx_cond="partly cloudy", wx_hum=60, wx_wind=12, wx_cloud=40, wx_uv=2.0, wx_dew=10.0, wx_pres=1008, p_prog=44, p_left=1.0, p_noz=220, p_bed=60, p_status="running")
LIGHTS = [("bedside", "bedside", "moon", True, Y, K), ("headboard", "headboard", "lightbulb-filament", False, R, C), ("tall", "tall lamp", "lightbulb", True, BL, C),
          ("short", "short lamp", "lightbulb", False, Y, K), ("bar_l", "bar left", "lightning", False, R, C), ("bar_r", "bar right", "lightning", True, BL, C)]
def lamp(i, key, name, icon, on, hue, ink):
    data[key] = on; sets(key)
    return B(82 + (i % 3) * 124, 268 + (i // 3) * 102, 118, 96, [I(icon, 30, x=12, y=10), O(0, 12, 20, None, anchor="top-right", x=-12, border=K, border_width=3, bind=key, on={"fill": K}),
        T(name, 15, None, anchor="bottom-left", x=12, y=-12)], fill=C, border=K, border_width=3, color=K, bind=key, toggle=True, action=key, on={"fill": hue, "color": ink}, down={"move": [2, 2]})
def blind(i, key, name, open_):
    data[key] = "open" if open_ else "closed"; sets(key)
    o = {"is": "open"}
    return B(458, 268 + i * 50, 150, 44, [quarter(0, 0, 44, Y, "br") if False else O(8, 0, 28, Y, anchor="left", when=key, **o), O(8, 0, 28, K, anchor="left", unless=key, **o),
        T(name, 15, None, anchor="left", x=46, y=-8), T("open", 11, None, font="regular", anchor="left", x=46, y=9, when=key, **o), T("shut", 11, None, font="regular", anchor="left", x=46, y=9, unless=key, **o)],
        fill=C, border=K, border_width=3, color=K, bind=key, action=key, down={"move": [2, 2]}, **o)
sets("all_off")
overview = page("overview", [
    B(82, 62, 232, 198, [T("outside", 15, C, x=16, y=12), V("wx", 96, C, x=12, y=26, unit="°", precision=0), O(150, -46, 130, K), B(16, 148, 200, 3, fill=C), V("wx_cond", 15, C, x=16, y=160)], fill=R, clip=True),
    B(320, 62, 232, 198, [T("printing", 15, C, x=16, y=12), arc(16, 44, 128, "p_prog", Y, "#173B77", width=18), V("p_prog", 34, C, x=16, y=88, w=128, align="center", unit="%", precision=0),
        cap("left", C, x=158, y=60), V("p_left", 22, C, x=158, y=74, unit=" h", precision=1), cap("nozzle", C, x=158, y=112), V("p_noz", 22, C, x=158, y=126, unit="°", precision=0),
        B(0, 0, 232, 198, opens="fabrication")], fill=BL, clip=True),
    B(558, 62, 228, 198, [T("air", 15, x=14, y=10), O(0, 10, 26, Y, anchor="top-right", x=-12), B(0, 10, 26, 26, fill=BL, anchor="top-right", x=-28, fill_opa=90),
        *meter(14, 44, 200, "humid", "wx_hum", 0, 100, "%", BL), *meter(14, 82, 200, "wind", "wx_wind", 0, 60, " km/h", R), *meter(14, 120, 200, "cloud", "wx_cloud", 0, 100, "%", K),
        *meter(14, 158, 200, "uv", "wx_uv", 0, 11, "", Y, 1)], fill=C, border=K, border_width=3),
    *[lamp(i, *l) for i, l in enumerate(LIGHTS)],
    blind(0, "bed_blind", "bedroom", True), blind(1, "lounge_blind", "lounge", False), blind(2, "office_blind", "office", False),
    B(458, 418, 150, 46, [I("power", 20, anchor="left", x=12), T("all off", 15, None, anchor="left", x=42)], fill=K, color=C, action="all_off", down={"move": [2, 2]}),
    B(614, 268, 172, 196, [quarter(0, 86, 110, R, "bl"), O(96, 14, 62, BL), T("dew", 13, x=14, y=14), V("wx_dew", 30, x=12, y=30, unit="°", precision=1),
        T("pressure", 13, x=110, y=118, w="content"), V("wx_pres", 22, x=-12, y=136, anchor="top-right", w="content"), T("hPa", 11, "#6B655A", font="regular", anchor="bottom-right", x=-12, y=-14, w="content")],
      fill=Y, clip=True)])

# -- fabrication ---------------------------------------------------------------------------
data.update(p_nl=220, p_nlt=220, p_nr=40, p_nrt=0, p_bedt=60, p_ch=33, p_fan=100, p_aux=80, p_exh=60, p_hb=0, p_len=17.8, p_wt=54, p_use=35, p_amsh=41, p_amst=31.6, p_layer=40, p_layers=197,
            p_task="3-plinth-with-lugs-black-r3.stl", p_cover="plinth", h_noz=[25, 30, 120, 200, 220, 221, 219, 220, 220, 221, 220, 219, 220, 220], h_bed=[24, 30, 45, 58, 60, 60, 61, 60, 60, 59, 60, 60, 60, 60])
def heat(x0, key, target, name, hue, ink, hi):
    return [O(x0, 100, 76, hue, [arc(7, 7, 62, key, ink, None, 0, hi, 5, 135, 45), V(key, 19, ink, anchor="center", y=-3, w="content", unit="°", precision=0)]),
            T(name, 13, x=x0 - 8, y=186, w=92, align="center"), *([V(target, 11, "#6B655A", font="regular", x=x0 - 8, y=206, w=92, align="center", prefix="set ", unit="°", precision=0)] if target else [])]
fabrication = page("fabrication", [
    B(82, 62, 190, 198, [T("job", 15, x=14, y=10), arc(30, 38, 130, "p_prog", K, "#D9A312", width=18), V("p_prog", 34, x=30, y=82, w=130, align="center", unit="%", precision=0),
        V("p_layer", 13, x=14, y=174, precision=0, prefix="layer ", w="content"), V("p_layers", 13, x=92, y=174, precision=0, prefix="of ", w="content"), V("p_status", 13, anchor="bottom-right", x=-14, y=-8, w="content")], fill=Y, clip=True),
    B(278, 62, 150, 198, [T("on the plate", 15, x=12, y=10), B(12, 36, 126, 112, [{"type": "image", "bind": "p_cover", "frame": False, "x": 0, "y": 0, "w": 126, "h": 112}], fill=LN, clip=True),
        V("p_task", 11, font="semibold", x=12, y=154, w=126, h=36)], fill=C, border=K, border_width=3),
    B(434, 62, 352, 198, [T("thermals", 15, x=14, y=10)], fill=C, border=K, border_width=3),
    *heat(452, "p_nl", "p_nlt", "nozzle l", R, C, 300), *heat(536, "p_nr", "p_nrt", "nozzle r", BL, C, 300), *heat(620, "p_bed", "p_bedt", "bed", Y, K, 120), *heat(704, "p_ch", None, "chamber", K, C, 70),
    B(82, 268, 346, 96, [T("nozzle, three hours", 13, x=12, y=8), {"type": "graph", "x": 12, "y": 30, "w": 322, "h": 58, "history": "h_noz", "kind": "line", "range": True, "unit": "°"}], fill=C, border=K, border_width=3),
    B(82, 370, 346, 96, [T("bed, three hours", 13, x=12, y=8), {"type": "graph", "x": 12, "y": 30, "w": 322, "h": 58, "history": "h_bed", "kind": "line", "range": True, "unit": "°"}], fill=C, border=K, border_width=3),
    B(434, 268, 230, 198, [T("airflow", 15, x=14, y=10), *meter(14, 42, 202, "part", "p_fan", 0, 100, "%", R), *meter(14, 80, 202, "aux", "p_aux", 0, 100, "%", BL),
        *meter(14, 118, 202, "exhaust", "p_exh", 0, 100, "%", Y), *meter(14, 156, 202, "heat break", "p_hb", 0, 100, "%", K)], fill=C, border=K, border_width=3),
    B(670, 268, 116, 198, [O(-30, 130, 110, K), T("length", 13, C, x=12, y=10), V("p_len", 26, C, x=12, y=26, unit=" m", precision=1), T("weight", 13, C, x=12, y=70), V("p_wt", 26, C, x=12, y=86, unit=" g", precision=0),
        V("p_left", 20, C, x=12, y=152, unit=" h", precision=1), T("left", 11, C, font="regular", x=12, y=176)], fill=R, clip=True)])

# -- climate ---------------------------------------------------------------------------------
data.update(ac="cool", ac_target=22, ac_fan="auto", bedside_lvl=60, headboard_lvl=0, tall_lvl=35, short_lvl=80)
sets("ac_target", "ac", "ac_fan", "bedside_lvl", "headboard_lvl", "tall_lvl", "short_lvl")
def dimmer(i, key, name, hue):
    y = 44 + i * 48
    return [T(name, 14, x=14, y=y), V(key, 14, x=-14, y=y, anchor="top-right", w="content", unit="%", precision=0),
            {"type": "bar", "x": 14, "y": y + 22, "w": 308, "size": 14, "bind": key, "action": key, "color": hue, "track": LN}]
climate = page("climate", [
    B(82, 62, 352, 404, [T("air conditioning", 15, x=14, y=10), quarter(0, 304, 100, Y, "bl"),
        O(86, 40, 180, R, [arc(14, 14, 152, "ac_target", C, "#A8231B", 18, 30, 12, 135, 45), V("ac_target", 60, C, anchor="center", y=-4, w="content", unit="°", precision=0)]),
        {"type": "stepper", "x": 76, "y": 232, "w": 200, "bind": "ac_target", "action": "ac_target", "min": 18, "max": 30, "step": 1, "unit": "°", "size": 44, "style": "title"},
        {"type": "segments", "x": 110, "y": 292, "w": 228, "size": 40, "bind": "ac", "action": "ac", "options": [{"label": "off", "value": "off"}, {"label": "cool", "value": "cool"}, {"label": "heat", "value": "heat"}, {"label": "dry", "value": "dry"}]},
        {"type": "segments", "x": 110, "y": 346, "w": 228, "size": 40, "bind": "ac_fan", "action": "ac_fan", "options": [{"label": "auto", "value": "auto"}, {"label": "low", "value": "low"}, {"label": "med", "value": "medium"}, {"label": "high", "value": "high"}]}],
      fill=C, border=K, border_width=3, clip=True),
    B(440, 62, 346, 240, [T("dimmers", 15, x=14, y=10), T("drag", 11, "#6B655A", font="regular", anchor="top-right", x=-14, y=14, w="content"),
        *dimmer(0, "bedside_lvl", "bedside", Y), *dimmer(1, "headboard_lvl", "headboard", R), *dimmer(2, "tall_lvl", "tall lamp", BL), *dimmer(3, "short_lvl", "short lamp", K)], fill=C, border=K, border_width=3),
    B(440, 308, 346, 158, [T("outside", 15, C, x=14, y=10), O(22, 44, 92, Y, [V("wx", 30, K, anchor="center", w="content", unit="°", precision=0)]),
        arc(132, 44, 92, "wx_hum", C, "#173B77", width=12), V("wx_hum", 22, C, x=132, y=78, w=92, align="center", unit="%", precision=0),
        arc(238, 44, 92, "wx_cloud", R, "#173B77", width=12), V("wx_cloud", 22, C, x=238, y=78, w=92, align="center", unit="%", precision=0),
        T("air", 11, C, font="regular", x=22, y=138, w=92, align="center"), T("humidity", 11, C, font="regular", x=132, y=138, w=92, align="center"), T("cloud", 11, C, font="regular", x=238, y=138, w=92, align="center")], fill=BL)])

# -- habitat -----------------------------------------------------------------------------------
data.update(ada=4.94, tux=4.04, ada_v=3, tux_v=2, lr_waste=63, lr_litter=90, lr_state="docked",
            h_ada=[4.90, 4.92, 4.91, 4.95, 4.93, 4.94, 4.92, 4.96, 4.94, 4.93, 4.95, 4.94], h_tux=[4.10, 4.08, 4.06, 4.05, 4.07, 4.04, 4.05, 4.03, 4.04, 4.05, 4.04, 4.04])
def cat(y0, key, name, visits, hue, ink, shape):
    return [B(82, y0, 190, 198, [shape, T(name, 30, ink, x=14, y=8), V(key, 44, ink, x=12, y=56, precision=2), T("kilograms", 12, ink, font="regular", x=14, y=108),
                T("visits today", 12, ink, font="regular", x=14, y=150), V(visits, 26, ink, anchor="bottom-right", x=-14, y=-10, w="content", precision=0)], fill=hue, clip=True),
            B(278, y0, 262, 198, [T(f"{name}, fourteen days", 13, x=12, y=8), {"type": "graph", "x": 12, "y": 32, "w": 238, "h": 154, "history": "h_" + key, "kind": "line", "range": True, "precision": 2}], fill=C, border=K, border_width=3)]
habitat = page("habitat", [
    *cat(62, "ada", "ada", "ada_v", BL, C, O(120, -40, 120, Y)), *cat(268, "tux", "tux", "tux_v", R, C, quarter(100, 108, 90, K, "br")),
    B(546, 62, 240, 404, [T("litter robot", 15, x=14, y=10), O(50, 40, 140, Y, [arc(10, 10, 120, "lr_waste", K, "#D9A312", width=14), V("lr_waste", 34, anchor="center", y=-4, w="content", unit="%", precision=0)]),
        T("waste drawer", 13, x=0, y=186, w=240, align="center"),
        O(50, 214, 140, BL, [arc(10, 10, 120, "lr_litter", C, "#173B77", width=14), V("lr_litter", 34, C, anchor="center", y=-4, w="content", unit="%", precision=0)]),
        T("litter level", 13, x=0, y=360, w=240, align="center"), V("lr_state", 13, "#6B655A", font="regular", x=0, y=380, w=240, align="center")], fill=C, border=K, border_width=3)])

# -- systems -------------------------------------------------------------------------------------
import random; random.seed(11)
data.update(stars=2841, forks=131, issues=23, prs=4, rel="v0.516.0", watchers=38,
            days=[[max(0, int(random.gauss(4 + (w % 7 == 0) * 5, 3))) for _ in range(7)] for w in range(52)],
            stories=[{"title": "NSA advises immediate transition to post-quantum cryptography", "score": 1193}, {"title": "What to Make of the NSA Advisory", "score": 170},
                     {"title": "Show HN: An e-paper dashboard that draws itself", "score": 412}, {"title": "The unreasonable effectiveness of sixteen greys", "score": 88}],
            batteries=[{"name": "sticky", "pct": 98}, {"name": "e1003", "pct": 41}, {"name": "e1004", "pct": 4}, {"name": "badger", "pct": 77}, {"name": "papermono", "pct": 12}])
def stat(i, label, key, hue, ink):
    return B(82 + i * 118, 62, 112, 96, [T(label, 13, ink, x=12, y=8), V(key, 40, ink, x=10, y=34, precision=0)], fill=hue)
story = B(0, 0, "100%", 36, [O(0, 6, 24, R, [T("", 1, C)]), V("$.score", 12, x=30, y=10, w=44, precision=0), V("$.title", 12, font="semibold", x=78, y=10, w=246, h=15), B(0, 0, "100%", 2, anchor="bottom", fill=K)])
screen = B(0, 0, "100%", 30, [V("$.name", 13, x=0, y=6, w=90), {"type": "bar", "x": 96, "y": 10, "w": 146, "size": 10, "bind": "$.pct", "color": BL, "track": LN}, V("$.pct", 13, anchor="right", w="content", unit="%", precision=0)])
systems = page("systems", [
    stat(0, "stars", "stars", Y, K), stat(1, "forks", "forks", R, C), stat(2, "issues", "issues", BL, C), stat(3, "pulls", "prs", K, C),
    B(554, 62, 232, 96, [T("release", 13, x=12, y=8), V("rel", 30, x=12, y=30), T("watching", 13, x=-12, y=8, anchor="top-right", w="content"), V("watchers", 20, anchor="bottom-right", x=-12, y=-10, w="content", precision=0)], fill=C, border=K, border_width=3),
    B(82, 164, 704, 110, [T("a year of commits", 13, x=12, y=8), {"type": "heatmap", "x": 12, "y": 30, "w": 530, "h": 72, "rows": 7, "gap": 2, "radius": 0, "bind": "days", "color": R, "empty": LN},
        B(556, 0, 148, 110, [O(64, -30, 120, Y), B(0, 56, 70, 54, fill=BL), quarter(70, 56, 54, K, "bl")], clip=True)], fill=C, border=K, border_width=3, clip=True),
    B(82, 280, 352, 186, [T("hacker news", 15, x=14, y=8), {"type": "each", "x": 14, "y": 34, "w": 324, "max": 4, "gap": 0, "bind": "stories", "item": story}], fill=C, border=K, border_width=3),
    B(440, 280, 346, 186, [T("screens", 15, x=14, y=8), O(0, 10, 22, Y, anchor="top-right", x=-14), {"type": "each", "x": 14, "y": 34, "w": 318, "max": 5, "gap": 0, "bind": "batteries", "item": screen}], fill=C, border=K, border_width=3)])

scene = {"scene": 0, "pad": 0, "theme": "light", "dots": False,
         "palette": {"accent": K, "on_accent": C, "text": K, "muted": "#6B655A", "line": LN, "page": C, "card": C, "card_down": "#E2D8C0"},
         "pages": [overview, fabrication, climate, habitat, systems], "data": data, "actions": actions}
json.dump(scene, open("scenes/lcd-bauhaus-console.json", "w"), indent=1, ensure_ascii=False)
print(len(json.dumps(scene)), "bytes")
