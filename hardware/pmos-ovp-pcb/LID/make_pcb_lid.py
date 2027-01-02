# Single-sided PCB for the v1.6 PMOS output switch + over-voltage sense.
# Coordinates in mm, top view, y DOWN (converted for Gerber). Copper on the bottom.
import sys, os
from shapely.geometry import Point, LineString, box, Polygon
from shapely.ops import unary_union
from shapely import affinity

BW, BH = 92.0, 72.0
CLR = 0.6          # copper-to-copper clearance for pours
TRK = 0.9          # signal track width
OUT = sys.argv[1]

pads = []      # (name, net, x, y, shape, w, h, drill)
tracks = []    # (net, [(x,y)...], width)
pours = []     # (net, polygon)
silk = []      # ("line", [(x,y)..], w) / ("text", x, y, s, size, anchor) / ("circle", x,y,r)
holes = []     # non-plated mounting holes (x, y, d)

def pad(name, net, x, y, d=2.2, drill=0.8, shape="round", h=None):
    pads.append((name, net, x, y, shape, d, h or d, drill))
def trk(net, pts, w=TRK): tracks.append((net, pts, w))

def res(ref, val, n1, n2, x, y1, pitch, drill=0.8, d=2.2, body=(2.6, 6.5)):
    y2 = y1 + pitch
    pad(ref+".1", n1, x, y1, d, drill); pad(ref+".2", n2, x, y2, d, drill)
    bw, bl = body; m = (y1+y2)/2
    silk.append(("rect", x-bw/2, m-bl/2, x+bw/2, m+bl/2))
    silk.append(("line", [(x, y1+1.4), (x, m-bl/2)], 0.2)); silk.append(("line", [(x, m+bl/2), (x, y2-1.4)], 0.2))
    silk.append(("text", x+bw/2+0.6, m-1.6, ref, 1.3, "la")); silk.append(("text", x+bw/2+0.6, m+0.2, val, 1.1, "la"))

# ---------------- LID VERSION: hangs under the rear lid, parts side up, top edge to the rear.
# MOSFETs lie flat on a 3 mm aluminium plate (x 13-57, y -2..15), legs bent down into a row at y 20.
ROW = 20.0
T1 = [20.0, 22.54, 25.08]; T2 = [45.0, 47.54, 50.08]
PLATE = (13.0, -2.0, 57.0, 15.0)
out_poly = box(3, 3, 62, 16.5)
for x in (T1[1], T2[1]):
    out_poly = out_poly.union(box(x-0.95, 16.0, x+0.95, ROW))
pours.append(("OUT", out_poly))
dcp = box(3, 23.2, 66, 41.5)
for x in (T1[2], T2[2]):
    dcp = dcp.union(box(x-0.95, ROW, x+0.95, 23.6))
pours.append(("DCP", dcp))
# heavy-wire solder pads (2.5 mm2 wire), no bolts
pad("J1", "OUT", 7.5, 9.5, 6.5, 2.5)
pad("J2", "DCP", 7.5, 37.0, 6.5, 2.5)
for ref, xs, gnet in (("T1", T1, "G1"), ("T2", T2, "G2")):
    for pin, (x, net) in enumerate(zip(xs, (gnet, "OUT", "DCP")), 1):
        pad(f"{ref}.{pin}", net, x, ROW, 1.8, 1.2, "oval", 3.2)
    c = xs[1]
    silk.append(("rect", c-5.1, 0.6, c+5.1, 15.0))                 # body + tab lying flat
    silk.append(("line", [(c-5.1, 6.6), (c+5.1, 6.6)], 0.2))      # tab / body edge
    silk.append(("circle_o", c, 3.4, 1.8))                         # tab hole
    silk.append(("text", c, 11.0, ref, 1.4, "mm"))
    silk.append(("text", xs[0], ROW+2.3, "G", 1.0, "ma"))
    silk.append(("text", xs[2], ROW+2.3, "S", 1.0, "ma"))
silk.append(("dash", PLATE[0], 0.4, PLATE[2], PLATE[3]))
silk.append(("text", 35.0, 0.9, "3 mm Al plate", 0.9, "ma"))
cuts = []
# both gate resistors bridge the DC+ pour (pad A in a notch next to the gate pin)
for ref, gx_, gnet in (("R4", T1[0], "G1"), ("R5", T2[0], "G2")):
    res(ref, "22R", gnet, "G", gx_, 26.5, 17.78)
    trk(gnet, [(gx_, ROW), (gx_, 26.5)])
    cuts.append(box(gx_-2.6, 22.0, gx_+2.6, 29.2))
dcp_cut = unary_union(cuts)
# zener + 2k2 from the DC+ pour to the gate node
pad("D1.K", "DCP", 30.0, 37.0); pad("D1.A", "G", 30.0, 47.2)
silk.append(("rect", 28.9, 39.3, 31.1, 44.9)); silk.append(("line", [(28.9, 40.2), (31.1, 40.2)], 0.4))
silk.append(("text", 31.8, 40.2, "D1", 1.3, "la")); silk.append(("text", 31.8, 42.0, "12V", 1.1, "la"))
res("R2", "2k2", "DCP", "G", 36.0, 37.0, 10.16)
trk("G", [(20.0, 44.28), (20.0, 47.2), (45.0, 47.2), (45.0, 44.28)], 1.0)
trk("G", [(41.0, 47.2), (41.0, 50.5)], 1.0)
# R3 6k8 1 W lying along y 50.5
pad("R3.1", "G", 41.0, 50.5, 2.4, 1.0); pad("R3.2", "C", 56.24, 50.5, 2.4, 1.0)
silk.append(("rect", 43.9, 48.7, 53.4, 52.3)); silk.append(("text", 48.6, 48.1, "R3 6k8 1W", 1.1, "md"))
# opto, normal orientation: pin 1 top left
OX, OY = 52.0, 57.0
opto = {"1": ("A", OX, OY), "2": ("K", OX, OY+2.54), "4": ("C", OX+7.62, OY), "3": ("GND", OX+7.62, OY+2.54)}
for pn, (net, x, y) in opto.items():
    pad("IC1."+pn, net, x, y, 1.8, 0.8)
silk.append(("rect", OX+1.2, OY-1.6, OX+6.42, OY+4.14))
silk.append(("circle", OX+2.0, OY-0.8, 0.35))
silk.append(("text", OX+3.81, OY+5.9, "IC1", 1.3, "ma"))
trk("C", [(56.24, 50.5), (OX+7.62, 50.5), (OX+7.62, OY)])
# J3: solder pads for the CYD wires, bottom left (cable leaves forward)
J3 = [("3V3", "3V3", 6.0), ("IO17", "K", 9.5), ("GND", "GND", 13.0), ("IO35", "SNS", 16.5)]
JY = 67.0
for i, (lbl, net, x) in enumerate(J3):
    pad("J3."+lbl, net, x, JY, 2.2, 1.0, "square" if i == 0 else "round")
    silk.append(("text", x, JY-2.0, str(i+1), 1.0, "md"))
silk.append(("text", 31.0, 64.6, "J3 to CYD:", 1.0, "la"))
silk.append(("text", 31.0, 66.4, "1 3V3  2 IO17  3 GND  4 IO35", 1.0, "la"))
# R1 220R in the 3V3 line
pad("R1.1", "3V3", 30.0, 57.0); pad("R1.2", "A", 42.7, 57.0)
silk.append(("rect", 33.1, 55.7, 39.6, 58.3)); silk.append(("text", 36.35, 55.1, "R1 220R", 1.1, "md"))
trk("3V3", [(6.0, JY), (6.0, 57.0), (30.0, 57.0)])
trk("A", [(42.7, 57.0), (OX, OY)])
trk("K", [(9.5, JY), (9.5, 59.54), (OX, OY+2.54)])
trk("GND", [(13.0, JY), (13.0, 61.6), (OX+7.62, 61.6), (OX+7.62, OY+2.54)], 1.0)
trk("GND", [(OX+7.62, OY+2.54), (74.0, OY+2.54), (80.0, OY+2.54), (80.0, 59.86)], 1.0)
trk("GND", [(74.0, 54.78), (74.0, OY+2.54)], 1.0)
# sense divider
res("R6", "100k", "DCP", "SNS", 64.0, 37.0, 12.7)
res("R7", "3k9", "SNS", "GND", 80.0, 49.7, 10.16)
pad("C1.1", "SNS", 74.0, 49.7); pad("C1.2", "GND", 74.0, 54.78)
silk.append(("rect", 72.7, 51.1, 75.3, 53.4)); silk.append(("text", 71.9, 51.3, "C1", 1.3, "ra")); silk.append(("text", 71.9, 53.1, "10n", 1.1, "ra"))
trk("SNS", [(64.0, 49.7), (84.5, 49.7), (84.5, 70.2), (16.5, 70.2), (16.5, JY)])
for (x, y) in ((88.0, 4.5), (4.0, 48.0), (25.0, 66.0), (88.5, 60.5)):
    holes.append((x, y, 3.2))
silk.append(("text", 7.5, 14.0, "OUT+", 1.4, "ma"))
silk.append(("text", 7.5, 31.8, "DC+ IN", 1.4, "md"))
silk.append(("text", 66, 8.0, "Flatpack2 CYD", 1.6, "la"))
silk.append(("text", 66, 10.6, "PMOS switch + OVP sense", 1.2, "la"))
silk.append(("text", 66, 12.7, "LID version  v1.6  G4XAT", 1.0, "la"))
silk.append(("text", 66, 14.6, "top edge to the rear", 1.0, "la"))

# ---------------- build copper per net
def pad_geom(p):
    _, _, x, y, shape, w, h, _ = p
    if shape == "round": return Point(x, y).buffer(w/2, 32)
    if shape == "square": return box(x-w/2, y-h/2, x+w/2, y+h/2)
    # oval (vertical)
    r = w/2
    return LineString([(x, y-h/2+r), (x, y+h/2-r)]).buffer(r, 32)
def trk_geom(t): return LineString(t[1]).buffer(t[2]/2, 16)

nets = {}
for p in pads: nets.setdefault(p[1], []).append(pad_geom(p))
for t in tracks: nets.setdefault(t[0], []).append(trk_geom(t))
small = {n: unary_union(g) for n, g in nets.items()}
copper = {}
for n, g in small.items(): copper[n] = g
for n, poly in pours:
    others = unary_union([g for m, g in small.items() if m != n]).buffer(CLR, 16)
    poly = poly.difference(others)
    if n == "DCP": poly = poly.difference(dcp_cut)
    copper[n] = unary_union([copper.get(n, Point(0,0).buffer(0)), poly])

# ---------------- checks
board = box(0, 0, BW, BH)
errs = []
names = list(copper)
for i in range(len(names)):
    for j in range(i+1, len(names)):
        d = copper[names[i]].distance(copper[names[j]])
        if d < 0.45: errs.append(f"clearance {names[i]}-{names[j]} = {d:.2f} mm")
for n, g in copper.items():
    if not board.buffer(-0.5).contains(g): errs.append(f"{n} too close to board edge")
    parts = [g] if g.geom_type == "Polygon" else list(g.geoms)
    if len(parts) != 1: errs.append(f"net {n} is in {len(parts)} pieces")
for (x, y, dd) in holes:
    for n, g in copper.items():
        if g.distance(Point(x, y)) < dd/2 + 1.0: errs.append(f"hole {x},{y} near {n}")
for p in pads:
    for (x, y, dd) in holes:
        if ((p[2]-x)**2 + (p[3]-y)**2) ** 0.5 < 5.0: errs.append(f"pad {p[0]} within 5 mm of post {x},{y}")
    if PLATE[0]-1 < p[2] < PLATE[2]+1 and p[3] < PLATE[3]+1: errs.append(f"pad {p[0]} under the Al plate")
expect = {"OUT": {"J1", "T1.2", "T2.2"}, "DCP": {"J2", "T1.3", "T2.3", "D1.K", "R2.1", "R6.1"},
          "G": {"D1.A", "R2.2", "R3.1", "R4.2", "R5.2"}, "G1": {"T1.1", "R4.1"}, "G2": {"T2.1", "R5.1"},
          "C": {"R3.2", "IC1.4"}, "GND": {"IC1.3", "R7.2", "C1.2", "J3.GND"}, "SNS": {"R6.2", "R7.1", "C1.1", "J3.IO35"},
          "3V3": {"J3.3V3", "R1.1"}, "A": {"R1.2", "IC1.1"}, "K": {"IC1.2", "J3.IO17"}}
for n, refs in expect.items():
    got = {p[0] for p in pads if p[1] == n}
    if got != refs: errs.append(f"net {n}: pads {sorted(got)} expected {sorted(refs)}")
    for p in pads:
        if p[1] == n and not copper[n].contains(Point(p[2], p[3])): errs.append(f"pad {p[0]} not on {n}")
print("\n".join(errs) if errs else "DRC OK: all nets single pieces, clearances >= 0.45 mm")
print("min clearances:", sorted(((copper[a].distance(copper[b]), a, b) for i, a in enumerate(names) for b in names[i+1:]))[:4])

# ---------------- Gerber
os.makedirs(OUT, exist_ok=True)
def gx(x): return int(round(x*1e6))
def gy(y): return int(round((BH-y)*1e6))
def ghead(f, func):
    f.write("%TF.GenerationSoftware,Claude,pcb.py,1.0*%\n%TF.FileFunction," + func + "*%\n%FSLAX46Y46*%\n%MOMM*%\nG01*\n")
def region(f, ring):
    pts = list(ring.coords)
    f.write("G36*\n"); f.write(f"X{gx(pts[0][0])}Y{gy(pts[0][1])}D02*\n")
    for x, y in pts[1:]: f.write(f"X{gx(x)}Y{gy(y)}D01*\n")
    f.write("G37*\n")
def polys(g): return [g] if g.geom_type == "Polygon" else list(g.geoms)
with open(f"{OUT}/pmos-ovp-LID-B_Cu.gbl", "w") as f:
    ghead(f, "Copper,L1,Bot")
    allp = [p for n in copper for p in polys(copper[n])]
    for p in allp:
        f.write("%LPD*%\n"); region(f, p.exterior)
        if p.interiors:
            f.write("%LPC*%\n")
            for r in p.interiors: region(f, r)
    # redraw anything lying inside a hole of another polygon
    f.write("%LPD*%\n")
    for p in allp:
        for q in allp:
            if q is not p and any(Polygon(r).contains(q) for r in p.interiors): region(f, q.exterior)
    f.write("M02*\n")
def mask_geom():
    return unary_union([pad_geom(p).buffer(0.1) for p in pads])
with open(f"{OUT}/pmos-ovp-LID-B_Mask.gbs", "w") as f:
    ghead(f, "Soldermask,Bot"); f.write("%LPD*%\n")
    for p in polys(mask_geom()): region(f, p.exterior)
    # leave the high-current pours bare so they can be tinned / have wire soldered on
    for n in ("OUT", "DCP"):
        for p in polys(copper[n].buffer(-0.3)): region(f, p.exterior)
    f.write("M02*\n")
with open(f"{OUT}/pmos-ovp-LID-Edge_Cuts.gm1", "w") as f:
    ghead(f, "Profile,NP"); f.write("%ADD10C,0.150*%\nD10*\n")
    pts = [(0,0),(BW,0),(BW,BH),(0,BH),(0,0)]
    f.write(f"X{gx(0)}Y{gy(0)}D02*\n")
    for x, y in pts[1:]: f.write(f"X{gx(x)}Y{gy(y)}D01*\n")
    f.write("M02*\n")
from matplotlib.textpath import TextPath
from matplotlib.font_manager import FontProperties
def text_polys(x, y, t, size, an, bold):
    fp = FontProperties(fname="/usr/share/fonts/truetype/liberation/LiberationSans-%s.ttf" % ("Bold" if bold else "Regular"))
    tp = TextPath((0, 0), t, size=size, prop=fp)
    rings = [Polygon(r) for r in tp.to_polygons() if len(r) > 2]
    # even-odd: build glyphs by xor
    g = Point(0,0).buffer(0)
    for r in rings: g = g.symmetric_difference(r.buffer(0))
    minx, miny, maxx, maxy = g.bounds if not g.is_empty else (0,0,0,0)
    w = maxx - minx
    dx = {"l": 0, "m": -w/2, "r": -w}[an[0]] - minx
    # PIL anchors: a = ascender top, d = descender/baseline-ish; approximate with cap height
    capH = size*0.72
    dy = {"a": -capH, "d": 0, "m": -capH/2}[an[1]]
    g = affinity.translate(g, dx, dy)
    g = affinity.scale(g, 1, -1, origin=(0, 0))
    g = affinity.translate(g, x, y)
    return [p for p in polys(g) if p.area > 0.0005]
# silk as Gerber: lines/rects/circles; text rendered as strokes via a tiny Hershey-like font is overkill:
# draw text from the PIL raster instead (vectorised as small squares would be huge), so keep text in PNG/PDF only,
# and put only outlines + refs as stroked lines in the Gerber silk.
with open(f"{OUT}/pmos-ovp-LID-F_SilkS.gto", "w") as f:
    ghead(f, "Legend,Top"); f.write("%ADD10C,0.200*%\nD10*\n")
    for s in silk:
        if s[0] == "rect":
            _, x1, y1, x2, y2 = s; pts = [(x1,y1),(x2,y1),(x2,y2),(x1,y2),(x1,y1)]
        elif s[0] == "line": pts = s[1]
        elif s[0] in ("circle", "circle_o"):
            _, x, y, r = s; pts = list(Point(x, y).buffer(r, 8).exterior.coords)
        elif s[0] == "dash":
            _, x1, y1, x2, y2 = s
            for (a_, b_) in [((x1,y1),(x2,y1)), ((x2,y1),(x2,y2)), ((x2,y2),(x1,y2)), ((x1,y2),(x1,y1))]:
                L = ((b_[0]-a_[0])**2 + (b_[1]-a_[1])**2) ** 0.5; n = max(2, int(L/1.5))
                for k in range(0, n, 2):
                    p0 = (a_[0]+(b_[0]-a_[0])*k/n, a_[1]+(b_[1]-a_[1])*k/n); p1 = (a_[0]+(b_[0]-a_[0])*(k+1)/n, a_[1]+(b_[1]-a_[1])*(k+1)/n)
                    f.write(f"X{gx(p0[0])}Y{gy(p0[1])}D02*\nX{gx(p1[0])}Y{gy(p1[1])}D01*\n")
            continue
        elif s[0] == "text":
            _, x, y, t, sz, an = s
            for poly in text_polys(x, y, t, sz*1.35, an, sz >= 1.3):
                f.write("%LPD*%\n"); region(f, poly.exterior)
                if poly.interiors:
                    f.write("%LPC*%\n")
                    for r in poly.interiors: region(f, r)
                    f.write("%LPD*%\n")
            continue
        else: continue
        f.write(f"X{gx(pts[0][0])}Y{gy(pts[0][1])}D02*\n")
        for x, y in pts[1:]: f.write(f"X{gx(x)}Y{gy(y)}D01*\n")
    f.write("M02*\n")
# Excellon drill
tools = sorted({p[7] for p in pads} | {h[2] for h in holes})
with open(f"{OUT}/pmos-ovp-LID.drl", "w") as f:
    f.write("M48\nMETRIC,TZ\n")
    for i, d in enumerate(tools, 1): f.write(f"T{i}C{d:.3f}\n")
    f.write("%\nG90\nG05\n")
    for i, d in enumerate(tools, 1):
        f.write(f"T{i}\n")
        for p in pads:
            if p[7] == d: f.write(f"X{p[2]:.3f}Y{BH-p[3]:.3f}\n")
        for h in holes:
            if h[2] == d: f.write(f"X{h[0]:.3f}Y{BH-h[1]:.3f}\n")
    f.write("T0\nM30\n")

# ---------------- images
from PIL import Image, ImageDraw, ImageFont
FN = "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"
FB = "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf"
def raster(dpi, what):
    s = dpi/25.4; m = 6.0
    W, H = int((BW+2*m)*s), int((BH+2*m)*s + (10*s if what == "toner" else 0))
    im = Image.new("RGB", (W, H), "white"); d = ImageDraw.Draw(im)
    P = lambda x, y: ((x+m)*s, (y+m)*s)
    def fillpoly(g, col):
        for p in polys(g):
            d.polygon([P(*c) for c in p.exterior.coords], fill=col)
            for r in p.interiors: d.polygon([P(*c) for c in r.coords], fill="white")
    if what == "toner":
        for n in copper: fillpoly(copper[n], "black")
        for p in pads: 
            r = max(0.35, p[7]*0.35); d.ellipse([P(p[2]-r, p[3]-r), P(p[2]+r, p[3]+r)], fill="white")  # drill guides
        d.rectangle([P(0,0), P(BW,BH)], outline="black", width=max(1,int(0.15*s)))
        for (x,y,dd) in holes:
            d.ellipse([P(x-dd/2,y-dd/2), P(x+dd/2,y+dd/2)], outline="black", width=max(1,int(0.15*s)))
            d.ellipse([P(x-0.4,y-0.4), P(x+0.4,y+0.4)], fill="black")
        # 50 mm scale bar and notes
        y0 = BH + 6
        d.line([P(0, y0), P(50, y0)], fill="black", width=int(0.4*s))
        for x in (0, 10, 20, 30, 40, 50): d.line([P(x, y0-1.2), P(x, y0+0.2)], fill="black", width=int(0.3*s))
        f2 = ImageFont.truetype(FN, int(2.0*s))
        d.text(P(53, y0-2.2), "50 mm: measure it before etching.", fill="black", font=f2)
        d.text(P(0, y0+1.6), "Print at 100 %, not mirrored. Printed side against the copper.", fill="black", font=f2)
        return im
    # placement view: faint copper, white pads, silk in black
    for n in copper: fillpoly(copper[n], (225, 190, 150) if n not in ("OUT", "DCP") else (235, 205, 170))
    for p in pads:
        g = pad_geom(p); fillpoly(g, (200, 160, 110))
        r = p[7]/2; d.ellipse([P(p[2]-r, p[3]-r), P(p[2]+r, p[3]+r)], fill="white")
    d.rectangle([P(0,0), P(BW,BH)], outline=(0, 90, 0), width=int(0.4*s))
    for (x,y,dd) in holes:
        d.ellipse([P(x-dd/2,y-dd/2), P(x+dd/2,y+dd/2)], outline="black", width=int(0.25*s))
    for sobj in silk:
        k = sobj[0]
        if k == "rect": d.rectangle([P(sobj[1], sobj[2]), P(sobj[3], sobj[4])], outline="black", width=int(0.25*s))
        elif k == "line": d.line([P(*c) for c in sobj[1]], fill="black", width=max(1, int(sobj[2]*s)))
        elif k == "circle":
            _, x, y, r = sobj; d.ellipse([P(x-r,y-r), P(x+r,y+r)], fill="black")
        elif k == "circle_o":
            _, x, y, r = sobj; d.ellipse([P(x-r,y-r), P(x+r,y+r)], outline="black", width=int(0.25*s))
        elif k == "dash":
            _, x1, y1, x2, y2 = sobj
            for (a_, b_) in [((x1,y1),(x2,y1)), ((x2,y1),(x2,y2)), ((x2,y2),(x1,y2)), ((x1,y2),(x1,y1))]:
                L = ((b_[0]-a_[0])**2 + (b_[1]-a_[1])**2) ** 0.5; n = max(2, int(L/1.5))
                for kk in range(0, n, 2):
                    d.line([P(a_[0]+(b_[0]-a_[0])*kk/n, a_[1]+(b_[1]-a_[1])*kk/n), P(a_[0]+(b_[0]-a_[0])*(kk+1)/n, a_[1]+(b_[1]-a_[1])*(kk+1)/n)], fill="black", width=int(0.25*s))
        elif k == "text":
            _, x, y, t, sz, an = sobj
            d.text(P(x, y), t, fill="black", font=ImageFont.truetype(FB if sz >= 1.3 else FN, int(sz*1.35*s)), anchor=an)
    return im
t = raster(600, "toner"); t.save(f"{OUT}/pmos-ovp-LID-copper-1to1.pdf", resolution=600.0); t.save(f"{OUT}/pmos-ovp-LID-copper-1to1-600dpi.png", dpi=(600,600))
pl = raster(300, "place"); pl.save(f"{OUT}/pmos-ovp-LID-parts-placement.png")
print("written", OUT)
