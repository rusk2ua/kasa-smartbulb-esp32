#!/usr/bin/env python3
"""Draw docs/schematic.svg and docs/board-layout.svg.

The board layout is checked against the intended netlist before anything is
drawn, so a wiring mistake here fails loudly instead of ending up in a picture.
Run from the repo root: python3 tools/draw_docs.py
"""
from pathlib import Path

DOCS = Path(__file__).resolve().parent.parent / "docs"

# ---------------------------------------------------------------- netlist
# XIAO pins, component side up, USB toward column 1.
XIAO = {
    "c1": "D0", "c2": "D1", "c3": "D2", "c4": "D3", "c5": "D4", "c6": "D5", "c7": "D6",
    "g1": "5V", "g2": "GND", "g3": "3V3", "g4": "D10", "g5": "D9", "g6": "D8", "g7": "D7",
}
# (from, to, kind, label, colour)
PARTS = [
    ("b2", "b14", "wire", "A", "#d4a017"),
    ("b3", "b15", "wire", "B", "#2e8b57"),
    ("b4", "b16", "wire", "SW", "#1f6fd1"),
    ("j3", "j14", "wire", "3V3", "#d62728"),
    ("i14", "i15", "wire", "", "#d62728"),
    ("h15", "h16", "wire", "", "#d62728"),
    ("h2", "e9", "wire", "GND", "#222222"),
    ("h3", "e10", "wire", "3V3", "#d62728"),
    ("b5", "b11", "wire", "SDA", "#e6731a"),
    ("b6", "b12", "wire", "SCL", "#8a3fb8"),
    ("d14", "g14", "res", "R1 100k", None),
    ("d15", "g15", "res", "R2 100k", None),
    ("d16", "g16", "res", "R3 100k", None),
    ("c10", "c11", "res", "R4 4.7k DNP", None),
    ("d10", "d12", "res", "R5 4.7k DNP", None),
]
# Off-board wires: hole -> (label, colour)
OFFBOARD = {
    "a14": ("to encoder A", "#d4a017"),
    "a15": ("to encoder B", "#2e8b57"),
    "a16": ("to encoder switch", "#1f6fd1"),
    "j2": ("encoder C + switch 2nd pin (bridged at the encoder)", "#222222"),
}
J1 = {"a9": "GND", "a10": "3V3", "a11": "SDA", "a12": "SCL"}
WANT = {  # every hole that must share a net with the XIAO pin
    "D1": {"a14"}, "D2": {"a15"}, "D3": {"a16"}, "D4": {"a11"}, "D5": {"a12"},
    "GND": {"j2", "a9"}, "3V3": {"a10"},
}
WANT_RES = {"R1": ("D1", "3V3"), "R2": ("D2", "3V3"), "R3": ("D3", "3V3"),
            "R4": ("3V3", "D4"), "R5": ("3V3", "D5")}

ROWS = "abcdefghij"


def strip(h):
    """Holes a-e of a column are one node, f-j another (no power rails)."""
    return ("L" if h[0] <= "e" else "U") + h[1:]


def check():
    used = list(XIAO) + list(OFFBOARD) + list(J1) + [h for p in PARTS for h in p[:2]]
    dup = {h for h in used if used.count(h) > 1}
    assert not dup, f"hole used twice: {dup}"
    for h in used:
        assert h[0] in ROWS and 1 <= int(h[1:]) <= 17, h
    parent = {}

    def find(x):
        parent.setdefault(x, x)
        while parent[x] != x:
            x = parent[x]
        return x

    for a, b, kind, *_ in PARTS:
        if kind == "wire":
            parent[find(strip(a))] = find(strip(b))
    net = {pin: find(strip(h)) for h, pin in XIAO.items()}
    for pin, holes in WANT.items():
        for h in holes:
            assert find(strip(h)) == net[pin], f"{h} is not on {pin}"
    used_nets = [net[p] for p in ("D1", "D2", "D3", "D4", "D5", "GND", "3V3")]
    assert len(set(used_nets)) == 7, "two signals are shorted together"
    for a, b, kind, label, _ in PARTS:
        if kind == "res":
            ref = label.split()[0]
            got = {find(strip(a)), find(strip(b))}
            assert got == {net[n] for n in WANT_RES[ref]}, f"{ref} is wired wrong"
    for h in OFFBOARD:   # nothing off-board may land on an unused XIAO pin's strip
        bad = [p for p in ("D0", "D6", "5V", "D10", "D9", "D8", "D7") if find(strip(h)) == net[p]]
        assert not bad, f"{h} lands on {bad}"
    print("Board layout matches the netlist")


# ---------------------------------------------------------------- SVG helpers
FONT = "font-family='Helvetica, Arial, sans-serif'"


class Svg:
    def __init__(self, w, h):
        self.w, self.h, self.parts = w, h, []

    def add(self, s):
        self.parts.append(s)

    def line(self, pts, colour="#000", width=2, dash=None):
        d = " ".join(f"{x},{y}" for x, y in pts)
        da = f" stroke-dasharray='{dash}'" if dash else ""
        self.add(f"<polyline points='{d}' fill='none' stroke='{colour}' stroke-width='{width}'"
                 f" stroke-linecap='round' stroke-linejoin='round'{da}/>")

    def text(self, x, y, s, size=14, anchor="start", weight="normal", colour="#000", rotate=None):
        rot = f" transform='rotate({rotate} {x} {y})'" if rotate else ""
        s = s.replace("&", "&amp;").replace("<", "&lt;")
        self.add(f"<text x='{x}' y='{y}' {FONT} font-size='{size}' text-anchor='{anchor}'"
                 f" font-weight='{weight}' fill='{colour}'{rot}>{s}</text>")

    def dot(self, x, y, r=4, colour="#000"):
        self.add(f"<circle cx='{x}' cy='{y}' r='{r}' fill='{colour}'/>")

    def save(self, path):
        body = "\n".join(self.parts)
        path.write_text(
            f"<svg xmlns='http://www.w3.org/2000/svg' width='{self.w}' height='{self.h}'"
            f" viewBox='0 0 {self.w} {self.h}'>\n"
            f"<rect width='100%' height='100%' fill='#ffffff'/>\n{body}\n</svg>\n")
        print("wrote", path)


# ---------------------------------------------------------------- schematic
def resistor_v(s, x, y1, y2, label, dnp=False):
    """Vertical resistor between (x,y1) and (x,y2), zigzag body."""
    mid, half = (y1 + y2) / 2, 14
    s.line([(x, y1), (x, mid - half)])
    s.line([(x, mid + half), (x, y2)])
    zz = [(x, mid - half)]
    for i in range(6):
        zz.append((x + (7 if i % 2 == 0 else -7), mid - half + (i + 0.5) * 2 * half / 6))
    zz.append((x, mid + half))
    s.line(zz, dash="4 3" if dnp else None)
    s.text(x + 12, mid + 5, label, 13)


def gnd(s, x, y):
    s.line([(x, y), (x, y + 10)])
    s.line([(x - 12, y + 10), (x + 12, y + 10)])
    s.line([(x - 7, y + 15), (x + 7, y + 15)])
    s.line([(x - 2, y + 20), (x + 2, y + 20)])


def vcc(s, x, y, up=True):
    k = -1 if up else 1
    s.line([(x, y), (x, y + k * 10)])
    s.line([(x - 12, y + k * 10), (x + 12, y + k * 10)])
    s.text(x, y + k * (16 if up else 28), "3V3", 12, "middle", "bold", "#d62728")


def contact(s, x1, x2, y):
    """Normally open switch contact from x1 to x2 at height y."""
    s.dot(x1, y, 3)
    s.dot(x2, y, 3)
    s.line([(x1, y), (x2 - 6, y - 16)])


def schematic():
    s = Svg(1000, 780)
    s.text(30, 36, "kasa-smartbulb-esp32: schematic", 22, weight="bold")
    s.text(30, 58, "Seeed XIAO ESP32C3, EC11 encoder, single LiPo cell", 14, colour="#555")

    # U1
    ux0, ux1, uy0, uy1 = 380, 560, 270, 600
    s.add(f"<rect x='{ux0}' y='{uy0}' width='{ux1-ux0}' height='{uy1-uy0}' fill='#f4f6fa'"
          " stroke='#000' stroke-width='2' rx='6'/>")
    s.text(470, 440, "U1", 16, "middle", "bold")
    s.text(470, 460, "XIAO", 13, "middle")
    s.text(470, 476, "ESP32C3", 13, "middle")
    left = ["D0", "D1", "D2", "D3", "D4", "D5", "D6"]
    right = ["5V", "GND", "3V3", "D10", "D9", "D8", "D7"]
    gpio = {"D0": 2, "D1": 3, "D2": 4, "D3": 5, "D4": 6, "D5": 7, "D6": 21,
            "D10": 10, "D9": 9, "D8": 8, "D7": 20}
    py = {n: 310 + 40 * i for i, n in enumerate(left)}
    ry = {n: 310 + 40 * i for i, n in enumerate(right)}
    for n, y in py.items():
        s.line([(ux0 - 20, y), (ux0, y)])
        s.text(ux0 + 6, y + 5, n, 13)
        s.text(ux0 - 24, y - 5, f"GPIO{gpio[n]}", 10, "end", colour="#666")
    for n, y in ry.items():
        s.line([(ux1, y), (ux1 + 20, y)])
        s.text(ux1 - 6, y + 5, n, 13, "end")
        if n in gpio:
            s.text(ux1 + 24, y + 5, "×  not used", 11, colour="#999")
    for n in ("D0", "D6"):
        s.text(ux0 - 30, py[n] + 13, "not used ×", 11, "end", colour="#999")
    s.text(ux1 + 24, ry["5V"] + 5, "USB 5V, not used", 11, colour="#999")

    # power pins
    s.line([(ux1 + 20, ry["GND"]), (620, ry["GND"]), (620, ry["GND"] + 8)])
    gnd(s, 620, ry["GND"] + 8)
    s.line([(ux1 + 20, ry["3V3"]), (680, ry["3V3"])])
    vcc(s, 680, ry["3V3"])
    s.text(700, ry["3V3"] + 5, "3.3 V from the on-board regulator", 11, colour="#555")

    # antenna and USB
    s.line([(450, uy0), (450, 210)])
    s.line([(450, 210), (430, 180)])
    s.line([(450, 210), (470, 180)])
    s.line([(450, 210), (450, 175)])
    s.text(472, 172, "ANT1  WiFi antenna on U.FL", 12)
    s.text(472, 188, "(must be connected)", 11, colour="#555")
    s.add(f"<rect x='500' y='{uy0-14}' width='44' height='14' fill='#ccc' stroke='#000'/>")
    s.text(522, uy0 - 20, "USB-C", 11, "middle")
    s.text(522, uy0 - 34, "charge / program", 10, "middle", colour="#555")

    # battery: pads on the underside
    bp, bm = 500, 440
    s.line([(bp, uy1), (bp, 650), (600, 650)])
    s.text(bp + 4, uy1 + 16, "BAT+ pad", 11)
    s.text(bm - 4, uy1 + 16, "BAT− pad", 11, "end")
    contact(s, 600, 650, 650)
    s.text(625, 630, "S1 slide switch", 12, "middle")
    s.line([(650, 650), (720, 650), (720, 672)])
    s.line([(700, 672), (740, 672)])
    s.line([(708, 680), (732, 680)])
    s.line([(700, 688), (740, 688)])
    s.line([(708, 696), (732, 696)])
    s.text(748, 677, "+", 14, weight="bold")
    s.text(748, 704, "BT1  3.7 V LiPo, protected", 12)
    s.text(748, 720, "500–1200 mAh", 11, colour="#555")
    s.line([(720, 696), (720, 740), (bm, 740), (bm, uy1)])
    s.text(590, 758, "Charger is on U1. S1 must be on to charge.", 11, colour="#555")

    # encoder
    ex = 150
    s.add("<rect x='60' y='88' width='160' height='380' fill='none' stroke='#888'"
          " stroke-dasharray='6 4' rx='8'/>")
    s.text(70, 108, "SW1  EC11 encoder", 13, weight="bold")
    yA, yB, yS = 160, 290, py["D3"]
    # D1 -> A
    s.line([(ux0 - 20, py["D1"]), (350, py["D1"]), (350, yA), (ex + 30, yA)])
    s.line([(ux0 - 20, py["D2"]), (320, py["D2"]), (320, yB), (ex + 30, yB)])
    s.line([(ux0 - 20, yS), (ex + 30, yS)])
    for y, name in ((yA, "A"), (yB, "B")):
        contact(s, ex - 20, ex + 30, y)
        s.text(ex + 34, y - 6, name, 12, weight="bold")
    s.line([(ex - 20, yA), (90, yA), (90, yB), (ex - 20, yB)])
    s.dot(90, (yA + yB) / 2 + 30, 0)
    s.line([(90, yB), (90, 340)])
    s.text(96, 330, "C", 12, weight="bold")
    gnd(s, 90, 340)
    contact(s, ex - 20, ex + 30, yS)
    s.text(ex + 34, yS - 6, "S", 12, weight="bold")
    s.text(ex + 5, yS + 22, "push", 11, "middle", colour="#555")
    s.line([(ex - 20, yS), (90, yS), (90, yS + 6)])
    gnd(s, 90, yS + 6)
    # pull-ups
    for x, y, ref in ((250, yA, "R1"), (250, yB, "R2"), (250, yS, "R3")):
        s.dot(x, y)
        resistor_v(s, x, y - 74, y, f"{ref} 100k")
        vcc(s, x, y - 74)

    # I2C header J1
    jy = {"GND": 520, "3V3": 560, "SDA": 600, "SCL": 640}
    s.add("<rect x='100' y='500' width='34' height='160' fill='#eee' stroke='#000' stroke-width='2'/>")
    s.text(60, 492, "J1  I2C expansion, 0.1\"", 13, weight="bold")
    for i, (n, y) in enumerate(jy.items(), 1):
        s.dot(134, y, 4)
        s.text(117, y + 5, str(i), 12, "middle")
        s.text(142, y - 5, n, 11, colour="#555")
    s.line([(ux0 - 20, py["D4"]), (350, py["D4"]), (350, jy["SDA"]), (134, jy["SDA"])])
    s.line([(ux0 - 20, py["D5"]), (330, py["D5"]), (330, jy["SCL"]), (134, jy["SCL"])])
    s.line([(134, jy["GND"]), (190, jy["GND"]), (190, jy["GND"] + 8)])
    gnd(s, 190, jy["GND"] + 8)
    s.line([(134, jy["3V3"]), (290, jy["3V3"])])
    s.line([(290, jy["3V3"]), (290, jy["3V3"] - 6)])
    vcc(s, 290, jy["3V3"] - 6)
    s.dot(250, jy["3V3"])
    resistor_v(s, 250, jy["3V3"], jy["SDA"], "", dnp=True)
    s.dot(250, jy["SDA"])
    s.dot(290, jy["SCL"])
    resistor_v(s, 290, jy["SCL"], jy["SCL"] + 60, "", dnp=True)
    vcc(s, 290, jy["SCL"] + 60, up=False)
    s.text(196, 584, "R4", 12)
    s.text(250, 680, "R5", 12, "end")
    s.text(60, 724, "R4, R5: 4.7k, fit only if nothing on the bus", 11, colour="#555")
    s.text(60, 739, "already has pull-ups (dashed = not fitted)", 11, colour="#555")

    # notes
    notes = [
        "Notes",
        "• Encoder must stay on D0–D3: only these pins",
        "  can wake the C3 from deep sleep.",
        "• R1–R3 hold A, B and S high while asleep. They",
        "  draw nothing when the knob rests between clicks.",
        "• No battery monitoring: use a protected cell.",
        "• GPIO2, 8 and 9 are boot-strapping pins, unused.",
    ]
    for i, t in enumerate(notes):
        s.text(660, 120 + 18 * i, t, 13 if i else 15, weight="bold" if i == 0 else "normal")
    s.save(DOCS / "schematic.svg")


# ---------------------------------------------------------------- board layout
P = 44              # hole pitch in pixels (0.1")
X0, Y0 = 170, 190   # hole j1
MM = P / 2.54

# Jumper routes. Each is a list of points: a hole name, or (hole, dx, dy) in
# pitches from that hole. Runs sit in lanes between rows so they never pass
# over a hole they don't connect to.
ROUTES = {
    ("j3", "j14"): ["j3", ("j3", 0, -0.27), ("j14", 0, -0.27), "j14"],
    ("i14", "i15"): ["i14", "i15"],
    ("h15", "h16"): ["h15", "h16"],
    ("h2", "e9"): ["h2", ("h2", 0, 0.27), ("h9", -0.5, 0.27), ("e9", -0.5, 0), "e9"],
    ("h3", "e10"): ["h3", ("h3", 0, -0.27), ("h10", -0.5, -0.27), ("e10", -0.5, 0), "e10"],
    ("b4", "b16"): ["b4", ("b4", 0, -0.22), ("b16", 0, -0.22), "b16"],
    ("b5", "b11"): ["b5", ("b5", 0, 0.16), ("b11", 0, 0.16), "b11"],
    ("b6", "b12"): ["b6", ("b6", 0, 0.32), ("b12", 0, 0.32), "b12"],
    ("b2", "b14"): ["b2", ("b2", 0, 0.48), ("b14", 0, 0.48), "b14"],
    ("b3", "b15"): ["b3", ("b3", 0, 0.64), ("b15", 0, 0.64), "b15"],
}


def hole_xy(h):
    col, row = int(h[1:]), ROWS.index(h[0])
    # Drawn j at the top, a at the bottom. The e-f gap is 0.3".
    y = Y0 + (9 - row) * P + (2 * P if row <= 4 else 0)
    return X0 + (col - 1) * P, y


def point(p):
    if isinstance(p, str):
        return hole_xy(p)
    x, y = hole_xy(p[0])
    return x + p[1] * P, y + p[2] * P


def board():
    s = Svg(1180, 1030)
    s.text(30, 38, "kasa-smartbulb-esp32: ElectroCookie mini layout", 22, weight="bold")
    s.text(30, 62, "Component side, to scale on the 0.1\" grid. Wires and resistors go on this side.",
           14, colour="#555")

    bx0, by0 = X0 - 2 * P, Y0 - int(1.45 * P)
    bw, bh = 20 * P, 15 * P
    s.add(f"<rect x='{bx0}' y='{by0}' width='{bw}' height='{bh}' rx='12' fill='#1d1f24'/>")
    for mx, my in ((0.5, 0.5), (19.5, 0.5), (0.5, 14.5), (19.5, 14.5)):
        s.add(f"<circle cx='{bx0+mx*P}' cy='{by0+my*P}' r='9' fill='#fff' stroke='#c9a640'"
              " stroke-width='2'/>")
    for col in range(1, 18):       # copper strips
        for top, bot in (("j", "f"), ("e", "a")):
            x, ya = hole_xy(f"{top}{col}")
            _, yb = hole_xy(f"{bot}{col}")
            s.add(f"<line x1='{x}' y1='{ya}' x2='{x}' y2='{yb}' stroke='#5e5026' stroke-width='18'"
                  " stroke-linecap='round'/>")
    for col in range(1, 18):
        for r in ROWS:
            x, y = hole_xy(f"{r}{col}")
            s.add(f"<circle cx='{x}' cy='{y}' r='8.5' fill='#d6b656'/>"
                  f"<circle cx='{x}' cy='{y}' r='4' fill='#1d1f24'/>")
        x, _ = hole_xy(f"j{col}")
        s.text(x, by0 + 24, str(col), 12, "middle", colour="#ddd")
        s.text(x, by0 + bh - 10, str(col), 12, "middle", colour="#ddd")
    for r in ROWS:
        _, y = hole_xy(f"{r}1")
        s.text(bx0 + 18, y + 5, r, 13, "middle", colour="#ddd")
        s.text(bx0 + bw - 18, y + 5, r, 13, "middle", colour="#ddd")

    # XIAO, 21 x 17.8 mm, pins in c1-c7 and g1-g7
    xa, yc = hole_xy("c1")
    xb, yg = hole_xy("g7")
    cx, cy = (xa + xb) / 2, (yc + yg) / 2
    w, h = 21 * MM, 17.8 * MM
    s.add(f"<rect x='{cx-w/2}' y='{cy-h/2}' width='{w}' height='{h}' rx='7' fill='#2b2b2b'"
          " fill-opacity='0.88' stroke='#bbb' stroke-width='1.5'/>")
    s.add(f"<rect x='{cx-w/2-1.2*MM}' y='{cy-4.5*MM}' width='{7.5*MM}' height='{9*MM}' rx='4'"
          " fill='#c8c8c8' stroke='#888'/>")
    s.text(cx - w / 2 + 2.6 * MM, cy + 5, "USB-C", 12, "middle", "bold", "#222")
    s.text(cx + 3 * MM, cy - 4, "XIAO ESP32C3", 14, "middle", "bold", "#fff")
    s.text(cx + 3 * MM, cy + 14, "component side up", 11, "middle", colour="#ddd")
    s.text(cx + 3 * MM, cy + 30, "antenna lead off this end →", 10, "middle", colour="#bbb")
    for hole, name in XIAO.items():
        x, y = hole_xy(hole)
        s.add(f"<rect x='{x-7}' y='{y-7}' width='14' height='14' fill='#e8c55a' stroke='#000'/>")
        s.text(x, y + (24 if hole[0] == "c" else -14), name, 11, "middle", "bold", "#fff")

    # J1 header at a9-a12
    x9, ya = hole_xy("a9")
    x12, _ = hole_xy("a12")
    s.add(f"<rect x='{x9-P/2+3}' y='{ya-P/2+8}' width='{x12-x9+P-6}' height='{P-16}' fill='#111'"
          " stroke='#999' rx='3'/>")
    for hole, name in J1.items():
        x, y = hole_xy(hole)
        s.add(f"<rect x='{x-5}' y='{y-5}' width='10' height='10' fill='#e8c55a'/>")
        s.text(x, by0 + bh + 22, name, 12, "middle", "bold")
    s.text((x9 + x12) / 2, by0 + bh + 42, "J1  I2C header (pin 1 = GND, col 9)", 12, "middle")

    # resistors
    for a, b, kind, label, _ in PARTS:
        if kind != "res":
            continue
        (xa, ya), (xb, yb) = hole_xy(a), hole_xy(b)
        dnp = "DNP" in label
        s.line([(xa, ya), (xb, yb)], "#c0c0c0", 3)
        mx, my = (xa + xb) / 2, (ya + yb) / 2
        rw, rh = (18, 52) if xa == xb else (max(20, abs(xb - xa) - 26), 16)
        s.add(f"<rect x='{mx-rw/2}' y='{my-rh/2}' width='{rw}' height='{rh}' rx='7'"
              f" fill='{'#e7d4a8' if not dnp else '#1d1f24'}' stroke='#8bc34a' stroke-width='2'"
              f"{' stroke-dasharray=\"4 3\"' if dnp else ''}/>")
        for hh in (a, b):
            s.dot(*hole_xy(hh), 4.5, "#c0c0c0")
    x, y = hole_xy("f16")
    s.text(x + 30, y + 20, "R1 R2 R3", 13, weight="bold", colour="#fff")
    s.text(x + 30, y + 37, "100k, cols 14–16", 11, colour="#ddd")
    s.text(x + 30, y + 53, "d to g", 11, colour="#ddd")
    x, y = hole_xy("d11")
    s.text(x, y - 18, "R5 d10–d12", 11, "middle", colour="#8bc34a")
    s.text(x, y + P + 24, "R4 c10–c11  (both 4.7k, DNP)", 11, "middle", colour="#8bc34a")

    # jumpers
    for a, b, kind, label, colour in PARTS:
        if kind != "wire":
            continue
        pts = [point(p) for p in ROUTES[(a, b)]]
        s.line(pts, "#000", 7)
        s.line(pts, colour, 4.5)
        for hh in (a, b):
            x, y = hole_xy(hh)
            s.add(f"<circle cx='{x}' cy='{y}' r='6' fill='{colour}' stroke='#fff' stroke-width='1.5'/>")

    # off-board leads
    for hole, (label, colour) in OFFBOARD.items():
        x, y = hole_xy(hole)
        if hole[0] == "a":
            end = by0 + bh + 30
            s.line([(x, y), (x, end)], "#000", 7)
            s.line([(x, y), (x, end)], colour, 4.5)
            s.text(x + 5, end + 8, label, 12, rotate=90)
        else:
            end = by0 - 30
            s.line([(x, y), (x, end)], "#000", 7)
            s.line([(x, y), (x, end)], colour, 4.5)
            s.text(x - 4, end - 8, label, 12)
        s.add(f"<circle cx='{x}' cy='{y}' r='6' fill='{colour}' stroke='#fff' stroke-width='1.5'/>")

    # legend and notes
    lx, ly = 30, 900
    items = [("#d4a017", "Encoder A (D1)"), ("#2e8b57", "Encoder B (D2)"), ("#1f6fd1", "Switch (D3)"),
             ("#e6731a", "SDA (D4)"), ("#8a3fb8", "SCL (D5)"), ("#d62728", "3V3"), ("#222222", "GND")]
    for i, (c, t) in enumerate(items):
        x, y = lx + (i % 4) * 190, ly + (i // 4) * 24
        s.line([(x, y), (x + 34, y)], "#000", 7)
        s.line([(x, y), (x + 34, y)], c, 4.5)
        s.text(x + 44, y + 5, t, 13)
    for i, t in enumerate([
        "Gold bars show the copper: a–e of each column are joined, and f–j. Rows aren't joined and there are no power rails.",
        "Wire ends sit in the holes shown; the runs between are drawn apart for clarity, and can cross freely on the board.",
        "Battery wires go from the XIAO's underside BAT pads to S1 and the cell, not to this board. Fit them before the XIAO.",
        "The XIAO covers the M3 hole at this end, so mount the board with the four corner M2 holes.",
    ]):
        s.text(30, 950 + 17 * i, t, 12, colour="#444")
    s.save(DOCS / "board-layout.svg")


if __name__ == "__main__":
    check()
    schematic()
    board()
