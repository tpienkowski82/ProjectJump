# Pure-python terrain model for the Project Jump nature theme (no engine imports, so it can be previewed anywhere).
# Units are cm. The course runs along +X from 0 to ~17650 at |y| < ~600; a lake fills the valley under it.
import math, random

WATER_Z = -520.0
LAKE = (-2200.0, 23000.0, -2400.0, 2400.0)      # x0, x1, y0, y1 of the valley floor rectangle
X_MIN, X_MAX, Y_MAX = -9000.0, 37000.0, 24000.0

# ---------------------------------------------------------------- noise
_rng = random.Random(7)
_TBL = [_rng.random() for _ in range(4096)]
def _h(ix, iy):
    return _TBL[((ix * 73856093) ^ (iy * 19349663)) & 4095]
def vnoise(x, y):
    xi = math.floor(x); yi = math.floor(y)
    fx = x - xi; fy = y - yi
    ix = int(xi); iy = int(yi)
    fx = fx * fx * fx * (fx * (fx * 6 - 15) + 10)
    fy = fy * fy * fy * (fy * (fy * 6 - 15) + 10)
    a = _TBL[((ix * 73856093) ^ (iy * 19349663)) & 4095]
    b = _TBL[(((ix + 1) * 73856093) ^ (iy * 19349663)) & 4095]
    c = _TBL[((ix * 73856093) ^ ((iy + 1) * 19349663)) & 4095]
    d = _TBL[(((ix + 1) * 73856093) ^ ((iy + 1) * 19349663)) & 4095]
    return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy
def fbm(x, y, octaves=4, lac=2.03, gain=0.5):
    s = 0.0; amp = 0.5; norm = 0.0
    for _ in range(octaves):
        s += amp * vnoise(x, y); norm += amp
        x = x * lac + 17.3; y = y * lac - 9.1; amp *= gain
    return s / norm
def ridged(x, y, octaves=4):
    s = 0.0; amp = 0.5; norm = 0.0
    for _ in range(octaves):
        n = 1.0 - abs(2.0 * vnoise(x, y) - 1.0)
        s += amp * n * n; norm += amp
        x = x * 2.1 + 5.7; y = y * 2.1 + 3.3; amp *= 0.5
    return s / norm
def sstep(t):
    t = 0.0 if t < 0.0 else (1.0 if t > 1.0 else t)
    return t * t * (3 - 2 * t)
def lerp(a, b, t): return a + (b - a) * t

# ---------------------------------------------------------------- base height
def base_height(x, y):
    wx = x + 1100.0 * (fbm(x * 0.00035 + 11.0, y * 0.00035, 3) - 0.5) * 2.0
    wy = y + 1100.0 * (fbm(x * 0.00035, y * 0.00035 + 23.0, 3) - 0.5) * 2.0
    x0, x1, y0, y1 = LAKE
    dxp = max(wx - x1, 0.0); dxm = max(x0 - wx, 0.0)
    dy = max(abs(wy) - y1, 0.0)
    dx = max(dxp, dxm)
    d = math.hypot(dx, dy)
    w = 0.0
    if dx > 0:
        w = (dx / (dx + dy + 1e-6)) * (1.0 if dxp >= dxm else 0.55)
    d1 = 1500.0 - 900.0 * w
    d2 = 3500.0 - 2600.0 * w
    Lm = 9500.0 - 6300.0 * w
    Hm = 8500.0 - 3300.0 * w
    s1 = sstep(d / d1)
    bed = -760.0 - 220.0 * fbm(x * 0.0006 + 3.0, y * 0.0006, 3)
    h = bed + (250.0 - bed) * s1
    if d > 0:
        meadow = (fbm(x * 0.0009 + 5.0, y * 0.0009 + 1.0, 3) - 0.5) * 2.0
        h += 190.0 * meadow * s1 * (1.0 - sstep((d - d2) / 600.0)) + 55.0 * (fbm(x * 0.006, y * 0.006, 2) - 0.5) * s1
    if d > d2:
        t = (d - d2) / Lm
        rg = ridged(x * 0.00014 + 2.0, y * 0.00014 + 7.0, 4)
        m = Hm * (t ** 1.15) * (0.5 + 0.95 * rg)
        m += 1500.0 * sstep((d - d2 - 250.0) / 500.0) * (1.0 - w) * (0.7 + 0.6 * fbm(x * 0.0003, y * 0.0003, 2))
        m += 1100.0 * sstep((d - d2 - 1800.0) / 700.0) * (0.4 + w)
        rough = (fbm(x * 0.0017, y * 0.0017, 4) - 0.5) * 2.0 * 520.0 + (ridged(x * 0.0045, y * 0.0045, 3) - 0.35) * 260.0
        m += rough * sstep((d - d2) / 900.0)
        h += m
    # soft ceiling for the highest peaks
    if h > 9000.0:
        h = 9000.0 + 5500.0 * math.tanh((h - 9000.0) / 5500.0)
    return h

# ---------------------------------------------------------------- streams / waterfalls
class Stream(object):
    def __init__(self, name, axis, s_start, s_end, center, width, depth=70.0, step=40.0):
        self.name, self.axis, self.s0, self.s1 = name, axis, s_start, s_end   # flow goes from s_start to s_end
        self.center_fn, self.width, self.depth, self.step = center, width, depth, step
        self.n = int(abs(s_end - s_start) / step) + 1
        self.dir = 1.0 if s_end > s_start else -1.0
        self.bed = None
    def pos(self, s):
        c = self.center_fn(s)
        return (s, c) if self.axis == 'x' else (c, s)
    def build(self):
        raw = []
        for i in range(self.n):
            s = self.s0 + self.dir * i * self.step
            x, y = self.pos(s)
            raw.append(base_height(x, y))
        # smooth then force monotone downhill
        sm = []
        k = 5
        for i in range(self.n):
            a = max(0, i - k); b = min(self.n, i + k + 1)
            sm.append(sum(raw[a:b]) / (b - a))
        bed = []; cur = 1e9
        for v in sm:
            cur = min(cur, v); bed.append(cur)
        self.bed = bed
    def bed_at(self, s):
        f = (s - self.s0) * self.dir / self.step
        if f < 0 or f > self.n - 1: return None
        i = int(f); j = min(i + 1, self.n - 1); t = f - i
        return self.bed[i] * (1 - t) + self.bed[j] * t
    def apply(self, x, y, h):
        s = x if self.axis == 'x' else y
        lat = (y - self.center_fn(s)) if self.axis == 'x' else (x - self.center_fn(s))
        cw = self.width * 0.5
        al = abs(lat)
        if al > cw * 2.2: return h
        b = self.bed_at(s)
        if b is None: return h
        m = 1.0 - sstep((al - cw * 0.55) / (cw * 1.3))
        target = b - self.depth * (1.0 - sstep(al / (cw * 0.75)))
        return h + (target - h) * m

STREAMS = []
def _mk_streams():
    global STREAMS
    STREAMS = [
        Stream('Fall_End', 'x', 36500.0, 23000.0, lambda s: 380.0 * math.sin(s * 0.00045), 900.0, depth=90.0),
        Stream('Fall_North', 'y', 22000.0, 1900.0, lambda s: 7600.0 + 700.0 * math.sin(s * 0.0004), 520.0, depth=70.0),
        Stream('Fall_South', 'y', -22000.0, -2300.0, lambda s: 14200.0 + 800.0 * math.sin(s * 0.00035 + 1.0), 560.0, depth=70.0),
    ]
    for st in STREAMS: st.build()
_mk_streams()

def height(x, y):
    h = base_height(x, y)
    for st in STREAMS:
        h = st.apply(x, y, h)
    return h

def normal(x, y, e=40.0):
    dzdx = (height(x + e, y) - height(x - e, y)) / (2 * e)
    dzdy = (height(x, y + e) - height(x, y - e)) / (2 * e)
    l = math.sqrt(dzdx * dzdx + dzdy * dzdy + 1.0)
    return (-dzdx / l, -dzdy / l, 1.0 / l)

# ---------------------------------------------------------------- grid
def axis_coords(lo, hi, c_lo, c_hi, step0, growth):
    """non-uniform axis: step0 spacing inside [c_lo,c_hi], growing geometrically outside, covering [lo,hi]."""
    pts = [c_lo]
    s = step0
    while pts[-1] < c_hi: pts.append(pts[-1] + step0)
    s = step0
    while pts[-1] < hi: s *= growth; pts.append(pts[-1] + s)
    left = [c_lo]; s = step0
    while left[-1] > lo: s *= growth; left.append(left[-1] - s)
    return sorted(set(left[1:] + pts))

def terrain_axes(step0=100.0):
    xs = axis_coords(X_MIN, X_MAX, -2400.0, 26500.0, step0, 1.03)
    ys0 = axis_coords(-Y_MAX, Y_MAX, -3600.0, 3600.0, step0, 1.025)
    return xs, ys0

def terrain_grid(xs, ys, progress=None):
    rows = []
    for j, y in enumerate(ys):
        rows.append([height(x, y) for x in xs])
        if progress and j % 25 == 0: progress(j, len(ys))
    return rows

# ---------------------------------------------------------------- waterfall ribbons (follow the carved terrain, lifted off the surface)
def ribbon(st, cols=9, lift=48.0, step=45.0, end_z=-560.0):
    """returns (verts, uvs, tris, end_xy_z). Each row = a cross-section; v texture coordinate = path length / 600."""
    verts = []; uvs = []; rows = 0
    s = st.s0; v_acc = 0.0; prev = None; end = None
    nlat = cols
    hw = st.width * 0.5
    while (s - st.s1) * st.dir < 0:
        cx, cy = st.pos(s)
        rowv = []
        for k in range(nlat):
            u = k / (nlat - 1.0)
            off = (u - 0.5) * 2.0 * hw * 1.05
            if st.axis == 'x': x, y = cx, cy + off
            else: x, y = cx + off, cy
            z = height(x, y); n = normal(x, y)
            rowv.append((x + n[0] * lift, y + n[1] * lift, z + n[2] * lift, u))
        zc = rowv[nlat // 2][2]
        if prev is not None:
            v_acc += math.dist(prev[nlat // 2][:3], rowv[nlat // 2][:3]) / 600.0
        for (x, y, z, u) in rowv:
            verts.append((x, y, z)); uvs.append((u, v_acc))
        prev = rowv; rows += 1
        if zc < end_z + 40.0:
            end = (cx, cy, zc); break
        # finer steps on steep parts
        s += st.dir * step
    tris = []
    for r in range(rows - 1):
        for k in range(nlat - 1):
            a = r * nlat + k; b = a + 1; c = a + nlat; d = c + 1
            tris.append((a, c, b)); tris.append((b, c, d))
    return verts, uvs, tris, end

# ---------------------------------------------------------------- misc meshes
def pillar_mesh(seed=1, sides=28, rings=14):
    """unit rock pillar: base z=0 .. top z=1, radius ~1 (scaled non-uniformly in the level); returns verts, uvs, tris."""
    rnd = random.Random(seed)
    ph = [rnd.random() * 50 for _ in range(3)]
    verts = []; uvs = []
    for r in range(rings + 1):
        t = r / float(rings)
        base_flare = 1.0 + 0.35 * (1.0 - t) ** 3
        for k in range(sides):
            a = 2 * math.pi * k / sides
            nz = fbm(math.cos(a) * 1.7 + ph[0], math.sin(a) * 1.7 + t * 3.0 + ph[1], 3)
            rad = (0.92 + 0.22 * (nz - 0.5) * 2.0) * base_flare
            if r == rings: rad = 0.9
            verts.append((math.cos(a) * rad, math.sin(a) * rad, t))
            uvs.append((k / float(sides) * 3.0, t * 3.0))
    tris = []
    for r in range(rings):
        for k in range(sides):
            a = r * sides + k; b = r * sides + (k + 1) % sides
            c = a + sides; d = b + sides
            tris.append((a, b, c)); tris.append((b, d, c))
    # top cap (fan)
    ci = len(verts); verts.append((0, 0, 1.0)); uvs.append((0.5, 0.5))
    for k in range(sides):
        a = rings * sides + k; b = rings * sides + (k + 1) % sides
        tris.append((a, ci, b)) if False else tris.append((ci, b, a)) if False else tris.append((a, b, ci))
    return verts, uvs, tris

def grid_mesh_tris(nx, ny):
    tris = []
    for j in range(ny - 1):
        for i in range(nx - 1):
            a = j * nx + i; b = a + 1; c = a + nx; d = c + 1
            if (i + j) & 1: tris.append((a, c, b)); tris.append((b, c, d))
            else: tris.append((a, c, d)); tris.append((a, d, b))
    return tris



