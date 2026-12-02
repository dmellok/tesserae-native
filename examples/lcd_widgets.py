"""Three lit-screen pages whose every figure, list and graph is a value read
from one of Tesserae's widgets. Each key names its source (the widget and the
path into its data) and carries a dummy value, so a page can be drawn with no
server. The paths are illustrative: probe a widget for its real ones."""
import json
BG, CARD, EDGE, INK, MUT, DIM = "#0C0F1D", "#151A2E", "#232A47", "#F4F6FB", "#8C93AD", "#5A6183"
SKY, SUN, MINT, ROSE, VIO, CORAL = "#6FB1FF", "#FFC857", "#44E0A5", "#FF6B81", "#A990FF", "#FF7A59"
def T(text, x0, y0, size, color=INK, font="semibold", **m):
    n = {"type": "text", "text": text, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m)
    return {k: v for k, v in n.items() if v is not None}
def B(x0, y0, w, h, **m):
    n = {"type": "box", "x": x0, "y": y0, "w": w, "h": h}; n.update(m); return n
def I(name, size, **m): return {"type": "icon", "icon": name, "size": size, **m}
def cap(text, x0, y0, color=MUT, **m): return T(text, x0, y0, 11, color, letter_space=3, **m)
def card(x, y, w, h, kids, **m): return B(x, y, w, h, radius=26, fill=CARD, border=EDGE, border_width=1, children=kids, **m)

class Page:
    def __init__(self): self.sources, self.data, self.actions = {}, {}, {}
    def W(self, key, widget, field, dummy, **more):
        self.sources[key] = {"widget": widget, "field": field, **more}; self.data[key] = dummy; return key
    def V(self, key, x0, y0, size, color=INK, font="outfit", **m):
        n = {"type": "text", "bind": key, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m); return n
    def save(self, name, kids, accent, glow):
        root = B(0, 0, "100%", "100%", fill=BG, clip=True, children=[
            B(-180, -220, 520, 520, radius="full", fill=glow, fill_opa=9), B(520, 260, 520, 520, radius="full", fill=glow, fill_opa=6), *kids])
        palette = {"accent": accent, "text": INK, "muted": MUT, "line": EDGE, "page": BG, "card": CARD, "card_down": "#1C2238", "on_accent": "#0B1220"}
        json.dump({"scene": 0, "pad": 0, "theme": "dark", "palette": palette, "pages": [{"id": name, "root": root}],
                   "data": self.data, "sources": self.sources, "actions": self.actions}, open(f"scenes/lcd-widgets-{name}.json", "w"), indent=1, ensure_ascii=False)
        return len(self.sources), len({s["widget"] for s in self.sources.values()})

# ---- 1. morning -------------------------------------------------------------------------
p = Page(); wx = "weather_forecast"
hours = p.W("wx_hours", wx, "hourly[].temp", [12, 12, 13, 15, 17, 19, 21, 22, 22, 20, 18, 16])
chips = [B(22 + i * 80, 0, 72, 50, anchor="bottom-left", y=-16, radius=14, fill="#0E2466", fill_opa=42, children=[
    p.V(p.W(f"wx_d{i}", wx, f"days[{i}].name", n), 0, -11, 11, "#C9D8FF", font="regular", anchor="center"),
    p.V(p.W(f"wx_h{i}", wx, f"days[{i}].high", h), 0, 9, 17, INK, anchor="center", unit="°")]) for i, (n, h) in enumerate([("Tue", 22), ("Wed", 24), ("Thu", 19), ("Fri", 17), ("Sat", 21)])]
def event(i, colour, when, title, where):
    return B(18, 46 + i * 62, 268, 54, children=[
        p.V(p.W(f"ev_t{i}", "calendar_day", f"events[{i}].start", when), 0, 2, 17, colour), B(64, 4, 3, 46, radius=2, fill=colour),
        p.V(p.W(f"ev_n{i}", "calendar_day", f"events[{i}].title", title), 80, 0, 16, INK, font="semibold"),
        p.V(p.W(f"ev_w{i}", "calendar_day", f"events[{i}].location", where), 80, 24, 13, MUT, font="regular")])
def later(i, when, where):
    return B(250, 26 + (i - 1) * 40, 172, 34, radius=12, fill="#1C2238", children=[
        p.V(p.W(f"tr_t{i}", "gtfs", f"departures[{i}].time", when), 12, 0, 15, INK, anchor="left"),
        p.V(p.W(f"tr_h{i}", "gtfs", f"departures[{i}].headsign", where), 66, 0, 13, MUT, font="regular", anchor="left")])
n1 = p.save("morning", [
    cap("TUESDAY 15 SEPTEMBER", 24, 18), T("Good morning", 24, 34, 30, INK, font="outfit"), p.V(p.W("now", "clock_word", "time", "07:42"), 0, 12, 46, INK, anchor="top-right", x=-24),
    B(20, 84, 440, 236, radius=30, fill="#3458D4", clip=True, shadow="#3458D4", shadow_blur=34, shadow_y=12, shadow_opa=38, children=[
        B(296, -74, 220, 220, radius="full", fill=SUN), B(250, 96, 300, 150, radius=75, fill="#5E7FE8"), B(-70, 150, 300, 160, radius=80, fill="#4A6CDF"),
        cap("WEATHER", 24, 20, "#C9D8FF"), p.V(p.W("wx_temp", wx, "current.temp", 18), 20, 30, 84, INK, unit="°"),
        p.V(p.W("wx_text", wx, "current.summary", "Partly cloudy"), 24, 126, 18, INK, font="semibold"),
        cap("NEXT 12 HOURS", 238, 104, "#C9D8FF"), {"type": "graph", "x": 236, "y": 122, "w": 182, "h": 40, "history": hours}, *chips]),
    card(476, 84, 304, 236, [cap("TODAY", 18, 18), T("3 events", 0, 16, 12, DIM, font="regular", anchor="top-right", x=-18),
        event(0, SKY, "09:30", "Design review", "Studio · 45 min"), event(1, SUN, "12:15", "Lunch with Sam", "Kitchen Table"), event(2, VIO, "17:00", "Pick up parcel", "Post office")]),
    card(20, 336, 440, 124, [B(18, 0, 52, 52, anchor="left", radius=18, fill=MINT, fill_opa=16, color=MINT, children=[I("train", 28, anchor="center")]),
        cap("NEXT TRAIN", 86, 22), p.V(p.W("tr_t", "gtfs", "departures[0].time", "08:42"), 84, 38, 40, INK),
        p.V(p.W("tr_h", "gtfs", "departures[0].headsign", "Central"), 86, 88, 15, MUT, font="regular"),
        B(150, 90, 78, 22, radius=11, fill=MINT, fill_opa=16, children=[p.V(p.W("tr_s", "gtfs", "departures[0].status", "on time"), 0, 0, 12, MINT, font="semibold", anchor="center")]),
        later(1, "08:51", "Harbour"), later(2, "09:03", "Airport")]),
    card(476, 336, 304, 124, [cap("HEADLINES", 18, 16), I("chat-circle", 16, anchor="top-right", x=-18, y=14, color=DIM),
        p.V(p.W("news0", "news_rss", "items[0].title", "Tram line 4 extension opens Saturday"), 18, 38, 15, INK, font="semibold", w=268),
        p.V(p.W("news1", "news_rss", "items[1].title", "Council approves riverside cycle path"), 18, 80, 14, MUT, font="regular", w=268)])], "#FFFFFF", "#3458D4")

# ---- 2. household -----------------------------------------------------------------------
p = Page(); en = "ha_energy"
def todo(i, text, done):
    key = p.W(f"td{i}", "todo", f"items[{i}].done", done); p.actions[key] = {"set": key}
    name = p.W(f"tdn{i}", "todo", f"items[{i}].title", text)
    return B(14, 50 + i * 60, 272, 52, radius=16, fill="#1C2238", bind=key, toggle=True, action=key, on={"fill": "#16312B"}, down={"move": [0, 2]}, children=[
        B(14, 0, 26, 26, anchor="left", radius=13, border=DIM, border_width=2, unless=key),
        B(14, 0, 26, 26, anchor="left", radius=13, fill=MINT, color="#0B1220", when=key, children=[I("check", 16, anchor="center")]),
        p.V(name, 54, 0, 16, INK, font="semibold", anchor="left", unless=key), p.V(name, 54, 0, 16, DIM, font="regular", anchor="left", when=key)])
def figure(x, glyph, colour, label, key, unit):
    return B(x, 20, 146, 86, children=[B(0, 0, 34, 34, radius=12, fill=colour, fill_opa=16, color=colour, children=[I(glyph, 18, anchor="center")]),
        T(label, 44, 8, 13, MUT, font="regular"), p.V(key, 0, 42, 32, INK, unit=unit, precision=1)])
def screen(i, name, pct, colour):
    k = p.W(f"bat{i}", "device_battery", f"devices[{i}].percent", pct)
    return B(18 + i * 104, 42, 96, 84, radius=18, fill="#1C2238", children=[
        p.V(p.W(f"batn{i}", "device_battery", f"devices[{i}].name", name), 12, 10, 12, MUT, font="regular"), p.V(k, 12, 26, 26, INK, unit="%"),
        {"type": "bar", "x": 12, "y": 66, "w": 72, "bind": k, "size": 6, "color": colour, "track": EDGE}])
n2 = p.save("household", [
    cap("AT HOME", 24, 18), T("Household", 24, 34, 30, INK, font="outfit"), p.V(p.W("now", "clock_word", "time", "07:42"), 0, 12, 46, INK, anchor="top-right", x=-24),
    card(20, 84, 300, 376, [cap("TO DO", 18, 18), p.V(p.W("td_left", "todo", "open_count", 4), 0, 12, 20, MINT, anchor="top-right", x=-52), T("left", 0, 18, 12, DIM, font="regular", anchor="top-right", x=-18),
        todo(0, "Put the bins out", False), todo(1, "Water the plants", False), todo(2, "Call Robin", False), todo(3, "Order filament", True), todo(4, "Book the dentist", False)]),
    card(336, 84, 444, 216, [
        {"type": "arc", "x": 20, "y": 22, "w": 104, "h": 104, "start": 270, "end": 269, "width": 12, "color": MINT, "track": EDGE, "bind": p.W("e_self", en, "today.self_sufficiency", 68), "rounded": True},
        p.V("e_self", 72, 56, 26, INK, anchor="top", x=-150, unit="%"), cap("SELF-POWERED", 20, 136, MINT),
        figure(148, "sun", SUN, "Solar now", p.W("e_solar", en, "solar.now_kw", 2.4), " kW"), figure(296, "plug", SKY, "From grid", p.W("e_grid", en, "grid.now_kw", 0.3), " kW"),
        cap("TODAY, BY THE HOUR", 148, 118), p.V(p.W("e_used", en, "today.used_kwh", 11.8), 0, 110, 15, INK, font="semibold", anchor="top-right", x=-20, unit=" kWh", precision=1),
        {"type": "graph", "x": 148, "y": 138, "w": 276, "h": 58, "history": p.W("e_hours", en, "today.hourly[].kwh", [0.2, 0.2, 0.2, 0.3, 0.9, 1.1, 0.7, 0.6, 1.4, 1.2, 0.8, 0.9]), "kind": "bars"}]),
    card(336, 316, 444, 144, [cap("SCREENS", 18, 16), T("4 on battery", 0, 14, 12, DIM, font="regular", anchor="top-right", x=-18),
        screen(0, "Sticky", 82, MINT), screen(1, "Bedside", 64, MINT), screen(2, "Badger", 31, SUN), screen(3, "PaperMono", 12, ROSE)])], MINT, MINT)

# ---- 3. reading -------------------------------------------------------------------------
p = Page(); hn = "news_hacker_news"
def also(i, rank, title, score):
    return B(18, 46 + (i - 1) * 106, 208, 96, children=[T(rank, 0, 0, 30, CORAL, font="outfit"),
        p.V(p.W(f"hn_t{i}", hn, f"stories[{i}].title", title), 46, 2, 15, INK, font="semibold", w=162),
        p.V(p.W(f"hn_s{i}", hn, f"stories[{i}].score", score), 46, 66, 12, MUT, font="regular", unit=" points"), *([B(0, 96, 208, 1, fill=EDGE)] if i < 3 else [])])
n3 = p.save("reading", [
    cap("FROM THE FRONT PAGE", 24, 18), T("Reading", 24, 34, 30, INK, font="outfit"), p.V(p.W("now", "clock_word", "time", "07:42"), 0, 12, 46, INK, anchor="top-right", x=-24),
    B(20, 84, 500, 240, radius=30, fill="#1C1A33", border="#2E2A52", border_width=1, clip=True, children=[
        T("01", 0, 0, 150, "#24213F", font="outfit", anchor="bottom-right", x=-14, y=30), B(24, 24, 112, 24, radius=12, fill=CORAL, children=[T("HACKER NEWS", 0, 0, 10, "#1B0E0A", anchor="center", letter_space=2)]),
        p.V(p.W("hn_top", hn, "stories[0].title", "Show HN: a wall panel that draws its own page"), 24, 64, 34, INK, w=430),
        B(24, 0, 116, 34, anchor="bottom-left", y=-22, radius=17, fill=CORAL, fill_opa=16, children=[I("star", 18, anchor="left", x=12, color=CORAL), p.V(p.W("hn_score", hn, "stories[0].score", 304), 38, 0, 15, CORAL, anchor="left", font="semibold", unit=" points")]),
        B(150, 0, 136, 34, anchor="bottom-left", y=-22, radius=17, fill="#2A2850", children=[I("chat-circle", 18, anchor="left", x=12, color=MUT), p.V(p.W("hn_c", hn, "stories[0].comments", 70), 38, 0, 15, INK, anchor="left", font="semibold", unit=" comments")])]),
    card(536, 84, 244, 376, [cap("ALSO", 18, 18), also(1, "02", "TinyGo 0.45.0 is out, with a smaller runtime", 231), also(2, "03", "Don't trust people who talk like this", 111), also(3, "04", "An open-weights model that is fast and cheap", 1599)]),
    card(20, 340, 500, 120, [B(0, 0, 150, "100%", radius=26, fill=VIO, fill_opa=12), p.V(p.W("otd_year", "news_wikipedia_otd", "items[0].year", 1916), 22, 24, 50, VIO), cap("ON THIS DAY", 24, 86, VIO),
        p.V(p.W("otd_date", "news_wikipedia_otd", "date", "15 September"), 172, 18, 13, MUT, font="regular"),
        p.V(p.W("otd_text", "news_wikipedia_otd", "items[0].text", "Tanks are used in battle for the first time, at the Somme."), 172, 42, 18, INK, font="semibold", w=306)])], CORAL, CORAL)
print("values, widgets:", n1, n2, n3)
