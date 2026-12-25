"""menu_picture.py MENU_DUMP OUT.html: draws the Co-op pages where the mod really put them (meet_menu.inc writes the list).
Only the places, sizes and words are real; frame and font are a stand-in for the game's."""
import html, sys

pages, cur = [], None
for line in open(sys.argv[1], encoding="utf-8"):
    f = line.rstrip("\n").split("\t")
    if f[0] == "PAGE":
        cur = (f[1], [])
        pages.append(cur)
    else:
        cur[1].append(f)
out = ["""<!doctype html><meta charset=utf-8><style>body{background:#222;margin:12px;font-family:'IBM Plex Sans Condensed','Arial Narrow',Arial,sans-serif}
h2{color:#ddd;font:14px sans-serif;margin:14px 0 4px}.c{position:relative;width:900px;height:560px;background:#4b4f52;overflow:hidden}
.c div{position:absolute;box-sizing:border-box;color:#eee}.b{border:2px solid #d8d2c0;background:#2c2e2f}.n{border:1px dashed #777}.t{display:flex;justify-content:center;text-align:center;line-height:1.2;font-weight:600;white-space:pre-wrap}</style>"""]
for name, things in pages:
    out.append(f"<h2>{html.escape(name)}</h2><div class=c>")
    for kind, what, x, y, w, h, font, align, text in things:
        x, y, w, h, font = (float(v) / 2 for v in (x, y, w, h, font))
        if what in ("Canvas", "Raycast Receiver", "Buttons", "H3Coop pressed") or w <= 0:
            continue
        left, top = 450 + x - w / 2, 280 - y - h / 2
        if kind == "text":
            t = text.replace("\\n", "\n")
            # the game shrinks a text until it fits; so does this, roughly
            while font > 6:
                per = max(1, int(w / (font * 0.58)))
                lines = 0
                for part in t.split("\n"):
                    n, line = 1, 0
                    for word in part.split(" "):
                        if line and line + 1 + len(word) > per:
                            n, line = n + 1, len(word)
                        else:
                            line += len(word) + (1 if line else 0)
                    lines += n
                if lines * font * 1.3 <= h and max(len(q) for q in t.split(" ")) <= per:
                    break
                font -= 0.5
            at = "flex-start" if align == "258" else "center"
            out.append(f"<div class=t style='left:{left:.0f}px;top:{top:.0f}px;width:{w:.0f}px;height:{h:.0f}px;font-size:{font:.1f}px;align-items:{at}'><span>{html.escape(t)}</span></div>")
        else:
            ours = what.startswith("H3Coop") or what == "Quit Button"
            label = "" if ours else html.escape(what)
            if what == "Shadow":
                out.append(f"<div style='left:{left:.0f}px;top:{top:.0f}px;width:{w:.0f}px;height:{h:.0f}px;background:#0006'></div>")
            else:
                out.append(f"<div class={'b' if ours else 'n'} style='left:{left:.0f}px;top:{top:.0f}px;width:{w:.0f}px;height:{h:.0f}px;font-size:11px;color:#999'>{label}</div>")
    out.append("</div>")
open(sys.argv[2], "w", encoding="utf-8").write("\n".join(out))
