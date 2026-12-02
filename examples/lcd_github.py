"""A repository's figures as tiles, read live from GitHub's public API.
Usage: python3 examples/lcd_github.py owner/repo"""
import json, sys
REPO = sys.argv[1] if len(sys.argv) > 1 else "dmellok/tesserae"
API = f"https://api.github.com/repos/{REPO}"
PAGE, CARD, INK, MUTED, FAINT, SOFT = "#F2F0EB", "#FFFFFF", "#1C1D22", "#7B7F8C", "#E6E3DC", "#F6F4EF"
HUES = {"star": ("#F2A900", "#FFF0C2"), "fork": ("#2F7CF6", "#DCE9FF"), "issue": ("#E5484D", "#FFE0E1"), "pr": ("#8A68F5", "#E8E0FF"), "ok": ("#1FAE6B", "#D8F2E4")}
sources, data = {}, {}
def J(key, path, field, dummy, every=900, **more):
    sources[key] = {"json": API + path, "field": field, "every": every, **more}
    if not field: del sources[key]["field"]
    data[key] = dummy; return key
def T(text, x0, y0, size, color=INK, font="semibold", **m):
    n = {"type": "text", "text": text, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m)
    return {k: v for k, v in n.items() if v is not None}
def V(key, x0, y0, size, color=INK, font="outfit", **m):
    n = {"type": "text", "bind": key, "x": x0, "y": y0, "font": font, "font_size": size, "color": color}; n.update(m); return n
def B(x0, y0, w, h, **m):
    n = {"type": "box", "x": x0, "y": y0, "w": w, "h": h}; n.update(m); return n
def I(name, size, **m): return {"type": "icon", "icon": name, "size": size, **m}
SH = dict(shadow="#8C8572", shadow_blur=22, shadow_y=6, shadow_opa=14)
def card(x, y, w, h, kids, **m): return B(x, y, w, h, radius=22, fill=CARD, children=kids, **SH, **m)
def stat(x, hue, glyph, label, key):
    strong, pale = HUES[hue]
    return card(x, 66, 186, 108, [B(14, 14, 40, 40, radius=13, fill=pale, color=strong, children=[I(glyph, 22, anchor="center")]),
        T(label, 64, 24, 14, MUTED, font="regular"), V(key, 14, 58, 38, INK, precision=0)])
root = B(0, 0, "100%", "100%", fill=PAGE, children=[
    B(16, 12, 40, 40, radius=13, fill=INK, color="#FFFFFF", children=[I("star", 22, anchor="center")]),
    V(J("name", "", "full_name", REPO), 68, 14, 28, INK),
    B(0, 14, 150, 36, anchor="top-right", x=-16, radius=18, fill=CARD, children=[B(0, 0, 8, 8, anchor="left", x=16, radius=4, fill="#1FAE6B"), T("GitHub · live", 32, 0, 14, INK, anchor="left")]),
    stat(16, "star", "star", "Stars", J("stars", "", "stargazers_count", 0)),
    stat(210, "fork", "users", "Forks", J("forks", "", "forks_count", 0)),
    stat(404, "issue", "warning", "Open issues", J("issues", "/issues?state=open&per_page=100", "", 0, count=True)),
    stat(598, "pr", "list-checks", "Open PRs", J("prs", "/pulls?state=open&per_page=100", "", 0, count=True)),
    card(16, 190, 768, 134, [T("Commits, day by day, over the last year", 20, 12, 14, MUTED, font="regular"),
        B(0, 12, 160, 18, anchor="top-right", x=-20, children=[T("Less", 0, 0, 12, MUTED, font="regular", anchor="left"),
            *[B(36 + k * 18, 2, 14, 14, radius=3, fill=c) for k, c in enumerate(["#E9E6DF", "#BDE5CF", "#86D3AE", "#4FC08C", "#1FAE6B"])], T("More", 0, 0, 12, MUTED, font="regular", anchor="right")]),
        {"type": "heatmap", "x": 20, "y": 34, "w": 728, "h": 96, "rows": 7, "gap": 2, "radius": 3, "color": "#1FAE6B", "empty": "#E9E6DF",
         "bind": J("days", "/stats/commit_activity", "[].days", [[0, 1, 2, 0, 3, 1, 0]] * 52, every=3600)}]),
    card(16, 338, 272, 126, [B(14, 14, 40, 40, radius=13, fill="#D8F2E4", color="#1FAE6B", children=[I("package", 22, anchor="center")]),
        T("Latest release", 64, 14, 14, MUTED, font="regular"), V(J("rel", "/releases/latest", "tag_name", "v0.0.0", every=1800), 64, 32, 22, INK),
        B(16, 68, 240, 1, fill=FAINT), I("heart", 18, x=16, y=82, color="#E5484D"), T("Watching", 42, 82, 14, MUTED, font="regular"),
        V(J("watchers", "", "subscribers_count", 0), 0, 76, 22, INK, anchor="top-right", x=-16)]),
    {"type": "list", "x": 304, "y": 338, "w": 480, "h": 126, "label": "Latest commits", "icon": "clock", "max": 2,
     "bind": J("commits", "/commits?per_page=3", "", [{"text": "…", "detail": ""}], every=600, rows={"text": "commit.message", "detail": "commit.author.name"})}])
scene = {"scene": 0, "pad": 0, "theme": "light",
         "palette": {"accent": "#1C1D22", "text": INK, "muted": MUTED, "line": FAINT, "page": PAGE, "card": CARD, "card_down": PAGE, "on_accent": "#FFFFFF"},
         "pages": [{"id": "github", "title": "GitHub", "root": root}], "data": data, "sources": sources}
json.dump(scene, open("scenes/lcd-github.json", "w"), indent=1, ensure_ascii=False)
print(len(sources), "values from", len({s["json"] for s in sources.values()}), "addresses")
