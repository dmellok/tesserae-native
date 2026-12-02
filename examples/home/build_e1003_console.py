"""A console for the reTerminal E1003: five pages of instruments on white,
drawn in hairlines, with a black rail of tabs. Weather and the house, a 3D
printer at work, the air and the lights, the cats, and the project's numbers.
Everything is read live: Home Assistant, GitHub's API, Tesserae's widgets."""
import json, math, sys
REPO = sys.argv[1] if len(sys.argv) > 1 else "dmellok/tesserae"
API = f"https://api.github.com/repos/{REPO}"
sources, actions, data = {}, {}, {}
K, W, L, G, D = "#000000", "#FFFFFF", "#DDDDDD", "#AAAAAA", "#555555"

def T(text, size, font="outfit", **m): return {"type": "text", "text": text, "font": font, "font_size": m.pop("font_size", size), **m}
def V(key, size, font="outfit", **m): return {"type": "text", "bind": key, "font": font, "font_size": size, **m}
def I(name, size, **m): return {"type": "icon", "icon": name, "size": size, **m}
def B(x0, y0, w, h, kids=(), **m): return {"type": "box", "x": x0, "y": y0, "w": w, "h": h, "children": list(kids), **m}
def cap(text, **m): return T(text, **{"size": 9, "font": "semibold", "letter_space": 2, **m})
def dim(text, **m): return T(text, **{"size": 9, "font": "regular", "color": D, "letter_space": 1, **m})
def polar(cx, cy, r, deg): a = math.radians(deg); return [round(cx + r * math.cos(a), 1), round(cy + r * math.sin(a), 1)]
def ha(key, entity, dummy, **m): sources[key] = {"ha": entity, **m}; data[key] = dummy; return key
def hist(key, entity, hours, points=48): sources[key] = {"history": entity, "hours": hours, "points": points}; data[key] = []; return key
def J(key, path, field, dummy, every=900, **more):
    sources[key] = {"json": API + path, "every": every, **({"field": field} if field else {}), **more}; data[key] = dummy; return key
def Wd(key, widget, field, dummy, every=600, **more):
    sources[key] = {"widget": widget, "field": field, "every": every, **more}; data[key] = dummy; return key

def panel(x, y, w, h, title, code, kids=()):
    """An instrument's plate: a hairline, a bracket at each corner, its name and its number."""
    c = 7
    corners = [{"type": "line", "width": 2, "color": K, "rounded": False, "points": p} for p in (
        [[0, c], [0, 0], [c, 0]], [[w - c - 1, 0], [w - 1, 0], [w - 1, c]], [[0, h - c - 1], [0, h - 1], [c, h - 1]], [[w - c - 1, h - 1], [w - 1, h - 1], [w - 1, h - c - 1]])]
    return B(x, y, w, h, [*corners, cap(title, x=10, y=7), dim(code, anchor="top-right", x=-10, y=7, w="content"), B(10, 22, w - 20, 1, fill=K), *kids], fill=W, border=L, border_width=1, color=K)
def ticks(cx, cy, r1, r2, n, start=135, sweep=270, every=5):
    return [{"type": "line", "width": 2 if i % every == 0 else 1, "color": K if i % every == 0 else G, "rounded": False,
             "points": [polar(cx, cy, r1 - (2 if i % every == 0 else 0), start + sweep * i / (n - 1)), polar(cx, cy, r2, start + sweep * i / (n - 1))]} for i in range(n)]
def dial(cx, cy, r, key, lo, hi, unit="", precision=0, size=None, label=None, n=28, width=7):
    """A dial of 270 degrees with its figure in the middle."""
    return [*ticks(cx, cy, r + 4, r + 9, n),
            {"type": "arc", "x": cx - r, "y": cy - r, "w": 2 * r, "h": 2 * r, "start": 135, "end": 45, "width": width, "color": K, "track": L, "bind": key, "min": lo, "max": hi},
            V(key, size or int(r * 0.62), x=cx - r, y=cy - int((size or r * 0.62) * 0.62), w=2 * r, align="center", unit=unit, precision=precision),
            *([cap(label, x=cx - r, y=cy + int(r * 0.42), w=2 * r, align="center")] if label else [])]
def ring(cx, cy, r, key, lo=0, hi=100, width=8):
    return {"type": "arc", "x": cx - r, "y": cy - r, "w": 2 * r, "h": 2 * r, "start": 270, "end": 269, "width": width, "color": K, "track": L, "bind": key, "min": lo, "max": hi}
def meter(x, y, w, label, key, lo, hi, unit, precision=0, lw=62, vw=54):
    """A line of a readout: its name, a bar, its figure."""
    return [cap(label, x=x, y=y + 2), {"type": "bar", "x": x + lw, "y": y + 3, "w": w - lw - vw - 4, "size": 7, "bind": key, "min": lo, "max": hi, "color": K, "track": L},
            V(key, 12, x=x + w - vw, y=y - 1, w=vw, align="right", unit=unit, precision=precision)]
def switch(x, y, w, h, key, name, entity, icon, domain="light"):
    ha(key, entity, False)
    actions[key + ".tap"] = {"ha": f"{domain}.toggle", "on": f"{domain}.turn_on", "off": f"{domain}.turn_off", "entity_id": entity}
    return B(x, y, w, h, [I(icon, 22, x=8, y=7), cap(name.upper(), anchor="bottom-left", x=8, y=-18), dim("ON", anchor="bottom-left", x=8, y=-6, when=key, color=W), dim("OFF", anchor="bottom-left", x=8, y=-6, unless=key),
        B(0, 8, 22, 11, [B(2, 0, 7, 7, anchor="left", fill=K, bind=key, on={"move": [11, 0]})], anchor="top-right", x=-8, fill=W, border=K, border_width=1)],
        fill=W, border=K, border_width=1, color=K, bind=key, toggle=True, action=key + ".tap", on={"fill": K, "color": W}, down={"fill": L})
def blind(x, y, w, h, key, name, entity):
    ha(key, entity, "closed")
    actions[key + ".tap"] = {"ha": "cover.toggle", "entity_id": entity}
    o = {"is": "open"}
    return B(x, y, w, h, [I("sun", 18, anchor="left", x=8, when=key, **o), I("moon", 18, anchor="left", x=8, unless=key, **o), cap(name.upper(), anchor="left", x=34, y=-6),
        dim("OPEN", anchor="left", x=34, y=7, when=key, **o), dim("SHUT", anchor="left", x=34, y=7, unless=key, color=W, **o)],
        fill=K, color=W, border=K, border_width=1, bind=key, action=key + ".tap", on={"fill": W, "color": K}, down={"fill": D}, **o)

# -- the frame every page stands in ---------------------------------------------------
TABS = [("overview", "house", "OVERVIEW"), ("printer", "package", "FABRICATION"), ("climate", "snowflake", "CLIMATE"), ("habitat", "heart", "HABITAT"), ("systems", "chart-line", "SYSTEMS")]
def page(pid, kids):
    title = next(t for p, _, t in TABS if p == pid)
    rail = [B(0, 0, 54, "100%", fill=K), B(11, 12, 32, 20, [T("T", 14, anchor="center", w="content")], fill=W, color=K)]
    for i, (p, icon, _) in enumerate(TABS):
        on = p == pid
        rail.append(B(5, 50 + i * 60, 44, 50, [I(icon, 24, anchor="center")], fill=W if on else K, color=K if on else W,
                      **({} if on else {"opens": p, "border": D, "border_width": 1, "down": {"fill": W, "color": K}})))
    bar = [cap(title, x=66, y=10, font_size=12, letter_space=4), dim(f"0{[p for p, _, _ in TABS].index(pid) + 1} / 05", x=66, y=27),
           {**T("", 22, anchor="top-right", x=-10, y=4, w="content"), "time": "24"}, {**dim("", anchor="top-right", x=-76, y=20, w="content"), "time": "date"},
           B(66, 40, 564, 2, fill=K)]
    return {"id": pid, "root": B(0, 0, "100%", "100%", [*rail, *bar, *kids], fill=W)}
X, Y = 66, 50   # the content starts here: 564 wide, 420 high

# -- 1. overview --------------------------------------------------------------------------
WX = {"sunny": ("sun", "SUNNY"), "clear-night": ("moon", "CLEAR"), "partlycloudy": ("cloud-sun", "PARTLY CLOUDY"), "cloudy": ("cloud", "CLOUDY"),
      "rainy": ("cloud-rain", "RAIN"), "pouring": ("cloud-rain", "HEAVY RAIN"), "snowy": ("cloud-snow", "SNOW"), "fog": ("cloud", "FOG"),
      "lightning": ("cloud-lightning", "STORMS"), "lightning-rainy": ("cloud-lightning", "STORMS"), "windy": ("wind", "WINDY")}
WE = "weather.forecast_home"
ha("wx", WE, 14, attribute="temperature"); ha("wx_cond", WE, "partlycloudy"); ha("wx_hum", WE, 60, attribute="humidity"); ha("wx_wind", WE, 12, attribute="wind_speed")
ha("wx_pres", WE, 1008, attribute="pressure"); ha("wx_uv", WE, 2, attribute="uv_index"); ha("wx_dew", WE, 10, attribute="dew_point"); ha("wx_cloud", WE, 40, attribute="cloud_coverage")
PR = "sensor.office_x2d_"
ha("p_prog", PR + "print_progress", 0); ha("p_left", PR + "remaining_time", 0); ha("p_noz", PR + "nozzle_temperature", 0); ha("p_bed", PR + "bed_temperature", 0)
LIGHTS = [("bedside", "Bedside", "light.bedroom_bedside", "moon"), ("headboard", "Headboard", "light.bedroom_headboard", "lightbulb-filament"),
          ("tall", "Tall lamp", "light.living_room_tall_lamp", "lightbulb"), ("short", "Short lamp", "light.living_room_short_lamp", "lightbulb"),
          ("bar_l", "Bar left", "light.office_light_bar_left", "lightning"), ("bar_r", "Bar right", "light.office_light_bar_right", "lightning")]
actions["all_off"] = {"ha": "light.turn_off", "entity_id": [l[2] for l in LIGHTS]}
overview = page("overview", [
    panel(X, Y, 300, 206, "ATMOSPHERE", "WX-01", [
        *dial(84, 114, 52, "wx", -5, 40, unit="°", size=34),
        *[I(icon, 18, x=75, y=152, when="wx_cond", **{"is": c}) for c, (icon, _) in WX.items()],
        *[cap(word, x=24, y=184, w=120, align="center", when="wx_cond", **{"is": c}) for c, (_, word) in WX.items()],
        *meter(160, 40, 130, "HUMID", "wx_hum", 0, 100, "%", lw=44, vw=38), *meter(160, 66, 130, "WIND", "wx_wind", 0, 60, "", lw=44, vw=38),
        *meter(160, 92, 130, "CLOUD", "wx_cloud", 0, 100, "%", lw=44, vw=38), *meter(160, 118, 130, "UV", "wx_uv", 0, 11, "", 1, lw=44, vw=38),
        *meter(160, 144, 130, "DEW", "wx_dew", -5, 30, "°", 1, lw=44, vw=38),
        cap("PRESSURE", x=162, y=176), V("wx_pres", 12, x=226, y=173, w=64, align="right", unit=" hPa", precision=0)]),
    panel(X + 310, Y, 254, 206, "FABRICATION", "X2D", [
        ring(72, 114, 50, "p_prog"), V("p_prog", 30, x=22, y=96, w=100, align="center", unit="%", precision=0), cap("COMPLETE", x=22, y=132, w=100, align="center"),
        cap("REMAINING", x=140, y=42), V("p_left", 22, x=140, y=54, unit=" h", precision=1),
        cap("NOZZLE", x=140, y=92), V("p_noz", 22, x=140, y=104, unit="°", precision=0),
        cap("BED", x=140, y=142), V("p_bed", 22, x=140, y=154, unit="°", precision=0),
        V("p_status", 10, font="semibold", anchor="top-right", x=-12, y=182, w=100, align="right"),
        B(12, 180, 110, 16, [dim("OPEN PAGE 02", anchor="center", w="content", color=W)], fill=K, opens="printer", down={"fill": D})]),
    panel(X, Y + 216, 374, 204, "LIGHTING", "LX-06", [switch(12 + (i % 3) * 118, 34 + (i // 3) * 82, 112, 76, *l) for i, l in enumerate(LIGHTS)]),
    panel(X + 384, Y + 216, 180, 204, "ENVELOPE", "BL-03", [
        blind(12, 34, 156, 36, "bed_blind", "Bedroom", "cover.bedroom_blind"), blind(12, 76, 156, 36, "lounge_blind", "Lounge", "cover.lounge_blind"),
        blind(12, 118, 156, 36, "office_blind", "Office", "cover.office_blind"),
        B(12, 162, 156, 30, [I("power", 16, anchor="left", x=10), cap("ALL LIGHTS OFF", anchor="left", x=34)], fill=W, border=K, border_width=2, action="all_off", down={"fill": K, "color": W})])])

# -- 2. the printer -----------------------------------------------------------------------
for k, e in (("p_nl", "left_nozzle_temperature"), ("p_nlt", "left_nozzle_target_temperature"), ("p_nr", "right_nozzle_temperature"), ("p_nrt", "right_nozzle_target_temperature"),
             ("p_bedt", "bed_target_temperature"), ("p_ch", "chamber_temperature"), ("p_fan", "part_fan_speed"), ("p_aux", "left_aux_fan_speed"), ("p_exh", "exhaust_fan_speed"),
             ("p_hb", "heatbreak_fan_speed"), ("p_len", "print_length"), ("p_wt", "print_weight"), ("p_amsh", "ams_2_humidity"), ("p_amst", "ams_2_temperature"), ("p_use", "total_usage")):
    ha(k, PR + e, 0)
ha("p_status", PR + "print_status", "idle"); ha("p_task", PR + "task_name", ""); ha("p_layer", PR + "current_layer", 0); ha("p_layers", PR + "total_layer_count", 0)
sources["p_cover"] = {"picture": {"ha": "image.office_x2d_cover_image"}}; data["p_cover"] = ""
def thermal(x, y, key, target, name, hi):
    return [*dial(x, y, 24, key, 0, hi, unit="°", size=15, n=13, width=4, ), cap(name, x=x - 46, y=y + 32, w=92, align="center"),
            *([cap("SET", x=x - 40, y=y + 44, w=36, align="right", color=D), V(target, 10, x=x + 2, y=y + 42, w=40, unit="°", precision=0)] if target else [])]
printer = page("printer", [
    panel(X, Y, 180, 206, "JOB", "X2D-01", [ring(90, 92, 50, "p_prog", width=9), V("p_prog", 32, x=30, y=72, w=120, align="center", unit="%", precision=0), cap("COMPLETE", x=30, y=110, w=120, align="center"),
        cap("LAYER", x=12, y=156), V("p_layer", 12, x=60, y=153, w=50, align="right", precision=0), dim("/", x=114, y=156), V("p_layers", 12, x=122, y=153, w=46, precision=0),
        cap("LEFT", x=12, y=176), V("p_left", 12, x=60, y=173, w=108, align="right", unit=" h", precision=1),
        cap("STATE", x=12, y=192, color=D), V("p_status", 10, font="semibold", x=60, y=190, w=108, align="right")]),
    panel(X + 190, Y, 160, 206, "ON THE PLATE", "X2D-07", [
        B(17, 30, 126, 126, [{"type": "image", "bind": "p_cover", "frame": False, "x": 0, "y": 0, "w": 126, "h": 126}], fill=L, border=K, border_width=1, clip=True),
        V("p_task", 10, font="semibold", x=12, y=162, w=136, h=38)]),
    panel(X + 360, Y, 204, 206, "THERMALS", "X2D-02", [*thermal(56, 62, "p_nl", "p_nlt", "NOZZLE L", 300), *thermal(148, 62, "p_nr", "p_nrt", "NOZZLE R", 300),
        *thermal(56, 148, "p_bed", "p_bedt", "BED", 120), *thermal(148, 148, "p_ch", None, "CHAMBER", 70)]),
    panel(X, Y + 216, 276, 100, "NOZZLE · 3 H", "X2D-03", [{"type": "graph", "x": 12, "y": 30, "w": 252, "h": 60, "history": hist("h_noz", PR + "nozzle_temperature", 3), "kind": "line", "range": True, "unit": "°"}]),
    panel(X, Y + 320, 276, 100, "BED · 3 H", "X2D-04", [{"type": "graph", "x": 12, "y": 30, "w": 252, "h": 60, "history": hist("h_bed", PR + "bed_temperature", 3), "kind": "line", "range": True, "unit": "°"}]),
    panel(X + 286, Y + 216, 278, 124, "AIRFLOW", "X2D-05", [*meter(12, 34, 254, "PART", "p_fan", 0, 100, "%"), *meter(12, 56, 254, "AUX", "p_aux", 0, 100, "%"),
        *meter(12, 78, 254, "EXHAUST", "p_exh", 0, 100, "%"), *meter(12, 100, 254, "BREAK", "p_hb", 0, 100, "%")]),
    panel(X + 286, Y + 344, 278, 76, "MATERIAL", "X2D-06", [cap("LENGTH", x=12, y=30), V("p_len", 16, x=12, y=42, unit=" m", precision=1), cap("WEIGHT", x=82, y=30), V("p_wt", 16, x=82, y=42, unit=" g", precision=0),
        cap("AMS", x=146, y=30), V("p_amst", 16, x=146, y=42, unit="°", precision=0, w="content"), cap("RH", x=196, y=30), V("p_amsh", 16, x=196, y=42, unit="%", precision=0, w="content"),
        cap("HOURS", x=236, y=30), V("p_use", 16, x=236, y=42, precision=0, w="content")])])

# -- 3. climate and light -------------------------------------------------------------------
AC = "climate.living_room_ac"
ha("ac", AC, "off"); ha("ac_target", AC, 22, attribute="temperature"); ha("ac_fan", AC, "auto", attribute="fan_mode")
actions.update({"ac.set": {"ha": "climate.set_temperature", "entity_id": AC, "value_key": "temperature"}, "ac.mode": {"ha": "climate.set_hvac_mode", "entity_id": AC, "value_key": "hvac_mode"},
                "ac.fan": {"ha": "climate.set_fan_mode", "entity_id": AC, "value_key": "fan_mode"}})
def dimmer(i, key, name, entity):
    lvl = ha(key + "_lvl", entity, 0, attribute="brightness", percent_of=255)
    actions[key + ".lvl"] = {"ha": "light.turn_on", "entity_id": entity, "value_key": "brightness_pct"}
    y = 34 + i * 44
    return [cap(name.upper(), x=12, y=y), V(lvl, 11, x=250, y=y - 2, w=60, align="right", unit="%", precision=0),
            {"type": "bar", "x": 12, "y": y + 16, "w": 298, "size": 14, "bind": lvl, "action": key + ".lvl", "color": K, "track": L}]
climate = page("climate", [
    panel(X, Y, 232, 420, "AIR CONDITIONING", "AC-01", [
        *dial(116, 122, 70, "ac_target", 18, 30, unit="°", size=44, n=25, width=9), cap("SETPOINT", x=46, y=154, w=140, align="center"),
        {"type": "stepper", "x": 26, "y": 206, "w": 180, "bind": "ac_target", "action": "ac.set", "min": 18, "max": 30, "step": 1, "unit": "°", "size": 44, "style": "title"},
        cap("MODE", x=12, y=270), {"type": "segments", "x": 12, "y": 284, "w": 208, "size": 38, "bind": "ac", "action": "ac.mode",
            "options": [{"label": "Off", "value": "off"}, {"label": "Cool", "value": "cool"}, {"label": "Heat", "value": "heat"}, {"label": "Dry", "value": "dry"}]},
        cap("FAN", x=12, y=340), {"type": "segments", "x": 12, "y": 354, "w": 208, "size": 38, "bind": "ac_fan", "action": "ac.fan",
            "options": [{"label": "Auto", "value": "auto"}, {"label": "Low", "value": "low"}, {"label": "Med", "value": "medium"}, {"label": "High", "value": "high"}]}]),
    panel(X + 242, Y, 322, 220, "DIMMERS · DRAG", "LX-07", [el for i, (k, n, e, _) in enumerate(LIGHTS[:4]) for el in dimmer(i, k, n, e)]),
    panel(X + 242, Y + 230, 322, 190, "OUTSIDE", "WX-02", [
        *dial(64, 100, 40, "wx", -5, 40, unit="°", size=24, n=19, width=6), cap("AIR", x=24, y=148, w=80, align="center"),
        ring(160, 100, 36, "wx_hum", width=7), V("wx_hum", 20, x=124, y=88, w=72, align="center", unit="%", precision=0), cap("HUMIDITY", x=120, y=148, w=80, align="center"),
        ring(256, 100, 36, "wx_cloud", width=7), V("wx_cloud", 20, x=220, y=88, w=72, align="center", unit="%", precision=0), cap("CLOUD", x=216, y=148, w=80, align="center"),
        cap("WIND", x=12, y=170), V("wx_wind", 11, x=46, y=167, unit=" km/h", precision=0, w="content"), cap("PRESSURE", x=180, y=170), V("wx_pres", 11, x=244, y=167, w=66, align="right", unit=" hPa", precision=0)])])

# -- 4. the cats ----------------------------------------------------------------------------
LR = "sensor.hall_litter_robot_4_"
ha("ada", "sensor.ada_weight", 4.9); ha("tux", "sensor.tux_weight", 4.0); ha("ada_v", "sensor.ada_visits_today", 0); ha("tux_v", "sensor.tux_visits_today", 0)
ha("lr_waste", LR + "waste_drawer", 0); ha("lr_litter", LR + "litter_level", 0); ha("lr_state", "vacuum.hall_litter_robot_4_litter_box", "docked")
def cat(y, key, name, visits, code):
    return panel(X, y, 374, 205, name, code, [V(key, 38, x=12, y=32, unit=" kg", precision=2), cap("VISITS TODAY", x=12, y=92), V(visits, 22, x=12, y=104, precision=0),
        B(12, 140, 110, 1, fill=L), dim("WEIGHT · 14 DAYS", x=12, y=148),
        {"type": "graph", "x": 176, "y": 34, "w": 186, "h": 156, "history": hist("h_" + key, f"sensor.{key}_weight", 336, 56), "kind": "line", "range": True, "unit": "", "precision": 2}])
habitat = page("habitat", [cat(Y, "ada", "ADA", "ada_v", "CAT-01"), cat(Y + 215, "tux", "TUX", "tux_v", "CAT-02"),
    panel(X + 384, Y, 180, 420, "LITTER ROBOT", "LR-04", [
        *dial(90, 104, 50, "lr_waste", 0, 100, unit="%", size=30, n=21), cap("WASTE DRAWER", x=20, y=164, w=140, align="center"),
        B(12, 190, 156, 1, fill=L),
        *dial(90, 276, 50, "lr_litter", 0, 100, unit="%", size=30, n=21), cap("LITTER LEVEL", x=20, y=336, w=140, align="center"),
        B(12, 364, 156, 1, fill=L), cap("STATE", x=12, y=376), V("lr_state", 14, x=12, y=390, w=156)])])

# -- 5. the project's numbers -------------------------------------------------------------------
def stat(i, label, key):
    return B(12 + i * 86, 32, 80, 54, [cap(label, x=0, y=0), V(key, 30, x=0, y=14, precision=0)])
story = B(0, 0, "100%", 30, [V("$.score", 13, x=0, y=6, w=38, align="right", precision=0), V("$.title", 12, font="semibold", x=48, y=7, w=250, h=16), B(0, 0, "100%", 1, anchor="bottom", fill=L)],
          put="picked", **{"from": "$"}, opens="story", down={"fill": K, "color": W})
screen = B(0, 0, "100%", 24, [cap("", x=0, y=6), V("$.name", 11, font="semibold", x=0, y=4, w=84, h=15), {"type": "bar", "x": 90, "y": 8, "w": 74, "size": 7, "bind": "$.pct", "color": K, "track": L},
           V("$.pct", 11, anchor="right", x=0, w="content", unit="%", precision=0)])
systems = page("systems", [
    panel(X, Y, 564, 196, REPO.upper(), "GH-01", [stat(0, "STARS", J("stars", "", "stargazers_count", 0)), stat(1, "FORKS", J("forks", "", "forks_count", 0)),
        stat(2, "ISSUES", J("issues", "/issues?state=open&per_page=100", "", 0, count=True)), stat(3, "PULLS", J("prs", "/pulls?state=open&per_page=100", "", 0, count=True)),
        cap("RELEASE", x=372, y=32), V(J("rel", "/releases/latest", "tag_name", "v0.0.0", every=1800), 22, x=372, y=46), cap("WATCHING", x=480, y=32), V(J("watchers", "", "subscribers_count", 0), 22, x=480, y=46, precision=0),
        dim("COMMITS · DAY BY DAY · ONE YEAR", x=12, y=96),
        {"type": "heatmap", "x": 12, "y": 110, "w": 540, "h": 76, "rows": 7, "gap": 2, "radius": 0, "color": K, "empty": L, "bind": J("days", "/stats/commit_activity", "[].days", [[0, 1, 2, 0, 3, 1, 0]] * 52, every=3600)}]),
    panel(X, Y + 206, 326, 214, "HACKER NEWS · TAP", "HN-10", [{"type": "each", "x": 12, "y": 28, "w": 302, "max": 6, "gap": 0, "item": story,
        "bind": Wd("stories", "news_hacker_news", "stories", [{"title": "…", "by": "", "score": 0, "comments": 0, "url": ""}] * 6, rows={"title": "title", "by": "by", "score": "score", "comments": "comments", "url": "url"})}]),
    panel(X + 336, Y + 206, 228, 214, "SCREENS", "PWR-08", [{"type": "each", "x": 12, "y": 30, "w": 204, "max": 7, "gap": 1, "item": screen,
        "bind": Wd("batteries", "device_battery", "devices", [{"name": "…", "pct": 0}] * 6, rows={"name": "name", "pct": "pct"})}])])
story_page = {"id": "story", "detail": True, "title": "Story", "pad": 20, "root": B(0, 0, "100%", "100%", [
    V("picked.title", 34, x=0, y=10, w=600), B(0, 150, 600, 2, fill=K), V("picked.score", 54, x=0, y=166, precision=0, w="content"), cap("POINTS", x=2, y=232),
    V("picked.comments", 54, x=200, y=166, precision=0, w="content"), cap("COMMENTS", x=202, y=232), V("picked.by", 20, x=400, y=186, prefix="by ", w=200),
    B(0, 262, 600, 2, fill=K), V("picked.url", 14, font="regular", x=0, y=276, w=600)], fill=W)}

scene = {"scene": 0, "pad": 0, "theme": "light", "wake_every": 60, "dots": False, "glass": "quick",
         "palette": {"accent": K, "on_accent": W, "text": K, "muted": D, "line": L, "page": W, "card": W, "card_down": L},
         "pages": [overview, printer, climate, habitat, systems, story_page], "data": data, "sources": sources, "actions": actions}
json.dump(scene, open("home-e1003-console.json", "w"), indent=1, ensure_ascii=False)
print(len(json.dumps(scene)), "bytes,", len(sources), "sources,", len(actions), "actions")
