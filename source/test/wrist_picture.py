"""wrist_picture.py WC_DUMP OUT.html: draws the wrist menu's Co-op pages where the mod puts them (meet_wristcoop.inc writes the
list). Places, sizes, words and colours are real; the font is a stand-in for the game's."""
import html, re, sys

K = 4  # pixels per unit
pages = []
for line in open(sys.argv[1], encoding="utf-8"):
    f = line.rstrip("\r\n").split("\t")
    if f[0] == "PAGE":
        pages.append((f[1], []))
    else:
        pages[-1][1].append(f)

def text(s):
    s = html.escape(s)
    s = re.sub(r"&lt;size=([\d.]+)&gt;", lambda m: f"<span style='font-size:{float(m[1]) * K:.0f}px'>", s)
    s = re.sub(r"&lt;color=(#\w+)&gt;", r"<span style='color:\1'>", s)
    return re.sub(r"&lt;/(size|color)&gt;", "</span>", s)

fill = {"1": "#0000001a", "2": "#00000040", "3": "#4d994099", "4": "#d6595980"}
out = ["""<!doctype html><meta charset=utf-8><style>body{background:#5b6468;margin:16px;font-family:'Segoe UI',Arial,sans-serif;color:#fff}
.g{display:grid;grid-template-columns:repeat(auto-fill,400px);gap:26px 26px}h2{font:600 15px 'Segoe UI';margin:0 0 6px}.m{position:relative;width:400px;height:464px}
.m div{position:absolute;box-sizing:border-box;display:flex;align-items:center}.t{justify-content:center;text-align:center;border:1px solid #0000}</style><div class=g>"""]
for name, lines in pages:
    out.append(f"<div><h2>{html.escape(name)}</h2><div class=m><div style='left:0;top:64px;width:400px;height:400px;background:#00000080'></div><div style='left:-12px;top:8px;width:424px;height:48px;background:#00000080'></div>")
    for i, (tab, at, wide) in enumerate((("Kit", -2, 18), ("Work", 18.5, 29), ("Game", 50, 24.5), ("Co-op", 77, 25))):  # (kWcShare)
        on = "background:#94949466;border-color:#fff;" if i == 3 else ""
        out.append(f"<div class=t style='left:{at * K}px;top:12px;width:{wide * K}px;height:40px;font-size:24px;{on}'>{tab}</div>")
    for kind, x, y, w, h, l, r in lines:
        x, y, w, h = (float(v) * K for v in (x, y, w, h))
        box = f"left:{200 + x - w / 2:.1f}px;top:{264 - y - h / 2:.1f}px;width:{w:.1f}px;height:{h:.1f}px;"
        if kind == "0":
            out.append(f"<div class=t style='{box}font-size:{5 * K}px;line-height:1.15'><span>{text(l)}</span></div>")
            continue
        edge = "border:1.5px solid #fff;" if l == "Settings" else ""  # (a border only where a finger points)
        side = "space-between" if r or kind == "1" else "center"
        out.append(f"<div style='{box}{edge}background:{fill[kind]};font-size:{4 * K}px;justify-content:{side};padding:0 12px'><span>{text(l)}</span><span>{text(r)}</span></div>")
    out.append("</div></div>")
open(sys.argv[2], "w", encoding="utf-8").write("\n".join(out))
