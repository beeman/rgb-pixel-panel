#!/usr/bin/env python3
"""Minify web-preview/diffuser.js and drop it into src/web/page_html.h."""
import pathlib, subprocess, sys
root = pathlib.Path(__file__).resolve().parent.parent
src = root / "web-preview" / "diffuser.js"
page = root / "src" / "web" / "page_html.h"
out = pathlib.Path("/tmp/diffuser.min.js")
subprocess.check_call(["npx", "--yes", "terser", str(src), "-c", "-m", "--comments", "false", "-o", str(out)])
mini = out.read_text().strip()
if ")HTML" in mini or "</script>" in mini:
    sys.exit("minified JS contains a raw-string or script closer")
t = page.read_text()
start = t.find("!function(r){")
if start < 0:
    start = t.find("(function")
end = t.find("\nconst SW=")
if start < 0 or end < 0:
    sys.exit("could not find the inlined Diffuser block in page_html.h")
page.write_text(t[:start] + mini + t[end:])
print(f"inlined {len(mini)} bytes into {page}")
