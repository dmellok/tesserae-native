"""A ship's-computer console for a colour LCD, after the look of 1980s and 90s
television science fiction: black glass, elbowed frames, rounded bars and
pill keys in orange, peach, lilac and blue, condensed capitals. An homage in
its own words: no show's names, marks or insignia. Weather and the house from
Home Assistant, three pages, every key live."""
import json
K = "#000000"
OR, PE, LI, BL, PB, RD, TN, WH = "#FF9900", "#FFCC99", "#CC99CC", "#9999FF", "#99CCFF", "#CC6666", "#FFCC66", "#FFFFFF"
SA, VI = "#FF9966", "#664466"   # salmon, and a dim violet
import random; random.seed(47)
sources, actions, data = {}, {}, {}
def T(text, size, color=OR, **m): return {"type": "text", "text": text, "font": "condensed", "font_size": size, "color": color, **m}
def V(key, size, color=OR, **m): return {"type": "text", "bind": key, "font": "condensed", "font_size": size, "color": color, **m}
def B(x0, y0, w, h, kids=(), **m): return {"type": "box", "x": x0, "y": y0, "w": w, "h": h, "children": list(kids), **m}
def ha(key, entity, dummy, **m): sources[key] = {"ha": entity, **m}; data[key] = dummy; return key

def elbow(x0, y0, w, h, bar_w, bar_h, color, corner="tl", R=44, r=22):
    """A frame's corner: a broad upright that turns into a narrow bar, rounded outside and in."""
    if corner == "tl":
        return B(x0, y0, w, h, [B(0, 0, w + R, h + R, radius=R, fill=color), B(bar_w, bar_h, w, h, radius=r, fill=K)], clip=True)
    return B(x0, y0, w, h, [B(0, -R, w + R, h + R, radius=R, fill=color), B(bar_w, -r, w, h - bar_h + r, radius=r, fill=K)], clip=True)
def bar(x0, y0, w, h, color, code=None, **m):
    return B(x0, y0, w, h, [T(code, 13, K, anchor="bottom-right", x=-6, y=-2, w="content")] if code else [], fill=color, **m)
def pill(x0, y0, w, h, color, text, size=17, **m):
    return B(x0, y0, w, h, [T(text, size, None, anchor="right", x=-14, w="content")], **{"radius": "full", "fill": color, "color": K, "down": {"fill": WH}, **m})
def cap_l(x0, y0, h, color): return B(x0, y0, h, h, [B(h // 2, 0, h, h, fill=K)], radius="full", fill=color, clip=True)   # a bar's rounded end
def cascade(x0, y0, cols=8, rows=4):
    """Figures in ranks, as such a console is never without: most are the screen's own dressing, the first of each rank a live value.
    The ranks dim one after another, as if read down, and a figure here and there flickers by itself."""
    live = ["wx", "wx_hum", "wx_wind", "wx_pres"]
    out = []
    for r in range(rows):
        hue = [PB, OR, LI, SA][r]
        kids = [V(live[r], 11, WH, x=0, y=0, w=34, align="right", precision=0)]
        for c in range(1, cols):
            n = random.choice([random.randint(10, 99), random.randint(100, 9999), random.randint(10000, 99999)])
            flick = {"blink": {"period": random.choice([900, 1300, 1700]), "on": random.choice([600, 800]), "delay": random.randint(0, 900), "low": 15}} if random.random() < 0.3 else {}
            kids.append(T(str(n), 11, hue if (r + c) % 3 else VI, x=c * 38, y=0, w=34, align="right", **flick))
        out.append(B(x0, y0 + r * 12, cols * 38, 13, kids, blink={"period": 3200, "on": 2600, "delay": r * 400, "low": 30}))
    return out
def chase(n, i, period=1800, low=35):
    """One of n in a row lit after another: all but one are bright at a time."""
    return {"blink": {"period": period, "on": period - period // n, "delay": i * period // n, "low": low}}
def readout(x0, y0, label, key, unit="", precision=0, color=PB, w=150):
    return [B(x0, y0, 10, 32, radius="full", fill=color), T(label, 12, color, x=x0 + 18, y=y0 - 2, letter_space=1), V(key, 20, WH, x=x0 + 18, y=y0 + 9, unit=unit, precision=precision, w=w - 18)]

PAGES = [("weather", "ATMOSPHERICS", "01-4470", OR), ("lights", "ILLUMINATION", "02-1138", LI), ("climate", "ENVIRONMENT", "03-2265", BL)]
SW, TOP = 118, 124   # the sidebar's width, the upper frame's height
WE = "weather.forecast_home"
ha("wx", WE, 14, attribute="temperature"); ha("wx_cond", WE, "partlycloudy"); ha("wx_hum", WE, 60, attribute="humidity"); ha("wx_wind", WE, 12, attribute="wind_speed")
ha("wx_pres", WE, 1008, attribute="pressure"); ha("wx_uv", WE, 2, attribute="uv_index"); ha("wx_dew", WE, 10, attribute="dew_point"); ha("wx_cloud", WE, 40, attribute="cloud_coverage")
ha("wx_bear", WE, 355, attribute="wind_bearing")
sources["wx_fc"] = {"forecast": WE}
data["wx_fc"] = [{"day": "Thu", "condition": "sunny", "high": 24}, {"day": "Fri", "condition": "partlycloudy", "high": 22}, {"day": "Sat", "condition": "rainy", "high": 18}, {"day": "Sun", "condition": "cloudy", "high": 19}, {"day": "Mon", "condition": "sunny", "high": 23}]

def frame(pid, kids):
    title, code, hue = next((t, c, h) for p, t, c, h in PAGES if p == pid)
    upper = [elbow(0, 0, 250, TOP, SW, 24, PE, "bl"), bar(0, 0, SW, 36, PE, "47-0091"), B(0, 36, SW, 4, fill=K),
             bar(256, TOP - 24, 150, 24, OR), bar(412, TOP - 24, 60, 24, LI, blink={"period": 2200, "on": 1500, "low": 40}), bar(478, TOP - 24, 220, 24, PB), bar(704, TOP - 24, 58, 24, OR), cap_l(752, TOP - 24, 24, OR) if False else B(768, TOP - 24, 32, 24, radius=12, fill=WH), B(768, TOP - 24, 32, 24, radius=12, fill=RD, blink={"period": 1000, "on": 700}),
             T(title, 44, hue, anchor="top-right", x=-14, y=-6, w="content"), *cascade(478, 44),
             {**T("", 30, WH, x=136, y=2), "time": "24"}, {**T("", 13, PE, x=138, y=40, letter_space=1), "time": "date"},
             *readout(136, 60, "EXT TEMP", "wx", "°", 0, OR, 86), *readout(226, 60, "HUMID", "wx_hum", "%", 0, LI, 80), *readout(310, 60, "WIND", "wx_wind", "", 0, BL, 76), *readout(390, 60, "BARO", "wx_pres", "", 0, PB, 90)]
    lower = [elbow(0, TOP + 8, 250, 110, SW, 24, hue, "tl"), bar(256, TOP + 8, 300, 24, hue), bar(562, TOP + 8, 40, 24, TN, blink={"period": 1400, "on": 900, "delay": 300, "low": 25}), bar(608, TOP + 8, 120, 24, LI), B(734, TOP + 8, 66, 24, radius=12, fill=PB)]
    y = TOP + 8 + 64
    for i, (p, t, c, h) in enumerate(PAGES):
        on = p == pid
        # The frame's own segments are square, as they are on such a console: it is the keys within a page that are rounded.
        lower.append(B(0, y + i * 62 - 4, SW, 4, fill=K))
        lower.append(B(0, y + i * 62, SW, 58, [T(t, 15, K, anchor="bottom-right", x=-6, y=-18, w="content"), T(c, 12, K, anchor="bottom-right", x=-6, y=-3, w="content")],
                       fill=WH if on else h, **({} if on else {"opens": p, "down": {"fill": WH}})))
    lower.append(B(0, y + 3 * 62 - 4, SW, 4, fill=K))
    lower.append(bar(0, y + 3 * 62, SW, 480 - (y + 3 * 62), RD, "99-0001"))
    return {"id": pid, "root": B(0, 0, "100%", "100%", [*upper, *lower, *kids], fill=K)}
CX, CY = 136, 172   # where a page's own content starts: 664 wide, 308 high

# -- 1. the weather ------------------------------------------------------------------------
WORDS = {"sunny": "CLEAR SKY", "clear-night": "CLEAR NIGHT", "partlycloudy": "BROKEN CLOUD", "cloudy": "OVERCAST", "rainy": "PRECIPITATION", "pouring": "HEAVY PRECIPITATION",
         "snowy": "SNOW", "fog": "FOG", "lightning": "ELECTRICAL STORM", "lightning-rainy": "ELECTRICAL STORM", "windy": "HIGH WIND"}
def gauge(x0, y0, label, key, lo, hi, unit, color, precision=0):
    return [T(label, 14, color, x=x0, y=y0, letter_space=1), V(key, 14, WH, x=x0 + 250, y=y0, w=60, align="right", unit=unit, precision=precision),
            B(x0 + 78, y0 + 4, 8, 12, radius=4, fill=color), {"type": "bar", "x": x0 + 90, "y": y0 + 4, "w": 154, "size": 12, "bind": key, "min": lo, "max": hi, "color": color, "track": "#332211"}]
day = B(0, 0, 64, 118, [B(0, 0, 64, 22, [{**V("$.day", 14, K, anchor="right", x=-8, w="content")}], radius=11, fill=PB),
    {**V("$.high", 40, WH, x=0, y=26, w=64, align="center", unit="°", precision=0)}, B(8, 78, 48, 4, fill=OR), V("$.condition", 11, PE, x=0, y=88, w=64, align="center", h=14)])
weather = frame("weather", [
    V("wx", 120, WH, x=CX, y=CY - 18, unit="°", precision=0, w=230), T("EXTERNAL", 16, OR, x=CX + 4, y=CY + 124, letter_space=2),
    *[T(word, 22, PE, x=CX + 4, y=CY + 142, when="wx_cond", **{"is": c}) for c, word in WORDS.items()],
    T("SWEEP", 12, PB, x=CX + 4, y=CY + 178, letter_space=2), B(CX + 56, CY + 180, 172, 10, [B(0, 0, 172, 10, fill="#223344"),
        B(0, 0, 36, 10, fill=PB, drift={"x": 136, "period": 2600}), B(0, 0, 8, 10, fill=WH, drift={"x": 164, "period": 2600})], radius=5, clip=True),
    *[B(CX + 4 + k * 38, CY + 204, 32, 12, radius=6, fill=[OR, LI, PB, TN, SA, BL][k], **chase(6, k, 2400)) for k in range(6)],
    pill(CX, CY + 262, 150, 34, OR, "SENSOR SWEEP", action="sweep"), pill(CX + 158, CY + 262, 70, 34, LI, "LOG", action="log"),
    *gauge(CX + 250, CY + 8, "HUMIDITY", "wx_hum", 0, 100, "%", LI), *gauge(CX + 250, CY + 34, "WIND KPH", "wx_wind", 0, 80, "", BL), *gauge(CX + 250, CY + 60, "CLOUD", "wx_cloud", 0, 100, "%", PB),
    *gauge(CX + 250, CY + 86, "UV INDEX", "wx_uv", 0, 11, "", TN, 1), *gauge(CX + 250, CY + 112, "DEW POINT", "wx_dew", -10, 30, "°", OR, 1),
    B(CX + 250, CY + 146, 414, 2, fill="#553300"),
    T("FIVE DAY PROJECTION", 14, OR, x=CX + 250, y=CY + 154, letter_space=2),
    {"type": "each", "bind": "wx_fc", "layout": "row", "max": 5, "gap": 12, "x": CX + 250, "y": CY + 178, "h": 118, "item": day},
    B(CX + 636, CY + 8, 28, 124, [B(0, 0, 28, 30, fill=OR, **chase(3, 0, 2100)), B(0, 34, 28, 50, fill=LI, **chase(3, 1, 2100)), B(0, 88, 28, 36, fill=PB, **chase(3, 2, 2100))], radius=14, clip=True, fill=K)])
actions.update({"sweep": {"set": "sweep"}, "log": {"set": "log"}})

# -- 2. the lights and the blinds -----------------------------------------------------------
LIGHTS = [("bedside", "BEDSIDE", "light.bedroom_bedside", "L-01"), ("headboard", "HEADBOARD", "light.bedroom_headboard", "L-02"), ("tall", "TALL LAMP", "light.living_room_tall_lamp", "L-03"),
          ("short", "SHORT LAMP", "light.living_room_short_lamp", "L-04"), ("bar_l", "BAR PORT", "light.office_light_bar_left", "L-05"), ("bar_r", "BAR STARBOARD", "light.office_light_bar_right", "L-06")]
def lamp(i, key, name, entity, code):
    ha(key, entity, i % 2 == 0)
    lvl = ha(key + "_lvl", entity, 60 if i % 2 == 0 else 0, attribute="brightness", percent_of=255)
    actions[key + ".tap"] = {"ha": "light.toggle", "on": "light.turn_on", "off": "light.turn_off", "entity_id": entity}
    actions[key + ".lvl"] = {"ha": "light.turn_on", "entity_id": entity, "value_key": "brightness_pct"}
    x, y = CX + (i % 2) * 336, CY + 4 + (i // 2) * 70
    return [B(x, y, 200, 40, [
                B(0, 0, 56, 40, [T("ON", 16, K, anchor="center", w="content", when=key), T("OFF", 16, K, anchor="center", w="content", unless=key)], fill=VI, bind=key, on={"fill": LI},
                  blink={"period": 2000, "on": 1500, "low": 55, "bind": key}),
                B(60, 0, 140, 40, [T(name, 17, K, anchor="right", x=-16, y=-6, w="content"), T(code, 11, K, anchor="right", x=-16, y=10, w="content")], fill="#664411", bind=key, on={"fill": OR})],
              radius="full", clip=True, fill=K, bind=key, toggle=True, action=key + ".tap", down={"fill_opa": 60}),
            {"type": "bar", "x": x + 210, "y": y + 6, "w": 108, "size": 12, "bind": lvl, "action": key + ".lvl", "color": PB, "track": "#223344"},
            V(lvl, 13, PB, x=x + 210, y=y + 22, w=108, unit=" PERCENT", precision=0)]
def blind(i, key, name, entity):
    ha(key, entity, "open" if i == 0 else "closed")
    actions[key + ".tap"] = {"ha": "cover.toggle", "entity_id": entity}
    o = {"is": "open"}
    return B(CX + i * 166, CY + 230, 158, 34, [T(name, 16, None, anchor="right", x=-14, w="content"), T("OPEN", 12, None, anchor="left", x=14, w="content", when=key, **o), T("SHUT", 12, None, anchor="left", x=14, w="content", unless=key, **o)],
             radius="full", fill="#334466", color=K, bind=key, action=key + ".tap", on={"fill": PB}, down={"fill": WH}, **o)
actions["all_off"] = {"ha": "light.turn_off", "entity_id": [l[2] for l in LIGHTS]}
lights = frame("lights", [*[el for i, l in enumerate(LIGHTS) for el in lamp(i, *l)],
    B(CX, CY + 214, 664, 2, fill="#442244"), T("VIEWPORTS", 14, LI, x=CX, y=CY + 198 - 4, letter_space=2) if False else T("VIEWPORT SHUTTERS", 13, LI, anchor="top-right", x=-4, y=CY + 196, w="content", letter_space=2),
    blind(0, "bed_blind", "BEDROOM", "cover.bedroom_blind"), blind(1, "lounge_blind", "LOUNGE", "cover.lounge_blind"), blind(2, "office_blind", "OFFICE", "cover.office_blind"),
    pill(CX + 498, CY + 230, 166, 34, RD, "ALL LIGHTS OFF", action="all_off"),
    B(CX, CY + 274, 664, 30, [B(0, 0, 90, 30, radius=15, fill=OR, **chase(5, 0, 2500)), B(96, 0, 200, 30, fill=LI, **chase(5, 1, 2500)), B(302, 0, 60, 30, fill=TN, **chase(5, 2, 2500)),
        B(368, 0, 180, 30, fill=PB, **chase(5, 3, 2500)), B(554, 0, 110, 30, radius=15, fill=PE, **chase(5, 4, 2500))])])

# -- 3. the air -------------------------------------------------------------------------------
AC = "climate.living_room_ac"
ha("ac", AC, "cool"); ha("ac_target", AC, 22, attribute="temperature"); ha("ac_fan", AC, "auto", attribute="fan_mode")
actions.update({"ac.set": {"ha": "climate.set_temperature", "entity_id": AC, "value_key": "temperature"}, "ac.mode": {"ha": "climate.set_hvac_mode", "entity_id": AC, "value_key": "hvac_mode"},
                "ac.fan": {"ha": "climate.set_fan_mode", "entity_id": AC, "value_key": "fan_mode"}})
def choice(x0, y0, w, key, action, value, label, hue, dark):
    return B(x0, y0, w, 36, [T(label, 16, None, anchor="right", x=-14, w="content")], radius="full", fill=dark, color=K, bind=key, action=action, value=value, on={"fill": hue}, down={"fill": WH}, **{"is": value})
def degree(i, n):
    return B(CX + 236 + (i % 5) * 86, CY + 26 + (i // 5) * 36, 80, 30, [T(str(n), 20, None, anchor="right", x=-14, w="content")], radius="full", fill="#553300", color=K, bind="ac_target", action="ac.set", value=n,
             on={"fill": OR}, down={"fill": WH}, **{"is": n})
climate = frame("climate", [
    V("ac_target", 120, WH, x=CX, y=CY - 18, unit="°", precision=0, w=230), T("SETPOINT", 16, BL, x=CX + 4, y=CY + 124, letter_space=2),
    T("COOLING ENGAGED", 22, PB, x=CX + 4, y=CY + 142, when="ac", blink={"period": 1600, "on": 1100, "low": 35}, **{"is": "cool"}), T("HEATING ENGAGED", 22, OR, x=CX + 4, y=CY + 142, when="ac", blink={"period": 1600, "on": 1100, "low": 35}, **{"is": "heat"}),
    T("DEHUMIDIFYING", 22, LI, x=CX + 4, y=CY + 142, when="ac", **{"is": "dry"}), T("STANDING BY", 22, PE, x=CX + 4, y=CY + 142, when="ac", **{"is": "off"}),
    T("SELECT TEMPERATURE", 14, OR, x=CX + 236, y=CY + 4, letter_space=2), *[degree(i, n) for i, n in enumerate(range(18, 28))],
    T("MODE", 14, BL, x=CX + 236, y=CY + 104, letter_space=2),
    *[choice(CX + 236 + i * 108, CY + 124, 100, "ac", "ac.mode", v, l, h, d) for i, (v, l, h, d) in enumerate([("off", "STANDBY", PE, "#554433"), ("cool", "COOL", PB, "#334455"), ("heat", "HEAT", OR, "#553300"), ("dry", "DRY", LI, "#443344")])],
    T("CIRCULATION", 14, LI, x=CX + 236, y=CY + 172, letter_space=2),
    *[choice(CX + 236 + i * 108, CY + 192, 100, "ac_fan", "ac.fan", v, l, LI, "#443344") for i, (v, l) in enumerate([("auto", "AUTO"), ("low", "LOW"), ("medium", "MEDIUM"), ("high", "HIGH")])],
    *gauge(CX + 236, CY + 246, "EXTERNAL", "wx", -5, 40, "°", OR), *gauge(CX + 236, CY + 272, "HUMIDITY", "wx_hum", 0, 100, "%", LI),
    pill(CX, CY + 262, 228, 34, RD, "ALL SYSTEMS STANDBY", action="ac.mode", value="off")])

scene = {"scene": 0, "pad": 0, "theme": "dark", "dots": False,
         "palette": {"accent": OR, "on_accent": K, "text": WH, "muted": PE, "line": "#332211", "page": K, "card": K, "card_down": "#221100"},
         "pages": [weather, lights, climate], "data": data, "sources": sources, "actions": actions}
json.dump(scene, open("scenes/lcd-starship.json", "w"), indent=1, ensure_ascii=False)
print(len(json.dumps(scene)), "bytes,", len(sources), "sources,", len(actions), "actions")
