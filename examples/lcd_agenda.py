"""A day's events as tiles, one drawn for each item of a list; a tap on one
opens a page about it. One detail page serves them all."""
import json
ink, mute, page, card, line = "#1F2430", "#7C8496", "#F3F1EC", "#FFFFFF", "#E4E0D8"
def T(text, size, color, font="semibold", **m): return {"type": "text", "text": text, "font": font, "font_size": size, "color": color, **m}
def V(key, size, color, font="semibold", **m): return {"type": "text", "bind": key, "font": font, "font_size": size, "color": color, **m}
def B(x0, y0, w, h, **m): return {"type": "box", "x": x0, "y": y0, "w": w, "h": h, **m}
events = [
 {"title": "Stand-up", "start": "09:30", "end": "09:45", "span": "15 min", "where": "Video call", "calendar": "Work", "color": "#5B7CFA", "notes": "Sprint 14, day three. Bring the numbers from the weekend test.", "people": ["Alex", "Sam", "Robin"]},
 {"title": "Dentist", "start": "11:15", "end": "12:00", "span": "45 min", "where": "Harbour Dental, 12 Quay St", "calendar": "Personal", "color": "#F2784B", "notes": "Check-up and clean. Leave by 10:50, parking is behind the building.", "people": ["Dr Okafor"]},
 {"title": "Lunch with Priya", "start": "13:00", "end": "14:00", "span": "1 hour", "where": "The Lantern", "calendar": "Personal", "color": "#3BAF7A", "notes": "Her treat this time. Ask about the Lisbon trip.", "people": ["Priya"]},
 {"title": "Design review", "start": "15:30", "end": "16:30", "span": "1 hour", "where": "Room 4", "calendar": "Work", "color": "#5B7CFA", "notes": "Native screens: the editor, and the pages people have built so far.", "people": ["Alex", "Mina", "Jo", "Sam"]},
]
tile = B(0, 0, "100%", 86, radius=18, fill=card, shadow="#000000", shadow_y=4, shadow_blur=14, shadow_opa=8, down={"fill": "#F7F5F0", "move": [0, 1]}, put="picked", **{"from": "$"}, opens="event", children=[
    B(0, 0, 8, "100%", fill="@$.color"), {**V("$.start", 22, ink, font="outfit"), "x": 26, "y": 16}, {**V("$.end", 13, mute, font="regular"), "x": 27, "y": 48},
    B(96, 16, 1, 54, fill=line), {**V("$.title", 20, ink), "x": 114, "y": 16}, {"type": "icon", "icon": "map-pin", "size": 15, "color": mute, "x": 114, "y": 50}, {**V("$.where", 14, mute, font="regular"), "x": 134, "y": 48},
    {"type": "icon", "icon": "caret-right", "size": 18, "color": mute, "anchor": "right", "x": -18}])
agenda = B(0, 0, "100%", "100%", fill=page, children=[
    {**T("THURSDAY", 12, mute, letter_space=4), "x": 32, "y": 30}, {**T("3", 120, ink, font="outfit"), "x": 28, "y": 40}, {**T("December", 26, ink, font="outfit"), "x": 32, "y": 176},
    B(32, 226, 150, 1, fill=line), {**V("count", 40, "#5B7CFA", font="outfit"), "x": 32, "y": 244}, {**T("things today", 14, mute, font="regular"), "x": 32, "y": 292},
    {**T("Next in 40 minutes", 14, ink), "x": 32, "y": 420}, {**T("Tap one to open it", 12, mute, font="regular"), "x": 32, "y": 440},
    {"type": "each", "bind": "events", "max": 4, "gap": 14, "x": 230, "y": 34, "w": 540, "item": tile,
     "empty": {**T("Nothing on today", 20, mute), "w": "100%"}}])
person = B(0, 0, 124, 40, radius=20, fill=page, children=[
    B(6, 0, 28, 28, anchor="left", radius="full", fill="@picked.color"), {**V("$", 14, ink), "anchor": "left", "x": 44}])
event = B(0, 0, "100%", "100%", children=[
    B(0, 8, "100%", 330, radius=22, fill=card, shadow="#000000", shadow_y=4, shadow_blur=14, shadow_opa=8, clip=True, children=[
        B(0, 0, "100%", 10, fill="@picked.color"),
        {**V("picked.start", 64, ink, font="outfit"), "x": 30, "y": 30}, {**V("picked.end", 20, mute, font="regular", prefix="until "), "x": 34, "y": 106},
        B(0, 40, 104, 34, anchor="top-right", x=-28, radius=17, fill="@picked.color", children=[{**V("picked.calendar", 13, "#FFFFFF", align="center"), "anchor": "center"}]),
        {**V("picked.span", 14, mute, font="regular"), "anchor": "top-right", "x": -32, "y": 86, "w": "content"},
        B(30, 150, 696, 1, fill=line),
        {"type": "icon", "icon": "map-pin", "size": 22, "color": "@picked.color", "x": 30, "y": 168}, {**V("picked.where", 20, ink), "x": 62, "y": 166},
        {**V("picked.notes", 16, mute, font="regular"), "x": 30, "y": 206, "w": 690},
        {"type": "each", "bind": "picked.people", "layout": "row", "max": 5, "gap": 10, "x": 30, "y": 270, "h": 40, "item": person}])])
json.dump({"scene": 0, "pad": 0, "theme": "light",
    "palette": {"page": page, "card": card, "card_down": "#F7F5F0", "text": ink, "muted": mute, "line": line, "accent": "#5B7CFA", "on_accent": "#FFFFFF"},
    "pages": [{"id": "agenda", "root": agenda}, {"id": "event", "detail": True, "title": "Event", "title_bind": "picked.title", "pad": 22, "root": event}],
    "data": {"events": events, "count": len(events)}}, open("scenes/lcd-agenda.json", "w"), indent=1, ensure_ascii=False)
print("ok")
