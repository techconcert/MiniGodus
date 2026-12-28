"""Writes the page with the ten numbered sheets.   python3 page.py sheetdir out.html"""
import base64
import sys
from styles import STYLES

d, out = sys.argv[1:]
src = [base64.b64encode(open(f"{d}/style-{n + 1:02d}.png", "rb").read()).decode() for n in range(len(STYLES))]
style = """:root{--bg:#f3f4ee;--ink:#1f2a24;--dim:#59665e;--line:#cfd5c8;--acc:#2f6b3f}
@media(prefers-color-scheme:dark){:root{--bg:#141a17;--ink:#e9eee6;--dim:#a2afa5;--line:#2f3a33;--acc:#8fce8f}}
:root[data-theme=light]{--bg:#f3f4ee;--ink:#1f2a24;--dim:#59665e;--line:#cfd5c8;--acc:#2f6b3f}
:root[data-theme=dark]{--bg:#141a17;--ink:#e9eee6;--dim:#a2afa5;--line:#2f3a33;--acc:#8fce8f}
*{box-sizing:border-box}html{scroll-behavior:smooth}@media(prefers-reduced-motion:reduce){html{scroll-behavior:auto}}
body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.5 system-ui,sans-serif}main{max-width:1200px;margin:auto;padding:24px 16px 64px}
h1{font-size:1.75rem;line-height:1.2;margin:0 0 8px;text-wrap:balance}p{margin:0;max-width:62ch}.dim{color:var(--dim)}
img{display:block;width:100%;height:auto;image-rendering:pixelated;border-radius:4px}
nav{display:grid;grid-template-columns:repeat(auto-fill,minmax(150px,1fr));gap:12px;margin:20px 0 44px}
nav a{color:inherit;text-decoration:none;font-size:.875rem;line-height:1.3}nav b{color:var(--acc);margin-right:4px}nav img{margin-bottom:6px}a:focus-visible{outline:3px solid var(--acc);outline-offset:3px;border-radius:4px}
.sheets{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,480px),1fr));gap:44px 28px}
section{scroll-margin-top:12px}header{display:grid;grid-template-columns:auto 1fr;column-gap:14px;align-items:start;margin-bottom:12px}
.n{font-size:2.75rem;font-weight:800;line-height:1;color:var(--acc);font-variant-numeric:tabular-nums;min-width:1.15em}h2{font-size:1.25rem;line-height:1.2;margin:0 0 4px}"""
nav = "".join(f'<a href="#s{n + 1}"><img src="data:image/png;base64,{src[n]}" alt=""><b>{n + 1}</b>{s.name}</a>' for n, s in enumerate(STYLES))
body = "".join(f'<section id="s{n + 1}"><header><div class="n">{n + 1}</div><div><h2>{s.name}</h2><p class="dim">{s.note}</p></div></header><img src="data:image/png;base64,{src[n]}" width="240" height="188" alt="Style {n + 1}, {s.name}: seven buildings and the props on grass"></section>' for n, s in enumerate(STYLES))
open(out, "w").write(f"""<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>MiniGodus art styles 1 to 10</title><style>{style}</style></head><body><main>
<h1>Ten art styles for MiniGodus</h1><p>Every sheet shows the same things at clock size. Back row: manor, cottage, shrine, granary. Middle row: hut, infirmary, lumber hut, trees, well, tent. Front row: fence, lamp, logs and more props.</p>
<nav aria-label="Styles">{nav}</nav><div class="sheets">{body}</div></main></body></html>""")
