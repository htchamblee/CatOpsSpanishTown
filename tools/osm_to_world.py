#!/usr/bin/env python3
"""Convert an OpenStreetMap extract of Spanish Town into src/osm_spanishtown.inc.

    curl -o spanishtown.osm "https://api.openstreetmap.org/api/0.6/map?bbox=-91.1920,30.4490,-91.1770,30.4585"
    python3 tools/osm_to_world.py spanishtown.osm src/osm_spanishtown.inc

(The Capitol grounds go to osm_capitol.inc in the same directory.)

Map data (c) OpenStreetMap contributors, ODbL 1.0 - https://www.openstreetmap.org/copyright

The game straightens Spanish Town's street grid: every street becomes an exact
north-south or east-west line. Real streets are a few degrees off and not quite
parallel, so instead of one rotation the extract is "rubber-sheeted": each point
is placed by interpolating between the street centrelines on either side of it,
and each of those centrelines has a fixed game coordinate. The hand-tuned N 8th
block (Bungalow Ln to N 9th, Spanish Town Rd to North St) keeps its own data in
world.cpp; this tool only emits what lies outside it.

It also emits the Capitol grounds north and west of Spanish Town (the State
Capitol, its garden, Veterans Memorial Park and the south shore of Capitol Lake)
as free-form data: road and path polylines, lake triangles and collider
rectangles, footprints, parks and parking lots. That region lies outside the
street-grid region, so adding it changes nothing in the Spanish Town arrays.

Game frame: +x east, +z south, metres; N 8th centreline x = 0, Spanish Town Rd
centreline z = 0, North St centreline z = 228. Requires: shapely >= 2.1.
"""
import math, sys, xml.etree.ElementTree as ET
import shapely
from shapely.geometry import LineString, MultiLineString, Polygon, Point, box
from shapely.ops import unary_union

SRC, OUT = sys.argv[1], sys.argv[2]
LAT0 = 30.4549

# ---- game constants (mirror world.h) ----
BLOCK_LEN = 228.0
NINTH_X, LANE_X, LUCILLA_Z = 78.5, -50.2, 88.8
I110_WEST = 100.0
# Region generated from OSM; the hand-tuned block inside HAND is skipped.
BBOX = (-420.0, -250.0, I110_WEST, 290.0)                 # x0, z0, x1, z1
HAND = (LANE_X - 2.5, 4.0, I110_WEST, BLOCK_LEN - 5.0)

root = ET.parse(SRC).getroot()
nodes = {n.get('id'): n for n in root.iter('node')}
def en(n):
    lat, lon = float(n.get('lat')), float(n.get('lon'))
    return ((lon + 91.182) * math.cos(math.radians(LAT0)) * math.pi / 180 * 6371000, (lat - LAT0) * math.pi / 180 * 6371000)
ways = []
for w in root.iter('way'):
    tags = {t.get('k'): t.get('v') for t in w.iter('tag')}
    pts = [en(nodes[nd.get('ref')]) for nd in w.iter('nd') if nd.get('ref') in nodes]
    if len(pts) >= 2: ways.append((tags, pts))
ROADS = ('residential', 'secondary', 'tertiary', 'primary', 'unclassified')
def street(name):
    return unary_union([LineString(p) for t, p in ways if t.get('name') == name and t.get('highway') in ROADS])

# ---- control lines --------------------------------------------------------
def fn_from(geom, along_y):
    """Piecewise-linear function of y (for N-S lines) or of x (E-W lines), clamped at the ends."""
    segs = []
    for g in (geom.geoms if hasattr(geom, 'geoms') else [geom]):
        c = list(g.coords)
        for a, b in zip(c, c[1:]):
            if along_y and abs(b[1] - a[1]) > abs(b[0] - a[0]): segs.append((a, b))
            if not along_y and abs(b[0] - a[0]) > abs(b[1] - a[1]): segs.append((a, b))
    pts = sorted({(p[1], p[0]) if along_y else (p[0], p[1]) for s in segs for p in s})
    def f(t):
        if t <= pts[0][0]: return pts[0][1]
        if t >= pts[-1][0]: return pts[-1][1]
        for (t0, v0), (t1, v1) in zip(pts, pts[1:]):
            if t0 <= t <= t1: return v0 + (v1 - v0) * (t - t0) / max(t1 - t0, 1e-6)
    return f, pts[0][0], pts[-1][0]

STR = street('Spanish Town Road'); NS = street('North Street')
fSTR, _, _ = fn_from(STR, False)
def clip_y(geom, ymin=None, ymax=None):
    return geom.intersection(box(-1e4, -1e4 if ymin is None else ymin, 1e4, 1e4 if ymax is None else ymax))
def joined(south, north, ystr):
    fs, _, _ = fn_from(south, True); fnn, _, _ = fn_from(north, True)
    return lambda y: fs(y) if y < ystr else fnn(y)

f8, _, _ = fn_from(street('North 8th Street'), True)
ns_lines = [   # (name, f(y) -> x)
    ('5th', fn_from(street('North 5th Street'), True)[0]),
    ('6th', joined(clip_y(street('North 6th Street'), ymax=-16), clip_y(street('North 6th Street'), ymin=-16), -16)),
    ('7th', fn_from(street('North 7th Street'), True)[0]),
    ('Lucilla', joined(clip_y(street('Lucilla Lane'), ymax=-104), street('Costello Lane'), -14)),
    ('Bungalow', fn_from(street('Bungalow Lane'), True)[0]),
    ('8th', f8),
    ('9th', fn_from(street('North 9th Street'), True)[0]),
]
fNS, _, _ = fn_from(NS, False)
ew_lines = [   # (name, f(x) -> y), north to south
    ('StateCapitol', fn_from(street('State Capitol Drive').intersection(box(-400, 150, 0, 260)), False)[0]),
    ('Lakeland', fn_from(street('Lakeland Drive'), False)[0]),
    ('STR', fSTR),
    ('UniversityLucilla', fn_from(unary_union([street('University Walk'), clip_y(street('Lucilla Lane'), ymin=-106).intersection(box(-125, -110, -50, -90))]), False)[0]),
    ('NorthSt', fNS),
]
# Scale: the game's block is 228 m where OSM measures it a little longer; 9th sits at 78.5.
ystr8, yns8 = fSTR(f8(-12)), fNS(f8(-246))
SZ = BLOCK_LEN / (ystr8 - yns8)
SX = 0.963
def mean_offset(f, ys): return sum(f(y) - f8(y) for y in ys) / len(ys)
YS = [-240 + 10 * i for i in range(34)]
x_target = {'8th': 0.0, '9th': NINTH_X, 'Bungalow': LANE_X}
for n, f in ns_lines:
    if n not in x_target: x_target[n] = round(SX * mean_offset(f, YS), 1)
XS = [-360 + 10 * i for i in range(36)]
z_target = {'STR': 0.0, 'NorthSt': BLOCK_LEN, 'UniversityLucilla': LUCILLA_Z}
for n, f in ew_lines:
    if n not in z_target: z_target[n] = round(-SZ * sum(f(x) - fSTR(x) for x in XS) / len(XS), 1)

def interp(v, ctrl, scale):
    ctrl = sorted(ctrl)
    if v <= ctrl[0][0]: return ctrl[0][1] + (v - ctrl[0][0]) * scale
    if v >= ctrl[-1][0]: return ctrl[-1][1] + (v - ctrl[-1][0]) * scale
    for (a, ta), (b, tb) in zip(ctrl, ctrl[1:]):
        if a <= v <= b: return ta + (tb - ta) * (v - a) / max(b - a, 1e-6)
def warp(p):
    x, y = p
    gx = interp(x, [(f(y), x_target[n]) for n, f in ns_lines], SX)
    gz = interp(-y, [(-f(x), z_target[n]) for n, f in ew_lines], SZ)
    return (gx, gz)

def inside(b, x, z): return b[0] <= x <= b[2] and b[1] <= z <= b[3]

# ---- streets: snap to axis-aligned segments -------------------------------
PROFILE = {   # name -> (halfWidth, (strip, walk) on the west/north side, on the east/south side)
    'North 8th Street': (3.5, (1.6, 1.3), (1.6, 1.3)),
    'North 9th Street': (3.5, (1.6, 1.3), (0.2, 1.3)),
    'Spanish Town Road': (4.0, (1.2, 1.3), (1.2, 1.3)),
    'North Street': (5.0, (1.2, 1.3), (1.2, 1.3)),
    'Bungalow Lane': (2.5, (0, 0), (0, 0)),
    'Lucilla Lane': (2.5, (0.2, 1.3), (0.2, 1.3)),
    'Costello Lane': (2.5, (0, 0), (0, 0)),
    'University Walk': (2.5, (0, 0), (0, 0)),
    'Priscilla Lane': (2.5, (0, 0), (0, 0)),
}
DEFAULT_PROFILE = (4.0, (1.6, 1.3), (1.6, 1.3))
segs = []   # [name, vertical, c, a0, a1]
for t, pts in ways:
    if t.get('highway') not in ROADS or 'name' not in t or t['name'] == 'Capitol Access Road': continue
    g = [warp(p) for p in pts]
    if not any(inside((BBOX[0] - 30, BBOX[1] - 30, BBOX[2] + 30, BBOX[3] + 30), *q) for q in g): continue
    run = [g[0]]
    def flush(run):
        if len(run) < 2: return
        dx = run[-1][0] - run[0][0]; dz = run[-1][1] - run[0][1]
        if math.hypot(dx, dz) < 4: return
        vert = abs(dz) > abs(dx)
        cs = sorted(q[0] if vert else q[1] for q in run)
        c = cs[len(cs) // 2]
        a = sorted(q[1] if vert else q[0] for q in run)
        segs.append([t['name'], vert, c, a[0], a[-1]])
    for a, b in zip(g, g[1:]):
        vert = abs(b[1] - a[1]) > abs(b[0] - a[0])
        if len(run) >= 2:
            pv = abs(run[-1][1] - run[-2][1]) > abs(run[-1][0] - run[-2][0])
            if pv != vert: flush(run); run = [run[-1]]
        run.append(b)
    flush(run)
# Exact centrelines for the control streets.
exact_x = {'North 8th Street': 0.0, 'North 9th Street': NINTH_X, 'Bungalow Lane': LANE_X,
           'North 5th Street': x_target['5th'], 'North 7th Street': x_target['7th'],
           'Costello Lane': x_target['Lucilla'], 'Lucilla Lane': x_target['Lucilla']}
exact_z = {'Spanish Town Road': 0.0, 'North Street': BLOCK_LEN, 'Lakeland Drive': z_target['Lakeland'],
           'State Capitol Drive': z_target['StateCapitol'], 'University Walk': LUCILLA_Z, 'Lucilla Lane': LUCILLA_Z}
for s in segs:
    if s[1] and s[0] in exact_x and abs(s[2] - exact_x[s[0]]) < 6: s[2] = exact_x[s[0]]
    if not s[1] and s[0] in exact_z and abs(s[2] - exact_z[s[0]]) < 6: s[2] = exact_z[s[0]]
    if s[0] == 'North 6th Street' and s[1]: s[2] = x_target['6th'] if s[3] < 0 or s[4] < 2 else s[2]
# Merge collinear pieces of one street.
segs.sort(key=lambda s: (s[0], s[1], round(s[2]), s[3]))
merged = []
for s in segs:
    m = merged[-1] if merged else None
    if m and m[0] == s[0] and m[1] == s[1] and abs(m[2] - s[2]) < 2.5 and s[3] <= m[4] + 3:
        m[4] = max(m[4], s[4]); continue
    merged.append(list(s))
# Snap ends onto perpendicular streets they nearly reach.
for s in merged:
    for end in (3, 4):
        best = None
        for o in merged:
            if o[1] == s[1] or not (o[3] - 6 <= s[2] <= o[4] + 6): continue
            d = abs(o[2] - s[end])
            if d < 14 and (best is None or d < best[0]): best = (d, o[2])
        if best: s[end] = best[1]
# Clip to the generated region.
streets = []
for name, vert, c, a0, a1 in merged:
    if vert:
        if not (BBOX[0] - 5 <= c <= BBOX[2] + 5): continue
        a0, a1 = max(a0, BBOX[1]), min(a1, BBOX[3])
    else:
        if not (BBOX[1] - 5 <= c <= BBOX[3] + 5): continue
        a0, a1 = max(a0, BBOX[0]), min(a1, BBOX[2])
    if a1 - a0 < 4: continue
    h, w0, w1 = PROFILE.get(name, DEFAULT_PROFILE)
    streets.append((name, vert, c, a0, a1, h) + tuple(w0) + tuple(w1))
# Spanish Town Rd and North St run on under/over I-110.
streets = [(n, v, c, a0, (BBOX[2] if (not v and n in ('Spanish Town Road', 'North Street')) else a1)) + tuple(rest)
           for n, v, c, a0, a1, *rest in streets]

# ---- buildings -----------------------------------------------------------------
def rects_of(poly, cell=1.0, maxn=10, minc=6):
    """Greedy axis-aligned rectangle cover of a polygon (for irregular footprints)."""
    x0, z0, x1, z1 = poly.bounds
    nx, nz = max(1, int((x1 - x0) / cell)), max(1, int((z1 - z0) / cell))
    grid = [[poly.contains(Point(x0 + (i + 0.5) * cell, z0 + (j + 0.5) * cell)) for i in range(nx)] for j in range(nz)]
    out = []
    while len(out) < maxn:
        best = None
        for j in range(nz):
            for i in range(nx):
                if not grid[j][i]: continue
                w = 0
                while i + w < nx and grid[j][i + w]: w += 1
                h, ww = 0, w
                while j + h < nz:
                    k = 0
                    while k < ww and grid[j + h][i + k]: k += 1
                    if k == 0: break
                    ww = min(ww, k); h += 1
                    if best is None or ww * h > best[0]: best = (ww * h, i, j, ww, h)
        if not best or best[0] < minc: break
        _, i, j, w, h = best
        for jj in range(j, j + h):
            for ii in range(i, i + w): grid[jj][ii] = False
        out.append((x0 + i * cell, z0 + j * cell, x0 + (i + w) * cell, z0 + (j + h) * cell))
    return out

def oriented(poly):
    """Footprint as an axis-aligned rect of the same size after undoing its small rotation."""
    mrr = poly.minimum_rotated_rectangle
    c = list(mrr.exterior.coords)
    e1 = (c[1][0] - c[0][0], c[1][1] - c[0][1]); e2 = (c[2][0] - c[1][0], c[2][1] - c[1][1])
    l1, l2 = math.hypot(*e1), math.hypot(*e2)
    horiz1 = abs(e1[0]) > abs(e1[1])
    sx, sz = (l1, l2) if horiz1 else (l2, l1)
    cx, cz = mrr.centroid.x, mrr.centroid.y
    return (cx - sx / 2, cz - sz / 2, cx + sx / 2, cz + sz / 2)

street_names = {s[0] for s in streets}
def facing(cx, cz, addr):
    """Direction (0=+x, 1=-x, 2=+z, 3=-z) from the building toward the street it fronts, and that street."""
    best = None
    for name, vert, c, a0, a1, half, *_ in streets:
        if addr and name != addr: continue
        if vert:
            along = min(max(cz, a0), a1); d = math.hypot(cx - c, cz - along); dirn = 0 if c > cx else 1
        else:
            along = min(max(cx, a0), a1); d = math.hypot(cz - c, cx - along); dirn = 2 if c > cz else 3
        if name in ('Bungalow Lane', 'Costello Lane', 'University Walk', 'Priscilla Lane', 'Lucilla Lane') and not addr: d += 12
        if best is None or d < best[0]: best = (d, dirn, name, (name, vert, c, a0, a1, half) + tuple(_))
    return best

def corridor(st):
    name, vert, c, a0, a1, half, ws, ww, es, ew = st
    lo, hi = c - half - ws - ww - 0.3, c + half + es + ew + 0.3
    return (lo, a0, hi, a1) if vert else (a0, lo, a1, hi)

def trim(r):
    """Cut a footprint rectangle back out of any street corridor it overlaps."""
    x0, z0, x1, z1 = r
    for st in streets:
        cx0, cz0, cx1, cz1 = corridor(st)
        if x1 <= cx0 or x0 >= cx1 or z1 <= cz0 or z0 >= cz1: continue
        cuts = [(x1 - cx0, 'x1'), (cx1 - x0, 'x0'), (z1 - cz0, 'z1'), (cz1 - z0, 'z0')]
        d, side = min(cuts)
        if side == 'x1': x1 = cx0
        elif side == 'x0': x0 = cx1
        elif side == 'z1': z1 = cz0
        else: z0 = cz1
    return (x0, z0, x1, z1)

def prop_line(st, dirn):
    name, vert, c, a0, a1, half, ws, ww, es, ew = st
    return c - half - ws - ww if dirn in (0, 2) else c + half + es + ew
KIND = {'house': 0, 'residential': 0, 'yes': 0, 'apartments': 1, 'garage': 2, 'roof': 2, 'ruins': 2}
buildings, rects = [], []
landmarks = {}
for t, pts in ways:
    if 'building' not in t or len(pts) < 4: continue
    poly = Polygon([warp(p) for p in pts]).buffer(0)
    if poly.is_empty or poly.area < 8: continue
    cx, cz = poly.centroid.x, poly.centroid.y
    if t.get('name') == 'Louisiana State Capitol' or 'Capitol' in t.get('name', '') and poly.area > 2000:
        landmarks.setdefault('capitol', (cx, cz, poly.bounds))
    if not inside(BBOX, cx, cz) or inside(HAND, cx, cz): continue
    btype = t.get('building')
    kind = KIND.get(btype, 3)                       # 3 = civic / commercial block
    if kind == 0 and poly.area > 600: kind = 3
    levels = int(float(t.get('building:levels', '0').split(';')[0] or 0))
    addr = t.get('addr:street') if t.get('addr:street') in street_names else None
    f = facing(cx, cz, addr) or facing(cx, cz, None)
    bx0, bz0, bx1, bz1 = trim(oriented(poly))
    if bx1 - bx0 < 2.5 or bz1 - bz0 < 2.5: continue
    simple = poly.area / max(1.0, (bx1 - bx0) * (bz1 - bz0)) > 0.8 and kind != 3
    r0 = len(rects)
    if not simple:
        rr = [trim(r) for r in rects_of(poly, 1.0 if poly.area < 3000 else 2.0)]
        rects.extend(r for r in rr if r[2] - r[0] > 1.5 and r[3] - r[1] > 1.5)
    label = (t.get('addr:housenumber', '') + ' ' if t.get('addr:housenumber') else '') + t.get('name', '')
    buildings.append([bx0, bz0, bx1, bz1, f[1], kind, levels, prop_line(f[3], f[1]), 0, r0, len(rects) - r0, label.strip().upper()[:28]])

# Outbuildings: something else stands between this one and its street.
for b in buildings:
    x0, z0, x1, z1, fdir = b[:5]
    for o in buildings:
        if o is b: continue
        ox0, oz0, ox1, oz1 = o[:4]
        if fdir in (0, 1):
            overlap = min(z1, oz1) - max(z0, oz0)
            between = (ox0 >= x1 - 0.5 and ox0 < b[7]) if fdir == 0 else (ox1 <= x0 + 0.5 and ox1 > b[7])
        else:
            overlap = min(x1, ox1) - max(x0, ox0)
            between = (oz0 >= z1 - 0.5 and oz0 < b[7]) if fdir == 2 else (oz1 <= z0 + 0.5 and oz1 > b[7])
        if overlap > 1.0 and between: b[8] = 1; break

# ---- open areas and trees -----------------------------------------------------
areas = []
for t, pts in ways:
    typ = None
    if t.get('leisure') in ('park', 'garden') or t.get('landuse') == 'grass': typ = 0
    elif t.get('amenity') == 'parking' and t.get('parking', 'surface') == 'surface': typ = 1
    if typ is None or len(pts) < 4: continue
    poly = Polygon([warp(p) for p in pts]).buffer(0)
    if poly.is_empty: continue
    poly = poly.intersection(box(*BBOX)).difference(box(*HAND))
    if poly.is_empty or poly.area < 30: continue
    for g in (poly.geoms if hasattr(poly, 'geoms') else [poly]):
        for r in rects_of(g, 1.0 if g.area < 3000 else 2.0, 6):
            areas.append(r + (typ, (t.get('name') or '').upper()[:28]))
trees = []
for n in root.iter('node'):
    tags = {t.get('k'): t.get('v') for t in n.iter('tag')}
    if tags.get('natural') != 'tree': continue
    x, z = warp(en(n))
    if inside(BBOX, x, z) and not inside(HAND, x, z): trees.append((x, z))

# ---- Capitol grounds ----------------------------------------------------------
# Everything here lies outside BBOX: the band north of State Capitol Dr (to the lake)
# and the Capitol's garden west of N 5th. Roads also run over the strip between
# State Capitol Dr and BBOX's north edge, and west of N 5th's far sidewalk.
CAP_OUTER = box(-720.0, -480.0, I110_WEST, 0.0)          # I-110 runs north along the lake's east side
CAP = CAP_OUTER.difference(box(*BBOX))
CAP_ROADS = unary_union([CAP, box(BBOX[0], BBOX[1], BBOX[2], -228.5), box(BBOX[0], BBOX[1], -360.0, -6.6)])
ROAD_HALF = {'primary': 5.0, 'secondary': 4.5, 'tertiary': 4.0, 'residential': 3.5, 'unclassified': 3.5,
             'secondary_link': 3.0, 'service': 2.8}
PATH_HALF = {'footway': 0.9, 'pedestrian': 2.0, 'path': 0.8, 'cycleway': 1.0}
cap_pts, cap_paths = [], []   # paths: (first, count, half, kind, name); kind 0 road, 1 footpath, 2 tree row
def add_line(line, half, kind, name):
    for g in (line.geoms if hasattr(line, 'geoms') else [line]):
        if g.geom_type != 'LineString' or g.length < 3: continue
        c = list(g.coords)
        cap_paths.append((len(cap_pts), len(c), half, kind, name)); cap_pts.extend(c)
for t, pts in ways:
    hw = t.get('highway')
    if hw in ROAD_HALF and (t.get('service') not in ('parking_aisle', 'drive-through') or 'name' in t):
        half, kind = ROAD_HALF[hw], 0
        if hw == 'service' and t.get('service') == 'driveway': half = 2.2
    elif hw in PATH_HALF: half, kind = PATH_HALF[hw], 1
    elif t.get('natural') == 'tree_row': half, kind = 0.0, 2
    else: continue
    line = LineString([warp(p) for p in pts]).intersection(CAP_ROADS if kind != 2 else CAP)
    if not line.is_empty: add_line(line, half, kind, (t.get('name') or '').upper()[:28])

# Lake: triangles for the surface, the shoreline for the bank, rectangles to stop the cat.
water = unary_union([Polygon([warp(p) for p in pts]).buffer(0) for t, pts in ways
                     if t.get('natural') == 'water' and t.get('water') in ('lake', 'pond', None) and len(pts) > 3])
water = water.intersection(box(-760.0, -1300.0, 160.0, -150.0)).difference(box(I110_WEST, -1300.0, 400.0, 0.0))
water = water.simplify(0.4)
from shapely.geometry.polygon import orient
water = unary_union([orient(g, 1.0) for g in (water.geoms if hasattr(water, 'geoms') else [water]) if g.area >= 50])
roads = unary_union([LineString(cap_pts[a:a + n]).buffer(h) for a, n, h, k, _ in cap_paths if k == 0])
water_tris = []
surface = water.difference(roads)                 # the causeway over the channel stays dry
for g in (surface.geoms if hasattr(surface, 'geoms') else [surface]):
    if g.geom_type != 'Polygon' or g.area < 1: continue
    for tri in shapely.constrained_delaunay_triangles(g).geoms:
        c = list(tri.exterior.coords)[:3]
        water_tris.append(tuple(v for q in c for v in q))
for g in (water.geoms if hasattr(water, 'geoms') else [water]):   # shoreline, water on the left
    for ring in [g.exterior] + list(g.interiors):
        add_line(LineString(ring.coords).difference(roads), 0.0, 3, '')
WALK = box(-615.0, -475.0, 90.0, -150.0)      # playable extent the lake colliders need to cover
water_rects = []
wc = water.buffer(-0.5).intersection(WALK).difference(roads.buffer(0.5))   # bridges stay open
for g in (wc.geoms if hasattr(wc, 'geoms') else [wc]):
    if g.geom_type == 'Polygon' and g.area > 20: water_rects.extend(rects_of(g, 0.75, 1600, 2))

# Buildings and open areas of the grounds.
cap_buildings, cap_rects = [], []
capitol_rect = None
for t, pts in ways:
    if 'building' not in t or len(pts) < 4: continue
    poly = Polygon([warp(p) for p in pts]).buffer(0)
    if poly.is_empty or poly.area < 8 or not CAP.contains(poly.centroid): continue
    if t.get('name') == 'Louisiana State Capitol':
        capitol_rect = oriented(poly); continue
    if t.get('amenity') == 'parking': continue        # Claiborne Garage etc. are beyond the walls anyway
    bx0, bz0, bx1, bz1 = oriented(poly)
    r0 = len(cap_rects)
    if poly.area / max(1.0, (bx1 - bx0) * (bz1 - bz0)) < 0.8:
        cap_rects.extend(r for r in rects_of(poly, 1.0 if poly.area < 3000 else 2.0) if r[2] - r[0] > 1.5 and r[3] - r[1] > 1.5)
    levels = int(float(t.get('building:levels', '0').split(';')[0] or 0))
    cap_buildings.append((bx0, bz0, bx1, bz1, levels, r0, len(cap_rects) - r0, (t.get('name') or '').upper()[:28]))
monuments = []   # historic monuments and memorial plaques: x, z, plaque (1) or monument (0), name
for n in root.iter('node'):
    tg = {t.get('k'): t.get('v') for t in n.iter('tag')}
    if tg.get('historic') not in ('monument', 'memorial'): continue
    x, z = warp(en(n))
    if CAP_ROADS.contains(Point(x, z)):
        monuments.append((x, z, 1 if tg.get('memorial') == 'plaque' else 0, (tg.get('name') or '').upper().replace('.', '')[:32]))
cap_areas = []
for t, pts in ways:
    typ = None
    if t.get('leisure') in ('park', 'garden') or t.get('landuse') == 'grass': typ = 0
    elif t.get('amenity') == 'parking' and t.get('parking', 'surface') == 'surface' and 'building' not in t: typ = 1
    if typ is None or len(pts) < 4: continue
    poly = Polygon([warp(p) for p in pts]).buffer(0).intersection(CAP).difference(water)
    if poly.is_empty or poly.area < 30: continue
    for g in (poly.geoms if hasattr(poly, 'geoms') else [poly]):
        if g.geom_type != 'Polygon' or g.area < 30: continue
        for r in rects_of(g, 1.0 if g.area < 3000 else 2.0, 6 if typ == 0 else 10):
            cap_areas.append(r + (typ, (t.get('name') or '').upper()[:28]))

# ---- write -----------------------------------------------------------------------
def f1(v): return f'{v:.2f}f'
with open(OUT, 'w') as o:
    o.write('// Generated by tools/osm_to_world.py - do not edit by hand.\n')
    o.write('// Map data (c) OpenStreetMap contributors, ODbL 1.0 (https://www.openstreetmap.org/copyright).\n')
    o.write(f'// Generated region x {BBOX[0]}..{BBOX[2]}, z {BBOX[1]}..{BBOX[3]}; skipped (hand-tuned): x {HAND[0]}..{HAND[2]}, z {HAND[1]}..{HAND[3]}.\n\n')
    o.write(f'constexpr float kOsmX0 = {f1(BBOX[0])}, kOsmZ0 = {f1(BBOX[1])}, kOsmX1 = {f1(BBOX[2])}, kOsmZ1 = {f1(BBOX[3])};\n')
    for k, v in sorted(x_target.items()): o.write(f'constexpr float kOsmX_{k} = {f1(v)};\n')
    for k, v in sorted(z_target.items()): o.write(f'constexpr float kOsmZ_{k} = {f1(v)};\n')
    if 'capitol' in landmarks:
        cx, cz, b = landmarks['capitol']
        o.write(f'constexpr float kCapitolX = {f1(cx)}, kCapitolZ = {f1(cz)};\n')
    o.write('\n// name, vertical (runs north-south), centreline, extent along, half width, (strip, walk) west/north side, east/south side\n')
    o.write('const OsmStreet kOsmStreets[] = {\n')
    for n, v, c, a0, a1, h, s0, w0, s1, w1 in streets:
        o.write(f'    {{"{n}", {str(v).lower()}, {f1(c)}, {f1(a0)}, {f1(a1)}, {f1(h)}, {f1(s0)}, {f1(w0)}, {f1(s1)}, {f1(w1)}}},\n')
    o.write('};\n\n// footprint x0, z0, x1, z1, facing (0 +x, 1 -x, 2 +z, 3 -z: toward its street), kind (0 house, 1 apartments,\n')
    o.write('// 2 garage/shed, 3 civic block), levels, property line (x or z), rear outbuilding, first rect, rect count, label\n')
    o.write('const OsmBuilding kOsmBuildings[] = {\n')
    for b in buildings:
        o.write(f'    {{{", ".join(f1(v) for v in b[:4])}, {b[4]}, {b[5]}, {b[6]}, {f1(b[7])}, {b[8]}, {b[9]}, {b[10]}, "{b[11]}"}},\n')
    o.write('};\n\n// irregular footprints as axis-aligned rectangles: x0, z0, x1, z1\n')
    o.write('const OsmRect kOsmRects[] = {\n')
    for r in rects: o.write(f'    {{{", ".join(f1(v) for v in r)}}},\n')
    if not rects: o.write('    {0, 0, 0, 0},\n')
    o.write('};\n\n// open areas: x0, z0, x1, z1, type (0 park/garden/grass, 1 surface parking), name\n')
    o.write('const OsmArea kOsmAreas[] = {\n')
    for a in areas: o.write(f'    {{{", ".join(f1(v) for v in a[:4])}, {a[4]}, "{a[5]}"}},\n')
    o.write('};\n\nconst OsmTree kOsmTrees[] = {\n')
    for x, z in trees: o.write(f'    {{{f1(x)}, {f1(z)}}},\n')
    if not trees: o.write('    {0, 0},\n')
    o.write('};\n')
import os
with open(os.path.join(os.path.dirname(OUT) or '.', 'osm_capitol.inc'), 'w') as o:
    o.write('// Generated by tools/osm_to_world.py - do not edit by hand.\n')
    o.write('// Map data (c) OpenStreetMap contributors, ODbL 1.0 (https://www.openstreetmap.org/copyright).\n')
    o.write('// The Capitol grounds: north of State Capitol Dr to Capitol Lake, and west of N 5th\n// (outside the street-grid region in osm_spanishtown.inc).\n\n')
    o.write(f'// the street-grid region\'s west and north edges (kOsmX0, kOsmZ0)\nconstexpr float kGridX0 = {f1(BBOX[0])}, kGridZ0 = {f1(BBOX[1])};\n')
    if capitol_rect:
        o.write(f'// Louisiana State Capitol footprint (rotation undone)\nconstexpr float kCapitolX0 = {f1(capitol_rect[0])}, kCapitolZ0 = {f1(capitol_rect[1])}, '
                f'kCapitolX1 = {f1(capitol_rect[2])}, kCapitolZ1 = {f1(capitol_rect[3])};\n')
    o.write('\n// polyline points (x, z) for kCapPaths\nconst CapPoint kCapPoints[] = {\n')
    for i in range(0, len(cap_pts), 4):
        o.write('    ' + ' '.join(f'{{{f1(x)}, {f1(z)}}},' for x, z in cap_pts[i:i + 4]) + '\n')
    o.write('};\n\n// first point, count, half width, kind (0 road, 1 footpath, 2 tree row, 3 shoreline), name\n')
    o.write('const CapPath kCapPaths[] = {\n')
    for a, n, h, k, nm in cap_paths: o.write(f'    {{{a}, {n}, {f1(h)}, {k}, "{nm}"}},\n')
    o.write('};\n\n// lake surface triangles: x0, z0, x1, z1, x2, z2\nconst CapTri kCapWater[] = {\n')
    for tr in water_tris: o.write(f'    {{{", ".join(f1(v) for v in tr)}}},\n')
    o.write('};\n\n// lake interior as rectangles (the cat stops at the bank): x0, z0, x1, z1\nconst OsmRect kCapWaterRects[] = {\n')
    for r in water_rects: o.write(f'    {{{", ".join(f1(v) for v in r)}}},\n')
    o.write('};\n\n// footprint x0, z0, x1, z1, levels, first rect, rect count, name\nconst CapBuilding kCapBuildings[] = {\n')
    for b in cap_buildings: o.write(f'    {{{", ".join(f1(v) for v in b[:4])}, {b[4]}, {b[5]}, {b[6]}, "{b[7]}"}},\n')
    o.write('};\n\nconst OsmRect kCapRects[] = {\n')
    for r in cap_rects: o.write(f'    {{{", ".join(f1(v) for v in r)}}},\n')
    if not cap_rects: o.write('    {0, 0, 0, 0},\n')
    o.write('};\n\n// open areas: x0, z0, x1, z1, type (0 park/garden, 1 surface parking), name\nconst OsmArea kCapAreas[] = {\n')
    for a in cap_areas: o.write(f'    {{{", ".join(f1(v) for v in a[:4])}, {a[4]}, "{a[5]}"}},\n')
    o.write('};\n\n// monuments: x, z, plaque (1) or monument (0), name\nconst CapMonument kCapMonuments[] = {\n')
    for m in monuments: o.write(f'    {{{f1(m[0])}, {f1(m[1])}, {m[2]}, "{m[3]}"}},\n')
    o.write('};\n')
print(f'capitol grounds: paths {len(cap_paths)} points {len(cap_pts)} water tris {len(water_tris)} water rects {len(water_rects)} '
      f'buildings {len(cap_buildings)} areas {len(cap_areas)} monuments {len(monuments)}')
print(f'streets {len(streets)} buildings {len(buildings)} rects {len(rects)} areas {len(areas)} trees {len(trees)}')
print('x targets', x_target); print('z targets', z_target, 'SZ', round(SZ, 4))
for s in streets: print('  ', s[0], 'NS' if s[1] else 'EW', round(s[2], 1), round(s[3], 1), round(s[4], 1))
