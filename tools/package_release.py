#!/usr/bin/env python3
"""Pack an ESP-IDF build into the self-contained firmware used by docs/index.html."""
import base64
import json
from pathlib import Path
import re
import time

root = Path(__file__).resolve().parent.parent
build = root / "firmware" / "build-release"
args = (build / "flash_args").read_text().split()
parts = [{"address": int(address, 16), "file": filename}
         for address, filename in zip(args[6::2], args[7::2])]
for part in parts:
    path = build / part.pop("file")
    part["data"] = base64.b64encode(path.read_bytes()).decode()
version = re.search(r'PROJECT_VER "([^"]+)"', (root / "firmware" / "CMakeLists.txt").read_text()).group(1)
info = {"version": version, "built": time.strftime("%Y-%m-%d"), "parts": parts}
output = root / "docs" / "firmware" / "firmware.js"
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text("/* Generated from the ESP-IDF build; do not edit. */\nwindow.PIP_FIRMWARE = " + json.dumps(info) + ";\n")
size = sum(len(base64.b64decode(part["data"])) for part in parts)
print(f"{output.relative_to(root)}: {version}, {len(parts)} parts, {size // 1024} KB")
