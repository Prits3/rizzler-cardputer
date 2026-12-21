#!/usr/bin/env python3
"""Check that every relative link and image in the repository's markdown files points at a file that exists (and that #anchors exist in the target).
External http(s) links are listed, not fetched. Usage: python3 tools/check_links.py   (run from anywhere; exit code 1 on a broken link)"""
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
SKIP = {".git", ".venv", "references", "launch", "dist", ".pio", "node_modules"}
LINK = re.compile(r"!?\[[^\]]*\]\(([^)\s]+)(?:\s+\"[^\"]*\")?\)")
HTML = re.compile(r"""(?:href|src)=["']([^"']+)["']""")  # raw HTML in the README (images, anchors, links)
HTML_ID = re.compile(r"""<a\s+(?:id|name)=["']([^"']+)["']""")


def anchors(path):
    out = set()
    try:
        for line in open(path, encoding="utf-8"):
            m = re.match(r"#{1,6}\s+(.*)", line)
            if m:
                a = re.sub(r"[^\w\s-]", "", m.group(1).strip().lower()).replace(" ", "-")
                out.add(a)
            out.update(HTML_ID.findall(line))
    except OSError:
        pass
    return out


bad, external, checked = [], set(), 0
for dp, dns, fns in os.walk(ROOT):
    dns[:] = [d for d in dns if d not in SKIP]
    for fn in fns:
        if not fn.endswith(".md"):
            continue
        p = os.path.join(dp, fn)
        text = open(p, encoding="utf-8").read()
        text = re.sub(r"```.*?```", "", text, flags=re.S)  # code blocks hold example text, not links
        for target in LINK.findall(text) + HTML.findall(text):
            if target.startswith(("http://", "https://", "mailto:")):
                external.add(target)
                continue
            path, _, frag = target.partition("#")
            dest = p if not path else os.path.normpath(os.path.join(dp, path))
            checked += 1
            if not os.path.exists(dest):
                bad.append(f"{os.path.relpath(p, ROOT)}: missing {target}")
            elif frag and dest.endswith(".md") and not ({frag, frag.lower()} & anchors(dest)):
                bad.append(f"{os.path.relpath(p, ROOT)}: no anchor #{frag} in {os.path.relpath(dest, ROOT)}")
print(f"checked {checked} relative links in markdown files; {len(external)} distinct external links (not fetched)")
for b in bad:
    print("BROKEN", b)
sys.exit(1 if bad else 0)
