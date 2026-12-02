"""Three lit-screen pages whose every figure, list and graph is a value read
from one of Tesserae's widgets. Each key names its source (the widget and the
path into its data) and carries a dummy value, so the page can be drawn with
no server. The paths are illustrative: probe a widget for its real ones."""
import json
BG, CARD, CARD2, INK, MUT, LINE = "#0F1115", "#181B22", "#1F232C", "#F2F4F8", "#8E95A5", "#2A2F3A"
SKY, SUN, MINT, ROSE, VIO = "#5AA9FF", "#FFC24B", "#3DDC97", "#FF6B81", "#A78BFA"
sources, data = {}, {}
def W(key, widget, field, dummy, **more):
    sources[key] = {"widget": widget, "field": field, **more}; data[key] = dummy; return key
def T(text, x0, y0, size, color=INK, font="semibold", **m):
    n = {"type": "text", "text": text, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m)
    return {k: v for k, v in n.items() if v is not None}
def V(key, x0, y0, size, color=INK, font="outfit", **m):
    n = {"type": "text", "bind": key, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m); return n
def B(x0, y0, w, h, **m):
    n = {"type": "box", "x": x0, "y": y0, "w": w, "h": h}; n.update(m); return n
def I(name, size, **m): return {"type": "icon", "icon": name, "size": size, **m}
def card(x, y, w, h, kids, **m): return B(x, y, w, h, radius=22, fill=CARD, children=kids, **m)
def badge(x, y, glyph, colour, size=40): return B(x, y, size, size, radius=size // 3, fill=colour, fill_opa=18, color=colour, children=[I(glyph, size // 2 + 2, anchor="center")])
def source_tag(x0, y0, word, **m): return B(x0, y0, len(word) * 7 + 24, 20, radius=10, fill=LINE, children=[T(word, 0, 0, 10, MUT, anchor="center", letter_space=1)], **m)
def head(title, clock):
    return [T(title, 20, 14, 26, INK, font="outfit"), V(clock, 0, 14, 26, INK, anchor="top-right", x=-20)]
def lst(x, y, w, h, key, label, glyph, rows, **m):
    return {"type": "list", "x": x, "y": y, "w": w, "h": h, "label": label, "icon": glyph, "bind": key, "max": rows, **m}

# ---- 1. the morning: weather, calendar, transit, news ---------------------------------
wx = "weather_forecast"
hours = W("wx_hours", wx, "hourly[].temp", [12, 12, 13, 15, 17, 19, 21, 22, 22, 20, 18, 16])
days = [("Tue", 22), ("Wed", 24), ("Thu", 19), ("Fri", 17), ("Sat", 21)]
day_chips = []
for i, (name, high) in enumerate(days):
    day_chips.append(B(18 + i * 68, 178, 60, 54, radius=14, fill=CARD2, children=[
        V(W(f"wx_d{i}", wx, f"days[{i}].name", name), 0, -11, 12, MUT, font="regular", anchor="center"),
        V(W(f"wx_h{i}", wx, f"days[{i}].high", high), 0, 9, 17, INK, anchor="center", unit="°")]))
morning = B(0, 0, "100%", "100%", fill=BG, children=[
    *head("Tuesday 15 September", W("now", "clock_word", "time", "07:42")),
    card(16, 58, 372, 252, [badge(18, 16, "cloud-sun", SUN, 46),
        V(W("wx_temp", wx, "current.temp", 18), 78, 6, 58, INK, unit="°"), V(W("wx_text", wx, "current.summary", "Partly cloudy"), 80, 70, 15, MUT, font="regular"),
        source_tag(0, 16, "WEATHER", anchor="top-right", x=-16),
        {"type": "graph", "x": 18, "y": 100, "w": 336, "h": 66, "history": hours, "range": True, "unit": "°"}, *day_chips], ),
    lst(16, 326, 372, 126, W("news", "news_rss", "items", [{"text": "Tram line 4 extension opens Saturday", "detail": "2 h"}, {"text": "Council approves riverside cycle path", "detail": "5 h"}],
        rows={"text": "title", "detail": "age"}), "Headlines", "chat-circle", 2),
    lst(404, 58, 380, 204, W("agenda", "calendar_day", "events", [{"text": "Design review", "detail": "09:30"}, {"text": "Lunch with Sam", "detail": "12:15"}, {"text": "Pick up parcel", "detail": "17:00"}, {"text": "Robin's birthday", "detail": "tomorrow"}],
        rows={"text": "title", "detail": "start"}), "Today", "calendar", 3),
    lst(404, 278, 380, 174, W("trains", "gtfs", "departures", [{"text": "Central", "detail": "08:42 · on time"}, {"text": "Harbour", "detail": "08:51 · on time"}, {"text": "Airport", "detail": "09:03 · +6 min"}],
        rows={"text": "headsign", "detail": "when"}), "Riverside station", "train", 3)])

# ---- 2. the household: to-dos, energy, batteries ----------------------------------------
en = "ha_energy"
def figure(x, label, key, unit, colour):
    return B(x, 16, 138, 70, children=[T(label, 0, 0, 12, MUT, font="regular"), V(key, 0, 18, 28, colour, unit=unit, precision=1)])
bats = [("Sticky", 82, MINT), ("Bedside", 64, MINT), ("Badger", 31, SUN), ("PaperMono", 12, ROSE)]
bat_rows = []
for i, (name, pct, colour) in enumerate(bats):
    y = 46 + i * 30
    k = W(f"bat{i}", "device_battery", f"devices[{i}].percent", pct)
    bat_rows += [V(W(f"batn{i}", "device_battery", f"devices[{i}].name", name), 18, y, 15, INK, font="regular"),
                 {"type": "bar", "x": 150, "y": y + 6, "w": 220, "bind": k, "size": 8, "color": colour, "track": LINE},
                 V(k, 0, y, 15, INK, anchor="top-right", x=-18, unit="%")]
household = B(0, 0, "100%", "100%", fill=BG, children=[
    *head("Household", "now"),
    {**lst(16, 58, 300, 394, W("todo", "todo", "items", [{"text": "Put the bins out", "id": "1", "done": False}, {"text": "Water the plants", "id": "2", "done": False},
        {"text": "Call Robin", "id": "3", "done": False}, {"text": "Order filament", "id": "4", "done": True}, {"text": "Book the dentist", "id": "5", "done": False}]),
        "To do", "list-checks", 6), "action": "todo.tick"},
    card(332, 58, 452, 206, [badge(18, 16, "lightning", SKY), T("Energy today", 70, 16, 17, INK), source_tag(0, 18, "HA ENERGY", anchor="top-right", x=-16),
        B(18, 62, 420, 70, children=[figure(0, "Solar now", W("e_solar", en, "solar.now_kw", 2.4), " kW", SUN), figure(146, "Grid", W("e_grid", en, "grid.now_kw", -0.6), " kW", MINT),
                                     figure(292, "Used today", W("e_used", en, "today.used_kwh", 11.8), " kWh", INK)]),
        {"type": "graph", "x": 18, "y": 132, "w": 416, "h": 58, "history": W("e_hours", en, "today.hourly[].kwh", [0.2, 0.2, 0.2, 0.3, 0.9, 1.1, 0.7, 0.6, 1.4, 1.2, 0.8, 0.9]), "kind": "bars", "base": True}]),
    card(332, 280, 452, 172, [badge(18, 10, "battery-medium", MINT, 32), T("Screens", 60, 14, 17, INK), source_tag(0, 16, "DEVICE BATTERY", anchor="top-right", x=-16), *bat_rows])])

# ---- 3. the news wall --------------------------------------------------------------------
hn = "news_hacker_news"
wall = B(0, 0, "100%", "100%", fill=BG, children=[
    *head("Reading", "now"),
    B(16, 58, 480, 228, radius=22, fill="#1A2238", children=[source_tag(20, 18, "HACKER NEWS"),
        V(W("hn_top", hn, "stories[0].title", "Show HN: a wall panel that draws its own page"), 20, 50, 30, INK, w=440, font="outfit"),
        B(20, 0, 120, 34, anchor="bottom-left", y=-20, radius=17, fill=SKY, fill_opa=18, children=[I("star", 18, anchor="left", x=12, color=SKY), V(W("hn_score", hn, "stories[0].score", 304), 38, 0, 16, SKY, anchor="left"), T("points", 78, 0, 13, SKY, font="regular", anchor="left")]),
        B(152, 0, 150, 34, anchor="bottom-left", y=-20, radius=17, fill=LINE, children=[I("chat-circle", 18, anchor="left", x=12, color=MUT), V(W("hn_comments", hn, "stories[0].comments", 70), 38, 0, 16, INK, anchor="left"), T("comments", 68, 0, 13, MUT, font="regular", anchor="left")])]),
    lst(16, 302, 480, 150, W("hn_more", hn, "stories", [{"text": "TinyGo 0.45.0", "detail": "231"}, {"text": "Don't trust people who talk like this", "detail": "111"}, {"text": "An open-weights model that is fast and cheap", "detail": "1599"}],
        rows={"text": "title", "detail": "score"}), "Also on the front page", "list-checks", 2),
    card(512, 58, 272, 228, [badge(18, 16, "clock", VIO), T("On this day", 70, 14, 17, INK), V(W("otd_date", "news_wikipedia_otd", "date", "15 September"), 70, 36, 13, MUT, font="regular"),
        V(W("otd_year", "news_wikipedia_otd", "items[0].year", 1916), 18, 72, 46, VIO),
        V(W("otd_text", "news_wikipedia_otd", "items[0].text", "Tanks are used in battle for the first time, at the Somme."), 18, 130, 15, INK, w=236, font="regular")]),
    card(512, 302, 272, 150, [badge(18, 16, "wifi-high", MINT), T("Tesserae", 70, 14, 17, INK), source_tag(70, 40, "TESSERAE STATUS"),
        V(W("st_devices", "tesserae_status", "devices.online", 14), 18, 78, 40, MINT), T("screens online", 70, 96, 14, MUT, font="regular"),
        V(W("st_version", "tesserae_status", "version", "0.515.0"), 0, 96, 14, MUT, font="regular", anchor="top-right", x=-18)])])
scene = {"scene": 0, "pad": 0, "theme": "dark",
         "palette": {"accent": SKY, "text": INK, "muted": MUT, "line": LINE, "page": BG, "card": CARD, "card_down": CARD2, "on_accent": "#0B1220"},
         "pages": [{"id": "morning", "title": "Morning", "root": morning}, {"id": "household", "title": "Household", "root": household}, {"id": "reading", "title": "Reading", "root": wall}],
         "data": data, "sources": sources, "actions": {"todo.tick": {"set": "todo"}}}
json.dump(scene, open("scenes/lcd-widgets.json", "w"), indent=1, ensure_ascii=False)
print(len(sources), "values from", len({s["widget"] for s in sources.values()}), "widgets;", len(json.dumps(scene)), "bytes")
