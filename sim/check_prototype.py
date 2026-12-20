#!/usr/bin/env python3
"""Smoke checks for the mint Pip prototype's screens and navigation."""
import os
import re
import subprocess
import tempfile
from PIL import Image

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sim = os.path.join(root, "build", "pipsim")
tmp = tempfile.mkdtemp()
failures = []


def run(events="", secs=1.2, name="screen"):
    path = os.path.join(tmp, name + ".png")
    result = subprocess.run([sim, "--out", path, "--secs", str(secs), "--events", events],
                            check=True, capture_output=True, text=True)
    status = dict(re.findall(r"(\w+)=(\S*)", result.stdout.splitlines()[-1]))
    return status, Image.open(path).convert("RGB")


def check(name, condition, detail=""):
    print(("ok    " if condition else "FAIL  ") + name + ("" if condition else "  " + str(detail)))
    if not condition:
        failures.append(name)


for unit in ("face_test", "pet_test", "voice_test", "maze_test", "persist_test"):
    result = subprocess.run([os.path.join(root, "build", unit)], capture_output=True, text=True)
    check("unit: " + unit, result.returncode == 0, result.stderr.strip())

apps = ("clock", "care", "nurture", "games", "tools", "pass", "settings",
        "coin", "dice", "catch", "pomodoro", "timer", "stopwatch", "badge", "qr")
for app in apps:
    status, image = run("0.1:o" + app, name="app-" + app)
    expected = "menu" if app in ("games", "tools", "pass") else app
    extrema = image.getextrema()
    brightest = max(high for low, high in extrema)
    check("opens and draws: " + app, status.get("screen") == expected and brightest > 100,
          (status.get("screen"), brightest))

navigation = (
    ("left swipe opens menu", "0.2:d330,233 0.3:m120,233 0.35:u", "menu"),
    ("right swipe goes back", "0.1:oclock 0.3:d120,233 0.4:m340,233 0.45:u", "menu"),
    ("top: face to menu", "0.2:P", "menu"),
    ("top: app to menu", "0.1:oclock 0.2:P", "menu"),
    ("top: group to main menu", "0.1:otools 0.2:P", "menu"),
    ("bottom: app to eyes", "0.1:oclock 0.2:B", "pip"),
    ("bottom: group to eyes", "0.1:ogames 0.2:B", "pip"),
)
for name, events, expected in navigation:
    status, _ = run(events, name=name.replace(" ", "-"))
    check(name, status.get("screen") == expected, status.get("screen"))

# Pomodoro keeps counting after returning to the face.
_, image = run("0.1:opomodoro 0.4:d233,290 0.55:u 0.9:B 2.0:opomodoro", 3.0, "pomodoro-background")
image.save(os.path.join(root, "out", "11-pomodoro-running.png"))
check("pomodoro background scenario renders", image.getbbox() is not None)

print("OK" if not failures else "FAILED")
raise SystemExit(bool(failures))
