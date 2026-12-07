"""Draw an unbranded 41 x 35 x 13.3 mm digital wristwatch in the prop format.
Dimensions: https://www.hamiltonwatch.com/en-us/h52414131-american-classic-psr-digital-quartz.html
AI-authored geometry; no external artwork. Units are metres.
"""
from pathlib import Path
import json
import math

ROOT = Path(__file__).resolve().parents[2]

def make_watch():
    parts = []
    def box(at, size, color, turn=None):
        part = dict(shape="box", at=at, size=size, color=color)
        if turn: part["turn"] = turn
        parts.append(part)
    def cushion(width, height, depth, z, radius, color):
        box([0, 0, z], [width - radius*2, height, depth], color)
        box([0, 0, z], [width, height - radius*2, depth], color)
        for x in (-1, 1):
            for y in (-1, 1):
                parts.append(dict(shape="cylinder", **{"from": [x*(width/2-radius), y*(height/2-radius), z-depth/2],
                    "to": [x*(width/2-radius), y*(height/2-radius), z+depth/2], "radius": radius, "color": color}))
    cushion(.041, .035, .0103, -.0015, .006, "steel")
    cushion(.039, .033, .003, .00515, .0055, "brushed")
    cushion(.033, .017, .0005, .00675, .003, "glass")
    for i in range(18):
        a = (i + .5)*2*math.pi/18
        if math.cos(a) > .3: continue
        turn = math.atan2(-math.sin(a)*.019, math.cos(a)*.026)*180/math.pi
        box([0, math.sin(a)*.026, -.011 + math.cos(a)*.019], [.021, .010, .003],
            "brushed" if i % 2 else "steel", [turn, 0, 0])
    for y in [-.020, .020]: box([0, y, -.001], [.022, .007, .005], "brushed")
    parts.append(dict(shape="cylinder", **{"from": [.0205, 0, -.001], "to": [.023, 0, -.001], "radius": .0025, "color": "steel"}))
    return dict(kind="wristwatch", ai_generated=True,
        colors={"steel": [.46,.49,.50], "brushed": [.70,.72,.69], "glass": [.005,.012,.007], "digits": [.1,.95,.32]},
        parts=parts, points={"board_center": [0,0,.0071], "board_size": [.030,.012,0], "board_normal": [0,0,1]},
        numbers={"first_person_magnification": 2.4})

if __name__ == "__main__":
    path = ROOT / "assets/world/props/wristwatch.json"
    path.write_text(json.dumps(make_watch(), indent=2)+"\n", encoding="utf-8")
