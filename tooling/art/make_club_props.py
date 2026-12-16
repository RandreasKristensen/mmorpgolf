"""Writes the clubs and the bag they stand in (assets/world/props/): one model
per head family (driver, fairway wood, hybrid, iron, wedge; the putter is
hand-written), each club naming its family as `base` with its stamp, and the
golf bag with an opening for every club.

A head is a few shapes of one colour sharing their surfaces, so it reads as
one piece: a wood is one dome (its flat side the face) on its hosel; an iron
is a blade whose pieces share its front and back planes, a round toe, a
rounded back bar. Each is built in its head's own frame (u along the sole
towards the heel, v up, w out of the face) and turned to its lie.

py -3 tooling/art/make_club_props.py
"""
import json
import math
from pathlib import Path

PROPS = Path(__file__).resolve().parents[2] / "assets/world/props"
NL = chr(10)


def dump(model):
    """One line per colour, part and point, as the other prop files are."""
    def block(name, items, opener, closer):
        lines = [f'    {json.dumps(k)}: {json.dumps(v)}' if k is not None else f'    {json.dumps(v)}' for k, v in items]
        return f'  "{name}": {opener}' + NL + (',' + NL).join(lines) + NL + f'  {closer}'
    head = [f'  {json.dumps(k)}: {json.dumps(model[k])}' for k in ("kind", "stamp") if k in model]
    body = [block("colors", model["colors"].items(), "{", "}"), block("parts", [(None, p) for p in model["parts"]], "[", "]"),
            block("points", model["points"].items(), "{", "}")]
    if "paint" in model:
        body.insert(1, f'  "paint": {json.dumps(model["paint"])}')
    return '{' + NL + (',' + NL).join(head + body) + NL + '}' + NL


def r(x):
    return round(x, 4)


def vec(*c):
    return [r(v) for v in c]


def normal(*c):
    length = math.sqrt(sum(v * v for v in c))
    return [v / length for v in c]


class head:
    """The head's frame in the model's: its origin on the face plane at the
    sole, midway along the head; `anchor` (head frame) is at `heel_top` (model)."""

    def __init__(self, lie, heel_top, anchor):
        self.t = math.radians(90.0 - lie)
        self.roll = 90.0 - lie
        c, s = math.cos(self.t), math.sin(self.t)
        self.u = (c, s, 0.0)
        self.v = (-s, c, 0.0)
        self.origin = (0.0, 0.0, 0.0)
        o = self.at(*anchor)
        self.origin = (heel_top[0] - o[0], heel_top[1] - o[1], heel_top[2] - o[2])

    def at(self, a, b, c):
        o = self.origin
        return [o[0] + a * self.u[0] + b * self.v[0], o[1] + a * self.u[1] + b * self.v[1], o[2] + c]

    def dir(self, a, b, c):
        return [a * self.u[0] + b * self.v[0], a * self.u[1] + b * self.v[1], c]

    def turn(self, extra=0.0):
        return vec(0, 0, self.roll + extra)


def shaft(parts, hosel_top):
    """Grip, a shaft stepping down twice, and the ferrule over the hosel's top."""
    mid = hosel_top[1] * 0.55
    parts += [
        {"shape": "cylinder", "from": vec(0, -0.27, 0), "to": vec(0, 0, 0), "radius": 0.016, "color": "grip"},
        {"shape": "cylinder", "from": vec(0, mid, 0), "to": vec(0, -0.27, 0), "radius": 0.011, "color": "shaft"},
        {"shape": "cylinder", "from": vec(0, hosel_top[1], 0), "to": vec(0, mid, 0), "radius": 0.0095, "color": "shaft"},
        {"shape": "cylinder", "from": vec(*hosel_top), "to": vec(0, hosel_top[1] + 0.012, 0), "radius": 0.0105, "color": "ferrule"},
    ]


def stamp(h, centre, out, right, width, height):
    """A stamp at `centre` (head frame) facing `out`, read along `right`."""
    return {"stamp_center": vec(*h.at(*centre)), "stamp_right": vec(*h.dir(*right)), "stamp_normal": vec(*h.dir(*out)),
            "stamp_size": vec(width, height, 0)}


def wood(total, lie, length, height, depth, colors):
    """One dome, its flat side the face, the face's insert on it."""
    hosel_bottom = (0.0, -total + height * 0.95, 0.0)
    hosel_top = (0.0, hosel_bottom[1] + 0.04, 0.0)
    h = head(lie, hosel_bottom, (length * 0.5 + 0.004, height * 0.9, -depth * 0.18))
    parts = []
    shaft(parts, hosel_top)
    a, b = length / 2, height / 2
    tag = {"turn": h.turn(), "tag": "club_head"}
    face = (0, b, 0.0004)
    parts += [
        {"shape": "cylinder", "from": vec(*hosel_bottom), "to": vec(*hosel_top), "radius": 0.0115, "color": "head"},
        # The hosel's foot runs into the heel's crown.
        {"shape": "cylinder", "from": vec(*hosel_bottom), "to": vec(*h.at(a * 0.7, b * 1.3, -depth * 0.2)), "radius": 0.0115,
         "color": "head"},
        {"shape": "dome", "at": vec(*h.at(0, b, 0)), "radii": vec(a, b, depth), "color": "head", **tag},
        {"shape": "panel", "at": vec(*h.at(*face)), "size": vec(length * 0.72, height * 0.66), "color": "face", **tag},
    ]
    # The stamp lies on the sole where the dome's underside is, tangent to it.
    k = 0.45
    sole = (0.0, b - b * math.sqrt(1 - k * k), -k * depth)
    out = normal(0.0, -(b * math.sqrt(1 - k * k)) / (b * b), -k * depth / (depth * depth))
    points = {"grip": [0, 0, 0], "heel": vec(*hosel_bottom), "face": vec(*h.at(*face))}
    points.update(stamp(h, (sole[0], sole[1] - 0.0004 * -out[1], sole[2] + 0.0004 * out[2]), out, (1, 0, 0),
                        length * 0.4, depth * 0.28))
    return {"kind": "club", "colors": colors, "parts": parts, "points": points}


def iron(total, lie, length, heel_h, toe_h, thick, bar, colors):
    """A blade: a sole box, a top line rising to a round toe, a back bar over
    a flat sole that carries the stamp."""
    hosel_bottom = (0.0, -total + heel_h, 0.0)
    hosel_top = (0.0, hosel_bottom[1] + 0.05, 0.0)
    h = head(lie, hosel_bottom, (length / 2 + 0.008, heel_h, -thick / 2))
    parts = []
    shaft(parts, hosel_top)
    radius = toe_h / 2
    toe = -length / 2 + radius
    heel = length / 2
    tag = {"tag": "club_head"}
    # The top line from the heel's top to the top of the toe's round.
    rise = toe_h - heel_h
    run = heel - toe
    slope = math.atan2(rise, run)
    top_len = math.hypot(rise, run)
    band = heel_h * 0.6
    mid = ((heel + toe) / 2, (heel_h + toe_h) / 2)
    top_centre = (mid[0] - math.sin(slope) * band / 2, mid[1] - math.cos(slope) * band / 2)
    # Struck a little towards the heel of the face's middle, as an iron's sweet spot is.
    face = (0.012, heel_h / 2, 0.0005)
    corner = 0.008  # the toe's lower corner is only a little round
    left = -length / 2
    parts += [
        {"shape": "cylinder", "from": vec(*hosel_bottom), "to": vec(*hosel_top), "radius": 0.0105, "color": "head"},
        {"shape": "cylinder", "from": vec(*hosel_bottom), "to": vec(*h.at(heel - 0.004, heel_h * 0.7, -thick / 2)), "radius": 0.0085,
         "color": "head"},
        {"shape": "box", "at": vec(*h.at((heel + left + corner) / 2, heel_h * 0.3, -thick / 2)),
         "size": vec(heel - left - corner, heel_h * 0.6, thick), "color": "head", "turn": h.turn(), **tag},
        {"shape": "box", "at": vec(*h.at((left + toe) / 2, (corner + radius) / 2, -thick / 2)),
         "size": vec(toe - left, radius - corner, thick), "color": "head", "turn": h.turn(), **tag},
        {"shape": "cylinder", "from": vec(*h.at(left + corner, corner, 0)), "to": vec(*h.at(left + corner, corner, -thick)),
         "radius": corner, "color": "head", **tag},
        {"shape": "box", "at": vec(*h.at(top_centre[0], top_centre[1], -thick / 2)), "size": vec(top_len, band, thick),
         "color": "head", "turn": h.turn(-math.degrees(slope)), **tag},
        {"shape": "cylinder", "from": vec(*h.at(toe, radius, 0)), "to": vec(*h.at(toe, radius, -thick)), "radius": radius,
         "color": "head", **tag},
        # The back bar: round, low behind the sole, the toe's round to the heel.
        {"shape": "cylinder", "from": vec(*h.at(toe, bar, -thick)), "to": vec(*h.at(heel - 0.006, bar, -thick)), "radius": bar,
         "color": "head", **tag},
        # Under the bar's front half: the sole runs flat from the face back to the bar's middle.
        {"shape": "box", "at": vec(*h.at((toe + heel - 0.006) / 2, bar / 2, -thick - bar / 2)), "size": vec(heel - 0.006 - toe, bar, bar),
         "color": "head", "turn": h.turn(), **tag},
        {"shape": "panel", "at": vec(*h.at((left + heel) / 2 + 0.001, heel_h / 2, face[2])), "size": vec(length - 0.006, heel_h),
         "color": "face", "turn": h.turn(), **tag},
    ]
    points = {"grip": [0, 0, 0], "heel": vec(*hosel_bottom), "face": vec(*h.at(*face))}
    # On the sole, across the blade and its back bar, as classic irons are stamped.
    points.update(stamp(h, (-0.004, -0.0004, -(thick + bar) / 2), (0, -1, 0), (1, 0, 0), length * 0.55, thick + bar))
    return {"kind": "club", "colors": colors, "parts": parts, "points": points}


WOOD = {"grip": [0.08, 0.08, 0.075], "shaft": [0.18, 0.18, 0.2], "ferrule": [0.04, 0.04, 0.04], "head": [0.1, 0.1, 0.11],
        "face": [0.3, 0.29, 0.27], "sole": [0.1, 0.1, 0.11], "stamp": [0.86, 0.84, 0.76]}
IRON = {"grip": [0.08, 0.08, 0.075], "shaft": [0.8, 0.8, 0.78], "ferrule": [0.04, 0.04, 0.04], "head": [0.62, 0.62, 0.6],
        "face": [0.54, 0.54, 0.52], "sole": [0.62, 0.62, 0.6], "stamp": [0.08, 0.08, 0.09]}

# The hybrid combines the wood dome with exposed iron-like steel and a dark face insert.
HYBRID = {**IRON, "face": WOOD["face"]}

families = {
    "club_driver": wood(1.156, 58.0, 0.125, 0.06, 0.11, WOOD),
    "club_wood": wood(1.09, 58.5, 0.106, 0.042, 0.085, WOOD),
    "club_hybrid": wood(1.02, 59.5, 0.094, 0.04, 0.06, HYBRID),
    "club_iron": iron(0.95, 62.5, 0.104, 0.044, 0.058, 0.012, 0.012, IRON),
    "club_wedge": iron(0.9, 64.0, 0.096, 0.054, 0.072, 0.013, 0.014, IRON),
}
families["club_driver"]["stamp"] = "1"
for name, model in families.items():
    (PROPS / (name + ".json")).write_text(dump(model), encoding="utf-8")

clubs = {"three_wood": ("club_wood", "3"), "five_wood": ("club_wood", "5"), "four_hybrid": ("club_hybrid", "4H"),
         "five_iron": ("club_iron", "5"), "six_iron": ("club_iron", "6"), "seven_iron": ("club_iron", "7"),
         "eight_iron": ("club_iron", "8"), "nine_iron": ("club_iron", "9"), "pitching_wedge": ("club_wedge", "PW"),
         "gap_wedge": ("club_wedge", "GW"), "sand_wedge": ("club_wedge", "SW"), "lob_wedge": ("club_wedge", "LW")}
for club, (base, mark) in clubs.items():
    (PROPS / ("club_" + club + ".json")).write_text(json.dumps({"base": base, "stamp": mark}, indent=2) + NL, encoding="utf-8")


def bag():
    """The bag: its body, a divider top at its mouth with an opening per club in
    rows from the pocket side (the longest clubs, standing highest) to the
    strap side, and each opening's `slot_N` point: where club N's shaft stands
    and, as its height over the mouth, how much higher its row stands."""
    mouth = 0.9
    parts = [
        {"shape": "cylinder", "from": [0, 0, 0], "to": [0, 0.04, 0], "radius": 0.17, "color": "trim"},
        {"shape": "cylinder", "from": [0, 0.04, 0], "to": [0, 0.84, 0], "radius": 0.16, "color": "body"},
        {"shape": "cylinder", "from": [0, 0.84, 0], "to": [0, mouth, 0], "radius": 0.175, "color": "trim"},
        {"shape": "box", "at": [0, 0.36, 0.15], "size": [0.2, 0.42, 0.06], "color": "pocket"},
        {"shape": "box", "at": [0, 0.63, 0.155], "size": [0.15, 0.12, 0.05], "color": "pocket"},
        {"shape": "box", "at": [0, 0.5, -0.165], "size": [0.05, 0.62, 0.02], "color": "strap"},
    ]
    rows = (3, 4, 4, 3)
    reach = 0.12
    spacing = 0.06
    tier = 0.045
    points = {"hang": [0, 0, 0], "mouth": [0, mouth, 0]}
    slot = 1
    for row, count in enumerate(rows):
        z = (1.5 - row) * spacing
        half = 0.9 * math.sqrt(reach * reach - z * z)
        step = 2 * half / (count - 1) * (0.86 if count == 3 else 1.0)
        for column in range(count):
            x = (column - (count - 1) / 2) * step
            parts.append({"shape": "cylinder", "from": vec(x, mouth, z), "to": vec(x, mouth + 0.002, z), "radius": 0.026,
                          "color": "opening"})
            points[f"slot_{slot}"] = vec(x, mouth + (len(rows) - 1 - row) * tier, z)
            slot += 1
    # Dividers between the rows, standing a little proud of the top.
    for row in range(len(rows) - 1):
        z = (1.0 - row) * spacing
        parts.append({"shape": "box", "at": vec(0, mouth + 0.006, z), "size": vec(2 * math.sqrt(0.16 ** 2 - z * z), 0.012, 0.006),
                      "color": "trim"})
    return {"kind": "bag",
            "colors": {"body": [0.46, 0.16, 0.12], "trim": [0.78, 0.74, 0.62], "pocket": [0.36, 0.12, 0.09],
                       "strap": [0.12, 0.11, 0.1], "opening": [0.03, 0.025, 0.02]},
            "paint": {"body": 1.0, "pocket": 0.78}, "parts": parts, "points": points}


(PROPS / "golf_bag.json").write_text(dump(bag()), encoding="utf-8")
