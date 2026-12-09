#!/usr/bin/env python3
"""Exports PNG icons (toolbar + application icon) from the vector-style generator. Needs Pillow."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from PIL import Image
import make_icons as mi

ROOT = os.path.join(HERE, "..")
APPID = "io.github.radwanalmsora.TavrynexoISO"
os.makedirs(os.path.join(ROOT, "res", "icons"), exist_ok=True)
os.makedirs(os.path.join(ROOT, "data", "icons"), exist_ok=True)
for name, fn in mi.ICONS.items():
    base = fn()
    if name == "app":
        base.resize((256, 256), Image.LANCZOS).save(os.path.join(ROOT, "data", "icons", f"{APPID}-256.png"))
        base.resize((128, 128), Image.LANCZOS).save(os.path.join(ROOT, "data", "icons", f"{APPID}-128.png"))
        base.resize((64, 64), Image.LANCZOS).save(os.path.join(ROOT, "res", "icons", "app.png"))
    else:
        base.resize((64, 64), Image.LANCZOS).save(os.path.join(ROOT, "res", "icons", f"{name}.png"))
print("ok")
