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

# ---------------- high-current pours
# OUT pour (drains) along the top, DC+ pour (sources) below the MOSFET row
ROW = 18.0
T1 = [20.0, 22.54, 25.08]; T2 = [45.0, 47.54, 50.08]
out_poly = box(3, 3, 62, 14.6)
for x in (T1[1], T2[1]):
    out_poly = out_poly.union(box(x-0.95, 14.0, x+0.95, ROW))
pours.append(("OUT", out_poly))
dcp = box(15.5, 21.2, 88.5, 34.0)
for x in (T1[2], T2[2]):
    dcp = dcp.union(box(x-0.95, ROW, x+0.95, 21.6))
pours.append(("DCP", dcp))

# terminals (M4 bolt / ring lug or solder a heavy wire)
pad("J1", "OUT", 9.0, 8.8, 9.0, 4.3)
pad("J2", "DCP", 83.5, 27.6, 9.0, 4.3)

# MOSFETs standing up, G D S
for ref, xs, gnet in (("T1", T1, "G1"), ("T2", T2, "G2")):
    for pin, (x, net) in enumerate(zip(xs, (gnet, "OUT", "DCP")), 1):
        pad(f"{ref}.{pin}", net, x, ROW, 1.8, 1.2, "oval", 3.2)
    silk.append(("rect", xs[0]-3.6, ROW-4.6, xs[2]+3.6, ROW-2.6))   # body outline (tab side up)
    silk.append(("line", [(xs[0]-3.6, ROW-3.3), (xs[2]+3.6, ROW-3.3)], 0.2))
    silk.append(("text", xs[1], ROW+2.3, ref, 1.3, "ma"))
    silk.append(("text", xs[0], ROW+2.3, "G", 1.0, "ma"))
    silk.append(("text", xs[2], ROW+2.3, "S", 1.0, "ma"))

# T2 gate -> R5 (R5 bridges the DC+ pour, so no wire link is needed)
res("R5", "22R", "G2", "G", 45.0, 24.6, 12.7)
trk("G2", [(45.0, ROW), (45.0, 24.6)])
dcp_cut = box(45.0-2.6, 20.0, 45.0+2.6, 27.2)       # notch round the G2 track and R5 pad
# T1 gate -> R4
res("R4", "22R", "G1", "G", 10.5, 22.2, 12.7)
trk("G1", [(T1[0], ROW), (T1[0]-1.6, ROW+1.6), (10.5, ROW+1.6), (10.5, 22.2)])

# zener + 2k2 from DC+ (pour) to the gate node
pad("D1.K", "DCP", 30.0, 31.0); pad("D1.A", "G", 30.0, 41.2)
silk.append(("rect", 28.9, 33.3, 31.1, 38.9)); silk.append(("line", [(28.9, 34.2), (31.1, 34.2)], 0.4))
silk.append(("text", 31.8, 34.2, "D1", 1.3, "la")); silk.append(("text", 31.8, 36.0, "12V", 1.1, "la"))
res("R2", "2k2", "DCP", "G", 37.0, 31.0, 10.16)
# gate node
trk("G", [(10.5, 34.9), (10.5, 41.2), (45.0, 41.2)], 1.0)
trk("G", [(45.0, 37.3), (45.0, 41.2)], 1.0)
trk("G", [(40.5, 41.2), (40.5, 44.0)], 1.0)
# R3 6k8 1 W, gate node -> opto collector
res("R3", "6k8 1W", "G", "C", 40.5, 44.0, 15.24, drill=1.0, d=2.4, body=(3.6, 9.5))
# Opto IC1 (TLP785 GB / SFH617A-3), DIP-4 turned 180 deg: pin 1 bottom right
OX, OY = 46.0, 58.0
opto = {"3": ("GND", OX, OY), "4": ("C", OX, OY+2.54), "2": ("K", OX+7.62, OY), "1": ("A", OX+7.62, OY+2.54)}
for pn, (net, x, y) in opto.items():
    pad("IC1."+pn, net, x, y, 1.8, 0.8)
silk.append(("rect", OX+1.2, OY-1.6, OX+6.42, OY+4.14))
silk.append(("circle", OX+5.6, OY+3.3, 0.35))                  # pin-1 dot
silk.append(("text", OX+3.81, OY-2.2, "IC1", 1.3, "md"))
trk("C", [(40.5, 59.24), (41.6, 60.54), (OX, 60.54)])
# connector J3 to the CYD: 3V3, IO17, GND, IO35 (2.54 mm header / JST)
CX, CY = 62.46, 64.6
conn = [("3V3", "3V3"), ("IO17", "K"), ("GND", "GND"), ("IO35", "SNS")]
for i, (lbl, net) in enumerate(conn):
    pad("J3."+lbl, net, CX+2.54*i, CY, 1.9, 1.0, "square" if i == 0 else "round")
    silk.append(("text", CX+2.54*i, CY-2.0, str(i+1), 1.0, "md"))
silk.append(("rect", CX-1.5, CY-1.5, CX+2.54*3+1.5, CY+1.5))
silk.append(("text", CX+3.81, CY-4.6, "J3 to CYD", 1.1, "md"))
silk.append(("text", 74.2, 63.9, "1 3V3  2 IO17", 1.0, "la"))
silk.append(("text", 74.2, 65.7, "3 GND  4 IO35", 1.0, "la"))
# R1 220R, 3V3 -> opto anode
res_y = 68.0
pad("R1.1", "3V3", 57.0, res_y); pad("R1.2", "A", 44.3, res_y)
silk.append(("rect", 47.4, res_y-1.3, 53.9, res_y+1.3))
silk.append(("text", 50.65, res_y-1.9, "R1 220R", 1.1, "md"))
trk("3V3", [(CX, CY), (CX, 66.6), (60.9, res_y), (57.0, res_y)])
trk("A", [(44.3, res_y), (44.3, 64.2), (OX+7.62-1.4, 64.2), (OX+7.62, 62.8), (OX+7.62, OY+2.54)])
trk("K", [(CX+2.54, CY), (CX+2.54, OY), (OX+7.62, OY)])
# GND: opto emitter over the top of the opto, down to J3; then under J3 to R7/C1
trk("GND", [(OX, OY), (OX, 55.0), (CX+5.08, 55.0), (CX+5.08, CY)], 1.0)
trk("GND", [(CX+5.08, CY), (CX+5.08, 69.4), (84.5, 69.4), (84.5, 56.16)], 1.0)
trk("GND", [(76.0, 51.08), (76.0, 69.4)], 1.0)
# sense divider: R6 from the DC+ pour, R7 + C1 to GND, to IO35
res("R6", "100k", "DCP", "SNS", 79.5, 31.0, 12.7)
res("R7", "3k9", "SNS", "GND", 84.5, 46.0, 10.16)
pad("C1.1", "SNS", 76.0, 46.0); pad("C1.2", "GND", 76.0, 51.08)
silk.append(("rect", 74.7, 47.4, 77.3, 49.7)); silk.append(("text", 73.9, 47.6, "C1", 1.3, "ra")); silk.append(("text", 73.9, 49.4, "10n", 1.1, "ra"))
trk("SNS", [(79.5, 43.7), (79.5, 46.0)])
trk("SNS", [(CX+7.62, CY), (CX+7.62, 46.0), (84.5, 46.0)])

# mounting holes M3
for (x, y) in ((88.0, 4.5), (4.0, 48.0), (25.0, 66.0), (88.5, 60.5)):
    holes.append((x, y, 3.2))

# terminal labels / notes on the silk
silk.append(("text", 9.0, 14.2, "OUT +", 1.6, "ma"))
silk.append(("text", 83.5, 19.4, "DC+ IN", 1.6, "md"))
silk.append(("text", 5, 53.5, "Flatpack2 CYD", 1.6, "la"))
silk.append(("text", 5, 56.0, "PMOS switch + OVP sense", 1.2, "la"))
silk.append(("text", 5, 58.0, "UPRIGHT version  v1.6  G4XAT", 1.0, "la"))
silk.append(("text", 38, 8.8, "heatsink behind T1/T2 (tabs = OUT, insulate)", 1.0, "ma"))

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
with open(f"{OUT}/pmos-ovp-UPRIGHT-B_Cu.gbl", "w") as f:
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
with open(f"{OUT}/pmos-ovp-UPRIGHT-B_Mask.gbs", "w") as f:
    ghead(f, "Soldermask,Bot"); f.write("%LPD*%\n")
    for p in polys(mask_geom()): region(f, p.exterior)
    # leave the high-current pours bare so they can be tinned / have wire soldered on
    for n in ("OUT", "DCP"):
        for p in polys(copper[n].buffer(-0.3)): region(f, p.exterior)
    f.write("M02*\n")
with open(f"{OUT}/pmos-ovp-UPRIGHT-Edge_Cuts.gm1", "w") as f:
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
with open(f"{OUT}/pmos-ovp-UPRIGHT-F_SilkS.gto", "w") as f:
    ghead(f, "Legend,Top"); f.write("%ADD10C,0.200*%\nD10*\n")
    for s in silk:
        if s[0] == "rect":
            _, x1, y1, x2, y2 = s; pts = [(x1,y1),(x2,y1),(x2,y2),(x1,y2),(x1,y1)]
        elif s[0] == "line": pts = s[1]
        elif s[0] == "circle":
            _, x, y, r = s; pts = list(Point(x, y).buffer(r, 8).exterior.coords)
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
with open(f"{OUT}/pmos-ovp-UPRIGHT.drl", "w") as f:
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
        elif k == "text":
            _, x, y, t, sz, an = sobj
            d.text(P(x, y), t, fill="black", font=ImageFont.truetype(FB if sz >= 1.3 else FN, int(sz*1.35*s)), anchor=an)
    return im
t = raster(600, "toner"); t.save(f"{OUT}/pmos-ovp-UPRIGHT-copper-1to1.pdf", resolution=600.0); t.save(f"{OUT}/pmos-ovp-UPRIGHT-copper-1to1-600dpi.png", dpi=(600,600))
pl = raster(300, "place"); pl.save(f"{OUT}/pmos-ovp-UPRIGHT-parts-placement.png")
print("written", OUT)
