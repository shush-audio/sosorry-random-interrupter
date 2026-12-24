#!/usr/bin/env python3
"""Subset LXGW WenKai to the glyphs used by the ZH UI string table.

The subset is renamed to "SoSorry Zh" so the OFL Reserved Font Name clause
does not apply to our embedded modification; the original OFL text ships in
resources/fonts/OFL-LXGWWenKai.txt. Run from the repo root:
    python3 scripts/make_zh_font.py
"""
import re
from pathlib import Path

from fontTools import subset
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "resources/fonts/LXGWWenKai-Regular.ttf"
DST = ROOT / "resources/fonts/SoSorryZh-Regular.ttf"

src = (ROOT / "ui/Strings.h").read_text(encoding="utf-8")
zh_block = src.split("static const char* zh[kStrCount] = {")[1].split("};")[0]
strings = re.findall(r'"((?:[^"\\]|\\.)*)"', zh_block)
text = "".join(strings)
text = text.replace('\\"', '"').replace("\\\\", "\\")
# digits / latin / punctuation that appear inside ZH runs or format strings
text += "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
text += "+-–—…/%().,<>#*!?·:;NCTSOct "

font = TTFont(SRC)
opts = subset.Options()
opts.layout_features = ["*"]
opts.name_IDs = ["*"]
opts.notdef_outline = True
opts.recalc_bounds = True
sub = subset.Subsetter(options=opts)
sub.populate(text=text)
sub.subset(font)

# rename family / postscript to drop the OFL reserved names
for rec in font["name"].names:
    if rec.nameID in (1, 16):
        rec.string = "SoSorry Zh"
    elif rec.nameID in (4, 17):
        rec.string = "SoSorry Zh Regular"
    elif rec.nameID == 6:
        rec.string = "SoSorryZh-Regular"
font.save(DST)
print(f"wrote {DST} ({DST.stat().st_size} bytes, {len(set(text))} glyphs requested)")