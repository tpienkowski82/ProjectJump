# Builds the ObstacleCourse_Draft level for Project Jump (realistic nature theme; Tron version: BuildCourse_Tron.py). Run headless:
#   UnrealEditor-Cmd.exe ProjectJump.uproject -run=pythonscript -script=Scripts\BuildCourse.py -nullrhi
# NOTE: delete Content\Course\Materials\*.uasset and Content\Maps\ObstacleCourse_Draft.umap first (re-running over loaded materials crashes UE 5.7's Python layer).
import unreal, random, math

MAP_DIR = '/Game/Maps'
MAP_NAME = 'ObstacleCourse_Nature'
MAT_DIR = '/Game/Course/NatureMaterials'

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

def V(x, y, z): return unreal.Vector(x, y, z)
def LC(r, g, b, a=1.0): return unreal.LinearColor(r, g, b, a)
def log(s): unreal.log('PJ: ' + s)

# --- restore imported meshes' original materials (scatter() swaps in leaf MIs that live in MAT_DIR, which is deleted below) ---
def restore_model_materials():
    n = 0
    for p in eal.list_assets('/Game/Nature/Models', recursive=True, include_folder=False):
        if '/StaticMeshes/' not in p: continue
        m = unreal.load_asset(p)
        if not isinstance(m, unreal.StaticMesh): continue
        changed = False
        for si in range(len(m.static_materials)):
            cur = m.get_material(si)
            if cur is None or cur.get_path_name().startswith(MAT_DIR):
                sn = str(m.static_materials[si].material_slot_name)
                orig = eal.load_asset(m.get_path_name().split('/StaticMeshes/')[0] + '/Materials/' + sn)
                if orig is not None:
                    m.set_material(si, orig); changed = True
        if changed:
            eal.save_loaded_asset(m); n += 1
    unreal.log('PJ: restored materials on %d meshes' % n)
restore_model_materials()
if eal.does_directory_exist(MAT_DIR):
    eal.delete_directory(MAT_DIR)
eal.make_directory(MAT_DIR)

# =====================================================================
#  Material graph helpers
# =====================================================================
class G(object):
    def __init__(self, name, unlit=False, skeletal=False):
        path = '%s/%s' % (MAT_DIR, name)
        if eal.does_asset_exist(path):
            self.m = unreal.load_asset(path)
            mel.delete_all_material_expressions(self.m)
        else:
            self.m = asset_tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
        if unlit:
            self.m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
        else:
            self.m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
        if skeletal:
            self.m.set_editor_property('used_with_skeletal_mesh', True)
        self.m.set_editor_property('used_with_instanced_static_meshes', True)
        self.m.set_editor_property('used_with_nanite', True)
        self.name = name
        self.n = 0

    def mk(self, cls, **props):
        e = mel.create_material_expression(self.m, cls, -1400 + (self.n % 14) * 170, (self.n // 14) * 150)
        self.n += 1
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def link(self, src, dst, inp):
        ok = mel.connect_material_expressions(src, '', dst, inp)
        if not ok:
            unreal.log_error('PJ: connect FAILED %s: %s -> %s.%s' % (self.name, src.get_class().get_name(), dst.get_class().get_name(), inp))

    def sp(self, name, default): return self.mk(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=default)
    def vp(self, name, rgb): return self.mk(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=LC(*rgb))
    def c(self, v): return self.mk(unreal.MaterialExpressionConstant, r=float(v))
    def c3(self, r, g, b): return self.mk(unreal.MaterialExpressionConstant3Vector, constant=LC(r, g, b, 0.0))

    def bin(self, cls, a, b):
        e = self.mk(cls)
        for nm, v, cn in (('A', a, 'const_a'), ('B', b, 'const_b')):
            if isinstance(v, (int, float)):
                e.set_editor_property(cn, float(v))
            else:
                self.link(v, e, nm)
        return e

    def un(self, cls, a):
        e = self.mk(cls)
        self.link(a, e, '')
        return e

    def mul(self, a, b): return self.bin(unreal.MaterialExpressionMultiply, a, b)
    def add(self, a, b): return self.bin(unreal.MaterialExpressionAdd, a, b)
    def sub(self, a, b): return self.bin(unreal.MaterialExpressionSubtract, a, b)
    def div(self, a, b): return self.bin(unreal.MaterialExpressionDivide, a, b)
    def mx(self, a, b): return self.bin(unreal.MaterialExpressionMax, a, b)
    def absn(self, a): return self.un(unreal.MaterialExpressionAbs, a)
    def frac(self, a): return self.un(unreal.MaterialExpressionFrac, a)
    def sat(self, a): return self.un(unreal.MaterialExpressionSaturate, a)
    def omn(self, a): return self.un(unreal.MaterialExpressionOneMinus, a)
    def sine(self, a): return self.un(unreal.MaterialExpressionSine, a)

    def mask(self, a, ch):
        e = self.mk(unreal.MaterialExpressionComponentMask, r=(ch == 'r'), g=(ch == 'g'), b=(ch == 'b'), a=False)
        self.link(a, e, '')
        return e

    def length_of_vec(self, a):
        d = self.mk(unreal.MaterialExpressionDotProduct)
        self.link(a, d, 'A'); self.link(a, d, 'B')
        return self.un(unreal.MaterialExpressionSquareRoot, d)

    def prop(self, e, p):
        ok = mel.connect_material_property(e, '', p)
        if not ok:
            unreal.log_error('PJ: connect_material_property FAILED %s %s' % (self.name, p))

    def finish(self):
        mel.recompile_material(self.m)
        eal.save_loaded_asset(self.m)
        log('material saved: ' + self.name)
        return self.m

    def line(self, coord_cm, spacing, width):
        """1.0 on grid lines of period `spacing` (cm), falling to 0 `width` cm away. coord_cm / spacing may be nodes or floats."""
        u = self.div(coord_cm, spacing)
        dist = self.absn(self.sub(self.frac(self.add(u, 0.5)), 0.5))     # 0..0.5 in grid units
        dist_cm = self.mul(dist, spacing)
        return self.sat(self.sub(1.0, self.div(dist_cm, width)))

# =====================================================================
#  NATURE THEME: helpers + materials
# =====================================================================
import sys, os, time
SCRIPT_DIR = os.path.join(unreal.Paths.project_dir(), 'Scripts')
if SCRIPT_DIR not in sys.path: sys.path.insert(0, SCRIPT_DIR)
import NatureTerrain as NT

SMP = unreal.MaterialSamplerType
GEN_DIR = '/Game/Nature/Generated'
T0 = time.time()
if eal.does_directory_exist(GEN_DIR): eal.delete_directory(GEN_DIR)
eal.make_directory(GEN_DIR)

def tex(name):
    t = unreal.load_asset('/Game/Nature/Textures/%s.%s' % (name, name))
    if t is None: raise RuntimeError('missing texture ' + name)
    return t

def g_lerp(g, a, b, t):
    e = g.mk(unreal.MaterialExpressionLinearInterpolate)
    for nm, v, cn in (('A', a, 'const_a'), ('B', b, 'const_b'), ('Alpha', t, 'const_alpha')):
        if isinstance(v, (int, float)): e.set_editor_property(cn, float(v))
        else: g.link(v, e, nm)
    return e
def g_app(g, a, b):
    e = g.mk(unreal.MaterialExpressionAppendVector); g.link(a, e, 'A'); g.link(b, e, 'B'); return e
def g_pow(g, a, p):
    e = g.mk(unreal.MaterialExpressionPower, const_exponent=float(p)); g.link(a, e, 'Base'); return e
def g_ss(g, lo, hi, v):
    e = g.mk(unreal.MaterialExpressionSmoothStep, const_min=float(lo), const_max=float(hi)); g.link(v, e, 'Value'); return e
def g_smp(g, asset, uv, kind=None, param=None):
    kind = kind or SMP.SAMPLERTYPE_COLOR
    if param:
        e = g.mk(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=param, texture=tex(asset), sampler_type=kind)
    else:
        e = g.mk(unreal.MaterialExpressionTextureSample, texture=tex(asset), sampler_type=kind)
    if uv is not None: g.link(uv, e, 'UVs')
    return e
def g_time(g): return g.mk(unreal.MaterialExpressionTime)
def g_norm(g, a):
    e = g.mk(unreal.MaterialExpressionNormalize); g.link(a, e, 'VectorInput'); return e
def g_c2(g, a, b): return g_app(g, g.c(a), g.c(b)) if False else g.mk(unreal.MaterialExpressionConstant2Vector, r=float(a), g=float(b))
for _n, _f in (('lerp', g_lerp), ('app', g_app), ('pw', g_pow), ('ss', g_ss), ('smp', g_smp), ('time', g_time), ('norm', g_norm)):
    setattr(G, _n, _f)

def build_surface_material():
    """Cube-based platform material: object-aligned box mapping (so it works on moving/rotating platforms); side texture A, top texture B."""
    g = G('M_NatSurface')
    wp = g.mk(unreal.MaterialExpressionWorldPosition)
    lp = g.mk(unreal.MaterialExpressionTransformPosition)
    lp.set_editor_property('transform_source_type', unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    lp.set_editor_property('transform_type', unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    g.link(wp, lp, '')
    size = g.vp('SizeCm', (100, 100, 100))
    cm = g.mul(g.mul(lp, size), 0.01)
    cx, cy, cz = g.mask(cm, 'r'), g.mask(cm, 'g'), g.mask(cm, 'b')
    n = g.mul(lp, 0.02)
    nx, nz = g.mask(n, 'r'), g.mask(n, 'b')
    wx = g.sat(g.mul(g.sub(g.absn(nx), 0.998), 2000.0))
    wz = g.sat(g.mul(g.sub(g.absn(nz), 0.998), 2000.0))
    wtop = g.sat(g.mul(g.sub(nz, 0.998), 2000.0))
    tile = g.sp('TileCm', 300.0)
    uv = g.app(g.div(g.lerp(cx, cy, wx), tile), g.div(g.lerp(cz, cy, wz), tile))
    ad = g.smp('T_rock_face_D', uv, SMP.SAMPLERTYPE_COLOR, 'TexAD')
    an = g.smp('T_rock_face_N', uv, SMP.SAMPLERTYPE_NORMAL, 'TexAN')
    ar = g.smp('T_rock_face_R', uv, SMP.SAMPLERTYPE_MASKS, 'TexAR')
    bd = g.smp('T_mossy_rock_D', uv, SMP.SAMPLERTYPE_COLOR, 'TexBD')
    bn = g.smp('T_mossy_rock_N', uv, SMP.SAMPLERTYPE_NORMAL, 'TexBN')
    br = g.smp('T_mossy_rock_R', uv, SMP.SAMPLERTYPE_MASKS, 'TexBR')
    colA = g.mul(ad, g.vp('Tint', (1, 1, 1)))
    colB = g.mul(bd, g.vp('TopTint', (1, 1, 1)))
    col = g.lerp(colA, colB, wtop)
    pulse = g.sp('Pulse', 0.0)
    col = g.mul(col, g.add(g.mul(pulse, 0.6), 1.0))
    g.prop(col, unreal.MaterialProperty.MP_BASE_COLOR)
    g.prop(g.sat(g.mul(g.lerp(g.mask(ar, 'r'), g.mask(br, 'r'), wtop), 1.1)), unreal.MaterialProperty.MP_ROUGHNESS)
    nrm = g.lerp(g.c3(0, 0, 1), g.lerp(an, bn, wtop), 0.75)
    g.prop(nrm, unreal.MaterialProperty.MP_NORMAL)
    g.prop(g.mul(g.vp('PulseColor', (1, 0.5, 0.1)), g.mul(pulse, 3.0)), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return g.finish()

def build_simple_material():
    """Mesh-UV material (poles, pillars)."""
    g = G('M_NatSimple')
    tc = g.mk(unreal.MaterialExpressionTextureCoordinate)
    sc = g.app(g.sp('UScale', 1.0), g.sp('VScale', 1.0))
    uv = g.mul(tc, sc)
    d = g.smp('T_pine_bark_D', uv, SMP.SAMPLERTYPE_COLOR, 'TexD')
    n = g.smp('T_pine_bark_N', uv, SMP.SAMPLERTYPE_NORMAL, 'TexN')
    r = g.smp('T_pine_bark_R', uv, SMP.SAMPLERTYPE_MASKS, 'TexR')
    g.prop(g.mul(d, g.vp('Tint', (1, 1, 1))), unreal.MaterialProperty.MP_BASE_COLOR)
    g.prop(g.mask(r, 'r'), unreal.MaterialProperty.MP_ROUGHNESS)
    g.prop(n, unreal.MaterialProperty.MP_NORMAL)
    return g.finish()

def build_terrain_material():
    g = G('M_NatTerrain')
    wp = g.mk(unreal.MaterialExpressionWorldPosition)
    wx, wy, wz = g.mask(wp, 'r'), g.mask(wp, 'g'), g.mask(wp, 'b')
    nrm = g.mk(unreal.MaterialExpressionVertexNormalWS)
    nx, ny, nz = g.mask(nrm, 'r'), g.mask(nrm, 'g'), g.mask(nrm, 'b')
    def uvof(a, b, s): return g.app(g.mul(a, s), g.mul(b, s))
    # large-scale variation (cheap sine "noise")
    macro = g.add(g.mul(g.add(g.mul(g.sine(g.mul(wx, 0.00053)), g.sine(g.add(g.mul(wy, 0.00071), 1.3))), 1.0), 0.5), 0.5)
    macro2 = g.add(g.mul(g.add(g.mul(g.sine(g.add(g.mul(wx, 0.0011), g.mul(wy, 0.0009))), g.sine(g.sub(g.mul(wy, 0.0013), g.mul(wx, 0.0004)))), 1.0), 0.5), 0.5)
    # ---- grass / forest floor (planar)
    uvg = uvof(wx, wy, 1.0 / 380.0)
    grass1 = g.smp('T_grass_path_2_D', uvg)
    grass2 = g.smp('T_aerial_grass_rock_D', uvof(wx, wy, 1.0 / 1900.0))
    forest = g.smp('T_forrest_ground_01_D', uvof(wx, wy, 1.0 / 520.0))
    grassN = g.smp('T_grass_path_2_N', uvg, SMP.SAMPLERTYPE_NORMAL)
    grass = g.mul(g.lerp(grass1, g.mul(grass2, 1.25), g.mul(macro, 0.55)), g.c3(0.75, 1.15, 0.55))
    forestF = g.sat(g.mul(g.sub(macro2, 0.35), 2.4))
    ground = g.lerp(grass, g.mul(forest, g.c3(0.8, 1.05, 0.6)), forestF)
    # ---- rock (tri-planar)
    ax = g.pw(g.absn(nx), 4); ay = g.pw(g.absn(ny), 4); az = g.pw(g.absn(nz), 4)
    tot = g.add(g.add(ax, ay), az)
    px, py, pz = g.div(ax, tot), g.div(ay, tot), g.div(az, tot)
    def tri(asset, s):
        sx = g.smp(asset, uvof(wy, wz, s)); sy = g.smp(asset, uvof(wx, wz, s)); sz = g.smp(asset, uvof(wx, wy, s))
        return g.add(g.add(g.mul(sx, px), g.mul(sy, py)), g.mul(sz, pz))
    rockA = tri('T_cliff_side_D', 1.0 / 900.0)
    rockB = tri('T_rock_face_D', 1.0 / 650.0)
    rock = g.mul(g.lerp(rockA, rockB, g.sat(g.mul(g.sub(macro, 0.3), 2.0))), 2.6)
    moss_m = g.mul(g.mul(g.omn(g.ss(1500.0, 3800.0, wz)), g.ss(0.5, 0.85, nz)), 0.65)
    rock = g.mul(rock, g.lerp(g.c3(1, 1, 1), g.c3(0.42, 0.62, 0.25), moss_m))
    # ---- masks
    nzv = g.add(nz, g.mul(g.sub(macro, 0.5), 0.14))
    rock_m = g.omn(g.ss(0.50, 0.74, nzv))
    rock_m = g.mx(rock_m, g.mul(g.ss(5200.0, 7000.0, g.add(wz, g.mul(g.sub(macro2, 0.5), 1400.0))), 0.75))
    snow_m = g.mul(g.ss(7600.0, 9400.0, g.add(wz, g.mul(g.sub(macro, 0.5), 1700.0))), g.add(g.mul(g.ss(0.45, 0.8, nz), 0.65), 0.35))
    col = g.lerp(ground, rock, rock_m)
    col = g.lerp(col, g.c3(0.82, 0.85, 0.9), snow_m)
    shore = g.omn(g.ss(-600.0, -330.0, wz))
    col = g.lerp(col, g.mul(col, g.c3(0.55, 0.54, 0.5)), shore)
    g.prop(col, unreal.MaterialProperty.MP_BASE_COLOR)
    g.prop(g.lerp(0.9, 0.5, snow_m), unreal.MaterialProperty.MP_ROUGHNESS)
    flat = g.c3(0, 0, 1)
    pass  # terrain normal map dropped: procedural mesh has no authored tangents (rendered black)
    return g.finish()

def build_lake_material():
    g = G('M_NatLake')
    g.m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)
    t = g.time()
    wp = g.mk(unreal.MaterialExpressionWorldPosition)
    wx, wy = g.mask(wp, 'r'), g.mask(wp, 'g')
    r1x = g.mul(g.sine(g.add(g.mul(wx, 0.011), g.mul(t, 0.7))), 0.05)
    r1y = g.mul(g.sine(g.sub(g.mul(wy, 0.013), g.mul(t, 0.55))), 0.05)
    r2x = g.mul(g.sine(g.add(g.mul(g.add(wx, wy), 0.027), g.mul(t, 1.2))), 0.03)
    r2y = g.mul(g.sine(g.sub(g.mul(g.sub(wx, wy), 0.031), g.mul(t, 0.9))), 0.03)
    nxy = g.app(g.add(r1x, r2x), g.add(r1y, r2y))
    n = g.norm(g.app(nxy, g.c(1.0)))
    g.prop(n, unreal.MaterialProperty.MP_NORMAL)
    g.prop(g.c3(0.02, 0.07, 0.07), unreal.MaterialProperty.MP_BASE_COLOR)
    g.prop(g.c(0.04), unreal.MaterialProperty.MP_ROUGHNESS)
    g.prop(g.c(0.55), unreal.MaterialProperty.MP_SPECULAR)
    out = g.mk(unreal.MaterialExpressionSingleLayerWaterMaterialOutput)
    g.link(g.c3(0.0006, 0.0018, 0.0013), out, 'ScatteringCoefficients')
    g.link(g.c3(0.011, 0.0035, 0.0045), out, 'AbsorptionCoefficients')
    g.link(g.c(0.0), out, 'PhaseG')
    return g.finish()

def build_fall_material():
    g = G('M_NatFall', unlit=True)
    g.m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    g.m.set_editor_property('two_sided', True)
    tc = g.mk(unreal.MaterialExpressionTextureCoordinate)
    u, v = g.mask(tc, 'r'), g.mask(tc, 'g')
    t = g.time()
    s1 = g.add(g.mul(g.sine(g.add(g.mul(u, 34.0), g.mul(g.sine(g.sub(g.mul(v, 9.0), g.mul(t, 5.5))), 2.5))), 0.5), 0.5)
    s2 = g.add(g.mul(g.sine(g.sub(g.mul(u, 97.0), g.mul(g.sine(g.sub(g.mul(v, 17.0), g.mul(t, 8.0))), 3.0))), 0.5), 0.5)
    streak = g.sat(g.add(g.mul(s1, 0.55), g.mul(s2, 0.45)))
    edge = g.sat(g.mul(g.sub(0.5, g.absn(g.sub(u, 0.5))), 5.0))
    foam = g.pw(streak, 3.0)
    col = g.lerp(g.c3(0.30, 0.45, 0.52), g.c3(1.1, 1.15, 1.2), foam)
    g.prop(g.mul(col, g.sp('Brightness', 1.0)), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.prop(g.mul(edge, g.add(g.mul(streak, 0.45), 0.5)), unreal.MaterialProperty.MP_OPACITY)
    return g.finish()

def build_mist_material():
    g = G('M_NatMist', unlit=True)
    g.m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    g.m.set_editor_property('two_sided', True)
    cv = g.mk(unreal.MaterialExpressionCameraVectorWS)
    pn = g.mk(unreal.MaterialExpressionPixelNormalWS)
    dot = g.mk(unreal.MaterialExpressionDotProduct); g.link(cv, dot, 'A'); g.link(pn, dot, 'B')
    fres = g.pw(g.absn(dot), 1.6)
    df = g.mk(unreal.MaterialExpressionDepthFade, fade_distance_default=600.0)
    g.link(g.mul(fres, g.sp('Density', 0.30)), df, '')
    g.prop(g.c3(0.86, 0.9, 0.95), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.prop(df, unreal.MaterialProperty.MP_OPACITY)
    return g.finish()

def build_flag_material():
    g = G('M_NatFlag')
    g.m.set_editor_property('two_sided', True)
    tc = g.mk(unreal.MaterialExpressionTextureCoordinate)
    u, v = g.mask(tc, 'r'), g.mask(tc, 'g')
    t = g.time()
    wave = g.mul(g.mul(g.sine(g.sub(g.mul(u, 9.0), g.mul(t, 4.5))), 14.0), u)
    off = g.app(g.app(g.c(0.0), wave), g.c(0.0))
    g.prop(off, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    stripe = g.sat(g.mul(g.sub(0.09, g.absn(g.sub(v, 0.5))), 40.0))
    col = g.lerp(g.vp('Color', (0.1, 0.5, 0.15)), g.vp('Color2', (0.95, 0.95, 0.9)), stripe)
    shade = g.add(g.mul(g.sine(g.sub(g.mul(u, 9.0), g.mul(t, 4.5))), 0.12), 0.88)
    g.prop(g.mul(col, shade), unreal.MaterialProperty.MP_BASE_COLOR)
    g.prop(g.c(0.75), unreal.MaterialProperty.MP_ROUGHNESS)
    return g.finish()

def build_crystal_material():
    g = G('M_NatCrystal')
    col = g.vp('Color', (0.4, 0.9, 1.0))
    t = g.time()
    g.prop(g.mul(col, 0.15), unreal.MaterialProperty.MP_BASE_COLOR)
    g.prop(g.c(0.08), unreal.MaterialProperty.MP_ROUGHNESS)
    g.prop(g.mul(col, g.add(g.mul(g.sine(g.mul(t, 2.0)), 0.8), 2.2)), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return g.finish()


def build_leaf_material():
    """Masked two-sided foliage material (Poly Haven plant cards come in with an opaque default material)."""
    g = G('M_NatLeaf')
    g.m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    g.m.set_editor_property('two_sided', True)
    g.m.set_editor_property('opacity_mask_clip_value', 0.45)
    dflt = tex('T_grass_path_2_D')
    d = g.mk(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name='BaseColorTexture', texture=dflt, sampler_type=SMP.SAMPLERTYPE_COLOR)
    n = g.mk(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name='NormalTexture', texture=tex('T_grass_path_2_N'), sampler_type=SMP.SAMPLERTYPE_NORMAL)
    g.prop(g.mul(d, g.vp('Tint', (1, 1, 1))), unreal.MaterialProperty.MP_BASE_COLOR)
    g.prop(n, unreal.MaterialProperty.MP_NORMAL)
    g.prop(g.c(0.85), unreal.MaterialProperty.MP_ROUGHNESS)
        # alpha channel -> opacity mask
    mel.connect_material_property(d, 'A', unreal.MaterialProperty.MP_OPACITY_MASK)
    return g.finish()
M_LEAF = build_leaf_material()
_leaf_cache = {}
def leaf_mi_for(mi_src, tint):
    """Create a masked MI from an imported glTF material instance (reads its BaseColor/Normal texture params)."""
    key = mi_src.get_path_name()
    if key in _leaf_cache: return _leaf_cache[key]
    bt = nt = None
    for t in mi_src.get_editor_property('texture_parameter_values'):
        nm = str(t.get_editor_property('parameter_info').get_editor_property('name'))
        if nm == 'BaseColorTexture': bt = t.get_editor_property('parameter_value')
        elif nm == 'NormalTexture': nt = t.get_editor_property('parameter_value')
    name = 'MI_Leaf_' + mi_src.get_name()
    mi = asset_tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, M_LEAF)
    if bt: mel.set_material_instance_texture_parameter_value(mi, 'BaseColorTexture', bt)
    if nt: mel.set_material_instance_texture_parameter_value(mi, 'NormalTexture', nt)
    mel.set_material_instance_vector_parameter_value(mi, 'Tint', LC(*tint))
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    _leaf_cache[key] = mi
    return mi
def build_pillar_material():
    """Rock pillar with procedural moss: green on up-facing surfaces, in patches (world-space noise) and toward the base."""
    g = G('M_NatPillar')
    tc = g.mk(unreal.MaterialExpressionTextureCoordinate)
    uv = g.mul(tc, g.app(g.sp('UScale', 1.0), g.sp('VScale', 1.0)))
    rock = g.mul(g.smp('T_cliff_side_D', uv), g.vp('Tint', (0.85, 0.85, 0.8)))
    mossd = g.mul(g.smp('T_mossy_rock_D', g.mul(uv, 1.6)), g.c3(0.75, 1.1, 0.6))
    wp = g.mk(unreal.MaterialExpressionWorldPosition)
    wx, wy, wz = g.mask(wp, 'r'), g.mask(wp, 'g'), g.mask(wp, 'b')
    vn = g.mk(unreal.MaterialExpressionVertexNormalWS)
    nz = g.mask(vn, 'b')
    noise = g.add(g.mul(g.mul(g.sine(g.add(g.mul(wx, 0.013), g.mul(wz, 0.011))), g.sine(g.sub(g.mul(wy, 0.017), g.mul(wz, 0.009)))), 0.5), 0.5)
    patch = g.sat(g.mul(g.sub(noise, 0.42), 3.0))
    low = g.omn(g.ss(300.0, 1600.0, wz))
    moss = g.sat(g.add(g.add(g.mul(patch, 0.75), g.mul(low, 0.5)), g.mul(g.ss(0.2, 0.8, nz), 0.5)))
    g.prop(g.lerp(rock, mossd, moss), unreal.MaterialProperty.MP_BASE_COLOR)
    g.prop(g.c(0.88), unreal.MaterialProperty.MP_ROUGHNESS)
    return g.finish()
# ---------------------------------------------------------------- Minecraft-style block textures (16x16 pixel art, generated here, nearest-neighbour sampled)
import zlib, struct
BLOCK_DIR = '/Game/Course/Blocks'
def _png(path, rows):
    h = len(rows); w = len(rows[0])
    raw = b''.join(b'\x00' + bytes([ch for px in row for ch in px]) for row in rows)
    def chunk(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))
_GRASS = [(86, 150, 44), (98, 168, 52), (77, 136, 38), (110, 184, 62), (68, 122, 34), (92, 158, 47), (104, 176, 58)]
_DIRT = [(134, 96, 67), (121, 85, 58), (148, 106, 74), (106, 74, 50), (128, 90, 62), (116, 80, 54)]
def _px_top(rng):
    rows = [[rng.choice(_GRASS) for _x in range(16)] for _y in range(16)]
    for _ in range(6): rows[rng.randrange(16)][rng.randrange(16)] = (126, 200, 74)
    return rows
def _px_side(rng):
    rows = [[rng.choice(_DIRT) for _x in range(16)] for _y in range(16)]
    for x in range(16):
        L = rng.choice((2, 3, 3, 4, 4, 5))
        for y in range(L):
            rows[y][x] = rng.choice(_GRASS) if y < L - 1 or rng.random() < 0.5 else rng.choice(_DIRT)
    return rows
def _px_dirt(rng):
    rows = [[rng.choice(_DIRT) for _x in range(16)] for _y in range(16)]
    for _ in range(9): rows[rng.randrange(16)][rng.randrange(16)] = rng.choice(((118, 118, 118), (140, 140, 140), (96, 96, 96)))
    return rows
def _darken(rows, f): return [[(int(r * f), int(g * f), int(b * f)) for (r, g, b) in row] for row in rows]
def _cracks(rows, rng, n):
    for _ in range(n):
        x = rng.randrange(16); y = rng.randrange(16)
        for _s in range(rng.randrange(8, 14)):
            rows[y % 16][x % 16] = (44, 30, 22)
            x += rng.choice((-1, 0, 1)); y += rng.choice((0, 1, 1))
    return rows
def make_block_textures(do_import=False):
    # NOTE: asset import crashes UnrealEditor-Cmd (Slate); the textures are imported once by Scripts\ImportBlocks.py (full editor, -nullrhi)
    if not do_import:
        for nm in ('T_mc_grass_top', 'T_mc_grass_side', 'T_mc_dirt', 'T_mc_crack_top', 'T_mc_crack_side', 'T_mc_crack_dirt'):
            if unreal.load_asset('%s/%s' % (BLOCK_DIR, nm)) is None: raise RuntimeError('run Scripts\\ImportBlocks.py first: missing ' + nm)
        log('block textures present'); return
    if eal.does_directory_exist(BLOCK_DIR): eal.delete_directory(BLOCK_DIR)
    eal.make_directory(BLOCK_DIR)
    out_dir = os.path.join(unreal.Paths.project_saved_dir(), 'PJTex')
    os.makedirs(out_dir, exist_ok=True)
    r1 = random.Random(7)
    top, side, dirt = _px_top(r1), _px_side(r1), _px_dirt(r1)
    r2 = random.Random(11)
    defs = {'T_mc_grass_top': top, 'T_mc_grass_side': side, 'T_mc_dirt': dirt,
            'T_mc_crack_top': _cracks(_darken(top, 0.78), r2, 4), 'T_mc_crack_side': _cracks(_darken(side, 0.72), r2, 4), 'T_mc_crack_dirt': _cracks(_darken(dirt, 0.7), r2, 3)}
    tasks = []
    for nm, rows in defs.items():
        p = os.path.join(out_dir, nm + '.png'); _png(p, rows)
        t = unreal.AssetImportTask()
        t.set_editor_property('filename', p); t.set_editor_property('destination_path', BLOCK_DIR)
        t.set_editor_property('destination_name', nm); t.set_editor_property('replace_existing', True)
        t.set_editor_property('automated', True); t.set_editor_property('save', True)
        tasks.append(t)
    asset_tools.import_asset_tasks(tasks)
    for nm in defs:
        tx = unreal.load_asset('%s/%s' % (BLOCK_DIR, nm))
        if tx is None: raise RuntimeError('block texture import failed: ' + nm)
        tx.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
        tx.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        tx.set_editor_property('never_stream', True)
        tx.set_editor_property('address_x', unreal.TextureAddress.TA_WRAP); tx.set_editor_property('address_y', unreal.TextureAddress.TA_WRAP)
        eal.save_loaded_asset(tx)
    log('block textures ready: %s' % ', '.join(defs))
make_block_textures(bool(globals().get('PJ_BLOCKS_ONLY')))
if globals().get('PJ_BLOCKS_ONLY'): raise StopIteration('blocks imported')
def btex(nm): return unreal.load_asset('%s/%s' % (BLOCK_DIR, nm))

def build_block_material():
    """Minecraft grass-block look for every platform: box-mapped in object space, 1 block = TileCm, nearest-sampled 16x16 textures
    (grass top, dirt side with a grassy fringe, dirt bottom) + an optional top-edge stripe and the Pulse flash (disappearing platforms)."""
    g = G('M_NatSurface')
    wp = g.mk(unreal.MaterialExpressionWorldPosition)
    lp = g.mk(unreal.MaterialExpressionTransformPosition)
    lp.set_editor_property('transform_source_type', unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    lp.set_editor_property('transform_type', unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    g.link(wp, lp, '')
    size = g.vp('SizeCm', (100, 100, 100))
    cm = g.mul(g.mul(lp, size), 0.01)
    cx, cy, cz = g.mask(cm, 'r'), g.mask(cm, 'g'), g.mask(cm, 'b')
    hx, hy, hz = g.mul(g.mask(size, 'r'), 0.5), g.mul(g.mask(size, 'g'), 0.5), g.mul(g.mask(size, 'b'), 0.5)
    n = g.mul(lp, 0.02)
    nx, nz = g.mask(n, 'r'), g.mask(n, 'b')
    wx = g.sat(g.mul(g.sub(g.absn(nx), 0.998), 2000.0))
    wtop = g.sat(g.mul(g.sub(nz, 0.998), 2000.0))
    wbot = g.sat(g.mul(g.sub(g.mul(nz, -1.0), 0.998), 2000.0))
    tile = g.sp('TileCm', 100.0)
    uv_top = g.app(g.div(cx, tile), g.div(cy, tile))
    uv_side = g.app(g.div(g.lerp(cx, cy, wx), tile), g.div(g.sub(hz, cz), tile))     # v = distance below the top edge
    def samp(par, default, uv):
        e = g.mk(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=par, texture=btex(default), sampler_type=SMP.SAMPLERTYPE_COLOR)
        g.link(uv, e, 'UVs'); return e
    t_top = g.mul(samp('TexTop', 'T_mc_grass_top', uv_top), g.vp('TopTint', (1, 1, 1)))
    t_side = g.mul(samp('TexSide', 'T_mc_grass_side', uv_side), g.vp('Tint', (1, 1, 1)))
    t_bot = g.mul(samp('TexBottom', 'T_mc_dirt', uv_top), g.vp('Tint', (1, 1, 1)))
    col = g.lerp(g.lerp(t_side, t_top, wtop), t_bot, wbot)
    # top-edge stripe (platform type marker): distance (cm) to the nearest top edge
    ex = g.sub(hx, g.absn(cx)); ey = g.sub(hy, g.absn(cy))
    edge = g.sub(g.add(ex, ey), g.mx(ex, ey))                         # min(ex, ey)
    stripe = g.mul(g.sat(g.mul(g.sub(g.sp('StripeW', 0.0), edge), 8.0)), wtop)
    scol = g.vp('StripeColor', (1, 1, 1))
    col = g.lerp(col, scol, stripe)
    pulse = g.sp('Pulse', 0.0)
    col = g.mul(col, g.add(g.mul(pulse, 0.6), 1.0))
    g.prop(col, unreal.MaterialProperty.MP_BASE_COLOR)
    g.prop(g.c(0.95), unreal.MaterialProperty.MP_ROUGHNESS)
    emis = g.add(g.mul(g.vp('PulseColor', (1, 0.5, 0.1)), g.mul(pulse, 3.0)), g.mul(g.mul(scol, stripe), 0.35))
    g.prop(emis, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return g.finish()

M_PILLAR = build_pillar_material()
M_SURF = build_block_material()
M_SIMPLE = build_simple_material()
M_TERRAIN = build_terrain_material()
M_LAKE = build_lake_material()
M_FALL = build_fall_material()
M_MIST = build_mist_material()
M_FLAG = build_flag_material()
M_CRYSTAL = build_crystal_material()
log('master materials ready %.0fs' % (time.time() - T0))

def make_mi(name, parent, vecs=None, scal=None, texs=None):
    path = '%s/%s' % (MAT_DIR, name)
    if eal.does_asset_exist(path):
        mi = unreal.load_asset(path)
    else:
        mi = asset_tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    for k, v in (vecs or {}).items():
        mel.set_material_instance_vector_parameter_value(mi, k, LC(*v) if len(v) == 4 else LC(v[0], v[1], v[2], 1.0))
    for k, v in (scal or {}).items():
        mel.set_material_instance_scalar_parameter_value(mi, k, float(v))
    for k, v in (texs or {}).items():
        mel.set_material_instance_texture_parameter_value(mi, k, v if not isinstance(v, str) else tex(v))
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    return mi

# platform "recipes" (Minecraft grass blocks): tint of the dirt sides, tint of the grass top, pulse colour, textures, top-edge stripe (width cm, colour)
_GR = ('T_mc_grass_top', 'T_mc_grass_side', 'T_mc_dirt')
_CR = ('T_mc_crack_top', 'T_mc_crack_side', 'T_mc_crack_dirt')
RECIPES = {
    'start':        dict(tex=_GR, side=(1, 1, 1), top=(1, 1, 1), pulse=(1, 1, 1), stripe=(0.0, (1, 1, 1))),
    'static':       dict(tex=_GR, side=(1, 1, 1), top=(1, 1, 1), pulse=(1, 1, 1), stripe=(0.0, (1, 1, 1))),
    'pad_check':    dict(tex=_GR, side=(1, 1, 1), top=(1, 1, 1), pulse=(0.3, 1.0, 0.3), stripe=(12.5, (1.0, 0.82, 0.2))),
    'pad_finish':   dict(tex=_GR, side=(1.1, 1.0, 0.9), top=(1.05, 1.05, 0.9), pulse=(1.0, 0.8, 0.2), stripe=(25.0, (1.0, 0.75, 0.1))),
    'moving':       dict(tex=_GR, side=(0.95, 1.0, 1.05), top=(0.95, 1.05, 1.05), pulse=(1, 0.7, 0.3), stripe=(12.5, (0.15, 0.75, 1.0))),
    'rotating':     dict(tex=_GR, side=(1.0, 0.95, 0.9), top=(1.0, 1.0, 0.95), pulse=(1, 0.7, 0.3), stripe=(12.5, (1.0, 0.45, 0.08))),
    'disappearing': dict(tex=_GR, side=(1.25, 1.12, 0.8), top=(1.35, 1.25, 0.6), pulse=(1.0, 0.45, 0.05), stripe=(12.5, (1.0, 0.95, 0.3))),
    'crumbling':    dict(tex=_CR, side=(0.85, 0.7, 0.62), top=(0.9, 0.78, 0.7), pulse=(1.0, 0.25, 0.1), stripe=(9.0, (0.85, 0.15, 0.08))),
}
_mi_cache = {}
def surf_mi(kind, sx, sy, sz):
    key = (kind, int(sx), int(sy), int(sz))
    if key not in _mi_cache:
        r = RECIPES[kind]
        _mi_cache[key] = make_mi('MI_%s_%dx%dx%d' % (kind, sx, sy, sz), M_SURF,
            vecs={'Tint': r['side'], 'TopTint': r['top'], 'PulseColor': r['pulse'], 'SizeCm': (sx, sy, sz), 'StripeColor': r['stripe'][1]},
            scal={'TileCm': 100.0, 'Pulse': 0.0, 'StripeW': r['stripe'][0]},
            texs={'TexTop': btex(r['tex'][0]), 'TexSide': btex(r['tex'][1]), 'TexBottom': btex(r['tex'][2])})
    return _mi_cache[key]
class _Mats(dict):
    pass
mats = _Mats()
mats['checkpoint'] = make_mi('MI_Pole_Wood', M_SIMPLE, vecs={'Tint': (0.9, 0.8, 0.7)}, scal={'UScale': 2.0, 'VScale': 3.0},
                             texs={'TexD': 'T_pine_bark_D', 'TexN': 'T_pine_bark_N', 'TexR': 'T_pine_bark_R'})
mats['finish'] = make_mi('MI_Pillar_Gold', M_SIMPLE, vecs={'Tint': (1.4, 1.15, 0.7)}, scal={'UScale': 2.0, 'VScale': 5.0},
                         texs={'TexD': 'T_cliff_side_D', 'TexN': 'T_cliff_side_N', 'TexR': 'T_cliff_side_R'})
mats['pillar'] = make_mi('MI_Pillar_Rock', M_PILLAR, vecs={'Tint': (0.85, 0.85, 0.8)}, scal={'UScale': 1.0, 'VScale': 1.0})
mi_flag_green = make_mi('MI_Flag_Green', M_FLAG, vecs={'Color': (0.08, 0.5, 0.14), 'Color2': (0.95, 0.95, 0.85)})
mi_flag_gold = make_mi('MI_Flag_Gold', M_FLAG, vecs={'Color': (0.9, 0.62, 0.08), 'Color2': (0.95, 0.12, 0.08)})
mi_crystal = make_mi('MI_Crystal_Cyan', M_CRYSTAL, vecs={'Color': (0.35, 0.95, 1.0)})
mi_terrain = M_TERRAIN
log('material instances ready %.0fs' % (time.time() - T0))

# ---------------------------------------------------------------- procedural static meshes
def make_mesh(name, verts, uvs, tris, material, nanite=False, collision=False, flip=False):
    path = '%s/%s' % (GEN_DIR, name)
    if eal.does_asset_exist(path): eal.delete_asset(path)
    sm = eal.duplicate_asset('/Engine/BasicShapes/Plane.Plane', path)
    d = sm.create_static_mesh_description(sm)
    pg = d.create_polygon_group()
    d.set_polygon_group_material_slot_name(pg, 'Main')
    vids = []
    for (x, y, z) in verts:
        vids.append(d.create_vertex())
        d.set_vertex_position(vids[-1], unreal.Vector(x, y, z))
    vi = []
    for k, v in enumerate(vids):
        i = d.create_vertex_instance(v)
        d.set_vertex_instance_uv(i, unreal.Vector2D(uvs[k][0], uvs[k][1]), 0)
        vi.append(i)
    acc = [[0.0, 0.0, 0.0] for _ in verts]
    zsum = 0.0
    for (a, b, c) in tris:
        if flip: b, c = c, b
        d.create_triangle(pg, [vi[a], vi[b], vi[c]])
        pa, pb, pc = verts[a], verts[b], verts[c]
        e1 = (pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2]); e2 = (pc[0] - pa[0], pc[1] - pa[1], pc[2] - pa[2])
        cr = (e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0])
        zsum += cr[2]
        for q in (a, b, c):
            acc[q][0] += cr[0]; acc[q][1] += cr[1]; acc[q][2] += cr[2]
    log('normals set for %s (sum cross z = %.3g)' % (name, zsum))
    if nanite:
        ns = sm.get_editor_property('nanite_settings')
        ns.set_editor_property('enabled', True)
        sm.set_editor_property('nanite_settings', ns)
    sm.build_from_static_mesh_descriptions([d], False)
    sm.set_material(0, material)
    bs = sm.get_editor_property('body_setup')
    if collision:
        bs.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    eal.save_loaded_asset(sm)
    log('mesh %s: %d verts %d tris (%.0fs)' % (name, len(verts), len(tris), time.time() - T0))
    return sm



# =====================================================================
#  Level + spawn helpers
# =====================================================================
if not eal.does_directory_exist(MAP_DIR):
    eal.make_directory(MAP_DIR)
map_path = '%s/%s' % (MAP_DIR, MAP_NAME)
if eal.does_asset_exist(map_path):
    eal.delete_asset(map_path)
ok = les.new_level(map_path)
log('new_level(%s) -> %s' % (map_path, ok))
if not ok:
    raise RuntimeError('new_level failed')
for a in eas.get_all_level_actors():
    if a.get_class().get_name() in ('DirectionalLight', 'SkyLight', 'SkyAtmosphere', 'ExponentialHeightFog', 'VolumetricCloud', 'StaticMeshActor', 'PlayerStart'):
        eas.destroy_actor(a)

cube = unreal.load_asset('/Engine/BasicShapes/Cube.Cube')
plane = unreal.load_asset('/Engine/BasicShapes/Plane.Plane')
sphere = unreal.load_asset('/Engine/BasicShapes/Sphere.Sphere')
cone = unreal.load_asset('/Engine/BasicShapes/Cone.Cone')

def spawn(cls, x, y, z, yaw=0.0):
    a = eas.spawn_actor_from_class(cls, V(x, y, z))
    if a is None:
        raise RuntimeError('spawn failed for %s' % cls)
    if yaw:
        a.set_actor_rotation(unreal.Rotator(0.0, 0.0, yaw), False)
    return a

def label(a, name): a.set_actor_label(name)

solids = []     # (name, xlo, xhi, ylo, yhi, zlo, zhi)
route = []      # (name, xlo, xhi, top, ride_to_next)
pillars_todo = []   # (name, cx, cy, bottom_z, radius)
pad_edges = []      # (cx, cy, top, sx, sy)
islands_todo = []   # (name, cx, cy, bottom_z, width)  floating-island underside for platforms above PILLAR_MAXZ
spires_todo = []    # (name, cx, cy, top_z, radius)
PILLAR_MAXZ = 4200.0

def rec(name, cx, cy, top, sx, sy, sz, off=(0, 0, 0), spin=False):
    hx, hy = sx / 2.0, sy / 2.0
    if spin:
        hx = hy = math.hypot(sx, sy) / 2.0
    xs = (cx - hx, cx + hx + off[0]) if off[0] >= 0 else (cx - hx + off[0], cx + hx)
    ys = (cy - hy, cy + hy + off[1]) if off[1] >= 0 else (cy - hy + off[1], cy + hy)
    zlo = top - sz + min(0, off[2]); zhi = top + max(0, off[2])
    solids.append((name, xs[0], xs[1], ys[0], ys[1], zlo, zhi))

def R(name, cx, sx, top, ride=False):
    route.append((name, cx - sx / 2.0, cx + sx / 2.0, top, ride))

def static_box(name, cx, cy, top, sx, sy, sz, mat, record=True):
    a = spawn(unreal.StaticMeshActor, cx, cy, top - sz / 2.0)
    comp = a.static_mesh_component
    comp.set_editor_property('static_mesh', cube)
    a.set_actor_scale3d(V(sx / 100.0, sy / 100.0, sz / 100.0))
    comp.set_material(0, surf_mi(mat, sx, sy, sz))
    label(a, name)
    if record:
        rec(name, cx, cy, top, sx, sy, sz)
        if top < PILLAR_MAXZ:
            pillars_todo.append((name, cx, cy, top - sz, min(sx, sy) * 0.36))
            pad_edges.append((cx, cy, top, sx, sy))
        else:
            islands_todo.append((name, cx, cy, top - sz, min(sx, sy)))
    return a

def jp(cls, name, cx, cy, top, size, mat, off=(0, 0, 0), spin=False, **props):
    a = spawn(cls, cx, cy, top - size[2] / 2.0)
    a.set_editor_property('platform_size', V(*size))
    for k, v in props.items():
        a.set_editor_property(k, v)
    a.mesh.set_relative_scale3d(V(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    a.mesh.set_material(0, surf_mi(mat, size[0], size[1], size[2]))
    label(a, name)
    rec(name, cx, cy, top, size[0], size[1], size[2], off, spin)
    return a

def flag_mesh(width, height, name):
    nu, nv = 18, 7
    verts = []; uvs = []
    for j in range(nv + 1):
        for i in range(nu + 1):
            verts.append((i * width / nu, 0.0, -j * height / nv)); uvs.append((i / float(nu), j / float(nv)))
    tris = NT.grid_mesh_tris(nu + 1, nv + 1)
    return make_mesh(name, verts, uvs, tris, M_FLAG)
SM_FLAG_S = flag_mesh(130.0, 90.0, 'SM_Flag_Small')
SM_FLAG_L = flag_mesh(300.0, 190.0, 'SM_Flag_Large')

def decor_mesh(name, mesh, x, y, z, sx, sy, sz, mat, rot=(0.0, 0.0, 0.0)):
    a = spawn(unreal.StaticMeshActor, x, y, z)
    comp = a.static_mesh_component
    comp.set_editor_property('static_mesh', mesh)
    a.set_actor_scale3d(V(sx, sy, sz))
    a.set_actor_rotation(unreal.Rotator(rot[0], rot[1], rot[2]), False)
    comp.set_material(0, mat)
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    label(a, name)
    return a

def checkpoint(name, x, y, z, order):
    c = spawn(unreal.Checkpoint, x, y, z)
    c.set_editor_property('order', order)
    c.marker.set_material(0, mats['checkpoint'])
    label(c, name)
    decor_mesh(name + '_Banner', SM_FLAG_S, x + 12, y, z + 296, 1, 1, 1, mi_flag_green)
    return c

T = 40.0
TOP0 = 50.0
MAX_STEP, MAX_GAP = 90.0, 320.0                 # main route limits (no boosts)
ALT_MAX_STEP, ALT_MAX_GAP = 200.0, 450.0         # optional shortcuts that need the jump boost (JumpZ x1.5)
LANE_A, LANE_B, LANE_C = -1500.0, 1500.0, 0.0    # y of the three climbing lanes (A: +X, B: -X, C: +X)

POS = {}                 # name -> (cx, cy, top)
route = []               # main route: (name, cx, cy, hx, hy, top, ride_to_next)
alt_route = []           # optional shortcut
cur = {'ex': 0.0, 'ey': 0.0, 'h': (1, 0), 'top': TOP0, 'cx': 0.0, 'cy': 0.0, 'half': 0.0, 'cp': 0}
SECTIONS = []            # (name, first element, last top) for the report

def RR(name, cx, cy, hx, hy, top, ride=False, lst=None):
    (route if lst is None else lst).append((name, cx, cy, hx, hy, top, ride))
    POS[name] = (cx, cy, top)

def yaw_of(h): return math.degrees(math.atan2(h[1], h[0]))
def lane_pt(gap, length, lat=0.0):
    hx, hy = cur['h']; px, py = -hy, hx
    lx = cur['ex'] + hx * (gap + length / 2.0); ly = cur['ey'] + hy * (gap + length / 2.0)
    return lx, ly, lx + px * lat, ly + py * lat
def wsize(length, width): return (length, width) if cur['h'][0] != 0 else (width, length)
def set_edge(lx, ly, length):
    cur['ex'] = lx + cur['h'][0] * length / 2.0; cur['ey'] = ly + cur['h'][1] * length / 2.0

def checkpoint(name, x, y, z, order, yaw=0.0):
    c = spawn(unreal.Checkpoint, x, y, z, yaw)
    c.set_editor_property('order', order)
    c.marker.set_material(0, mats['checkpoint'])
    label(c, name)
    decor_mesh(name + '_Banner', SM_FLAG_S, x + 12, y, z + 296, 1, 1, 1, mi_flag_green, rot=(0.0, 0.0, yaw))
    return c

def stone(name, length, width, gap, step=0.0, mat='static', lat=0.0, order=None, face=None):
    lx, ly, cx, cy = lane_pt(gap, length, lat)
    cur['top'] += step
    sx, sy = wsize(length, width)
    static_box(name, cx, cy, cur['top'], sx, sy, T, mat)
    RR(name, cx, cy, sx / 2.0, sy / 2.0, cur['top'])
    set_edge(lx, ly, length)
    cur['cx'], cur['cy'], cur['half'] = cx, cy, max(sx, sy) / 2.0
    if order:
        checkpoint('Checkpoint_%d' % order, cx, cy, cur['top'], order, yaw_of(face or cur['h']))
        cur['cp'] = order
    return cx, cy

def spinner(name, gap, step, dps):
    lx, ly, cx, cy = lane_pt(gap, 450.0)
    cur['top'] += step
    jp(unreal.RotatingPlatform, name, cx, cy, cur['top'], (450, 450, T), 'rotating', spin=True, degrees_per_second=dps)
    RR(name, cx, cy, 225.0, 225.0, cur['top'])
    set_edge(lx, ly, 450.0)

def crumble(name, gap, step, delay):
    lx, ly, cx, cy = lane_pt(gap, 300.0)
    cur['top'] += step
    jp(unreal.CrumblingPlatform, name, cx, cy, cur['top'], (300, 300, T), 'crumbling', crumble_delay=delay, respawn_delay=4.0)
    RR(name, cx, cy, 150.0, 150.0, cur['top'])
    set_edge(lx, ly, 300.0)

def block(name, i, gap, step, on, off, wave, warn, lat=0.0):
    lx, ly, cx, cy = lane_pt(gap, 250.0, lat)
    cur['top'] += step
    jp(unreal.DisappearingPlatform, name, cx, cy, cur['top'], (250, 250, T), 'disappearing',
       on_time=on, off_time=off, start_offset=-wave * i, warning_time=warn)
    RR(name, cx, cy, 125.0, 125.0, cur['top'])
    set_edge(lx, ly, 250.0)

def mover(name, length, gap, travel, speed, pause, step=0.0):
    hx, hy = cur['h']
    lx, ly, cx, cy = lane_pt(gap, length)
    cur['top'] += step
    sx, sy = wsize(length, 400.0)
    off = (hx * travel, hy * travel, 0.0)
    jp(unreal.MovingPlatform, name, cx, cy, cur['top'], (sx, sy, T), 'moving', off=off, target_offset=V(*off), speed=speed, pause_at_ends=pause)
    RR(name + '@start', cx, cy, sx / 2.0, sy / 2.0, cur['top'], ride=True)
    RR(name + '@end', cx + off[0], cy + off[1], sx / 2.0, sy / 2.0, cur['top'])
    set_edge(lx + off[0], ly + off[1], length)

def lift(name, gap, travel, speed, pause):
    lx, ly, cx, cy = lane_pt(gap, 400.0)
    off = (0.0, 0.0, travel)
    jp(unreal.MovingPlatform, name, cx, cy, cur['top'], (400, 400, T), 'moving', off=off, target_offset=V(*off), speed=speed, pause_at_ends=pause)
    RR(name + '@bottom', cx, cy, 200.0, 200.0, cur['top'], ride=True)
    cur['top'] += travel
    RR(name + '@top', cx, cy, 200.0, 200.0, cur['top'])
    set_edge(lx, ly, 400.0)

def begin_turn(h):
    cur['h'] = h
    cur['ex'] = cur['cx'] + h[0] * cur['half']; cur['ey'] = cur['cy'] + h[1] * cur['half']
def fit_gap(target, n, slen, plen):
    hx, hy = cur['h']
    dist = (target - cur['ey']) * hy if hy else (target - cur['ex']) * hx
    return (dist - n * slen - plen / 2.0) / (n + 1.0) - 0.0

def section(title): SECTIONS.append((title, len(route), cur['top']))

# ======================================================================================
#  LANE A  (heading +X, y = LANE_A):  start, warm-up, bridge + lift, spinners
# ======================================================================================
static_box('StartPad', 0, LANE_A, TOP0, 1000, 1000, 100, 'start')
RR('StartPad', 0, LANE_A, 500.0, 500.0, TOP0)
cur.update(ex=500.0, ey=LANE_A, cx=0.0, cy=LANE_A, half=500.0)
ps = spawn(unreal.PlayerStart, 0, LANE_A, 150)
label(ps, 'PlayerStart')

section('1 Warm-up stones')
for i, (g, s) in enumerate(zip((200, 220, 240, 260), (0, 20, 30, 40))):
    stone('Stone_%d' % (i + 1), 300, 300, g, s)
stone('Pad_Checkpoint1', 700, 700, 240, 30, 'pad_check', order=1)

section('2 Moving bridge + first lift')
mover('Mover_Bridge', 400, 240, 700, 280.0, 1.5, 20)
stone('Pad_2', 400, 400, 260, 30)
lift('Mover_Lift_1', 260, 350, 110.0, 2.5)
stone('Pad_Checkpoint2', 600, 600, 260, 0, 'pad_check', order=2)

section('3 Slow spinners')
for i, (g, s, d) in enumerate(zip((260, 270, 280), (45, 50, 55), (55.0, -80.0, 105.0))):
    spinner('Spinner_A%d' % (i + 1), g, s, d)
stone('Pad_Checkpoint3', 600, 600, 250, 60, 'pad_check', order=3, face=(0, 1))

# ---- switchback A -> B (heading +Y)
begin_turn((0, 1))
n = 4; g = fit_gap(LANE_B, n, 350.0, 800.0)
for i in range(n): stone('Turn_AB_%d' % (i + 1), 350, 350, g, 50)
stone('Pad_B0', 800, 800, g, 50)
SPEED1 = POS['Pad_B0']

# ======================================================================================
#  LANE B  (heading -X, y = LANE_B): appearing blocks, crumbling run, second lift
# ======================================================================================
begin_turn((-1, 0))
section('4 Appearing blocks I')
for i, g in enumerate((200, 215, 230, 245, 255, 270, 280)):
    block('Block_B%d' % (i + 1), i, g, 35, 1.8, 1.8, 0.85, 0.45, 80.0 if i % 2 else -80.0)
stone('Pad_Checkpoint4', 700, 700, 260, 40, 'pad_check', order=4)
JUMP1 = POS['Pad_Checkpoint4']

section('5 Crumbling run + second lift')
crumble_c = []
for i, (g, d) in enumerate(zip((250, 265, 280, 295, 310), (0.50, 0.44, 0.38, 0.34, 0.30))):
    crumble('Crumble_B%d' % (i + 1), g, 40, d)
    crumble_c.append(POS['Crumble_B%d' % (i + 1)])
stone('Pad_B2', 500, 500, 280, 50)
PADB2 = POS['Pad_B2']
lift('Mover_Lift_2', 260, 350, 130.0, 2.0)
stone('Pad_Checkpoint5', 600, 600, 260, 0, 'pad_check', order=5, face=(0, -1))

# ---- switchback B -> C (heading -Y)
begin_turn((0, -1))
n = 1; g = fit_gap(LANE_C, n, 300.0, 800.0)
stone('Turn_BC_1', 300, 300, g, 70)
stone('Pad_C0', 800, 800, g, 70)
SPEED2 = POS['Pad_C0']

# ======================================================================================
#  LANE C  (heading +X, y = LANE_C): fast spinners + crumbles, long fast movers, summit gauntlet
# ======================================================================================
begin_turn((1, 0))
section('6 Fast spinners + quick crumbles')
for i, (g, s, d) in enumerate(zip((270, 280, 280), (60, 60, 60), (85.0, -115.0, 145.0))):
    spinner('Spinner_C%d' % (i + 1), g, s, d)
for i, d in enumerate((0.40, 0.35, 0.30, 0.27)):
    crumble('Crumble_C%d' % (i + 1), 305, 60, d)
stone('Pad_Checkpoint6', 600, 600, 280, 60, 'pad_check', order=6)

section('7 Long fast movers + third lift')
mover('Mover_C1', 500, 260, 1300, 430.0, 0.6, 0)
stone('Pad_7', 400, 400, 280, 70)
lift('Mover_Lift_3', 260, 400, 150.0, 1.8)
stone('Pad_Checkpoint7', 600, 600, 260, 0, 'pad_check', order=7)
JUMP2 = POS['Pad_Checkpoint7']

section('8 Summit gauntlet')
for i in range(6):
    block('Block_C%d' % (i + 1), i, 310, 75, 1.4, 1.8, 0.9, 0.4, 80.0 if i % 2 else -80.0)
stone('Pad_8', 400, 400, 300, 80)
SPEED3 = POS['Pad_8']
lift('Mover_Lift_4', 280, 400, 170.0, 1.5)
mover('Mover_Final', 500, 300, 1400, 520.0, 0.5, 85)
stone('Pad_Checkpoint8', 1000, 1000, 300, 85, 'pad_check', order=8)

# ======================================================================================
#  UPPER COURSE (v3, "Only Up" style): ledge-grab staircase -> spire spiral -> disappearing bridge -> lift chain -> beams
#  -> second spire spiral -> ledge-grab tower -> summit gauntlet.  All relative to the previous element; the validator below checks every hop.
# ======================================================================================
LEDGE_STEP, LEDGE_GAP = 190.0, 140.0            # max hop that the ledge grab covers (checked by test D)
HEAD = {}
RING_TH = {}
def turn(h):
    n_, px, py, hx, hy, tp, _r = route[-1]
    cur['cx'], cur['cy'], cur['top'] = px, py, tp
    cur['half'] = hx if h[0] != 0 else hy
    begin_turn(h)
def axis_dir(vx, vy):
    if abs(vx) >= abs(vy): return (1 if vx > 0 else -1, 0)
    return (0, 1 if vy > 0 else -1)
def ring_pos(c, R, th): return (c[0] + R * math.cos(math.radians(th)), c[1] + R * math.sin(math.radians(th)))
def box_gap(a, b):
    gx = max(0.0, abs(a[0] - b[0]) - a[2] - b[2]); gy = max(0.0, abs(a[1] - b[1]) - a[3] - b[3])
    return math.hypot(gx, gy), (gx > 0.0 or gy > 0.0)
def place_kind(kind, name, cx, cy, top, i):
    if kind == 'crumble':
        jp(unreal.CrumblingPlatform, name, cx, cy, top, (300, 300, T), 'crumbling', crumble_delay=0.5, respawn_delay=4.0); hs = 150.0
    elif kind == 'block':
        jp(unreal.DisappearingPlatform, name, cx, cy, top, (250, 250, T), 'disappearing', on_time=2.1, off_time=1.6, start_offset=-0.85 * i, warning_time=0.5); hs = 125.0
    else:
        static_box(name, cx, cy, top, 300, 300, T, 'static'); hs = 150.0
    RR(name, cx, cy, hs, hs, top)
    return hs
def abs_stone(name, cx, cy, top, sx, sy, mat='static', order=None, yaw=0.0):
    static_box(name, cx, cy, top, sx, sy, T, mat)
    RR(name, cx, cy, sx / 2.0, sy / 2.0, top)
    cur['cx'], cur['cy'], cur['half'], cur['top'] = cx, cy, max(sx, sy) / 2.0, top
    if order:
        checkpoint('Checkpoint_%d' % order, cx, cy, top, order, yaw); cur['cp'] = order
def spiral(prefix, c, R, th0, dirn, sweep, step, gap_t, kind_fn, R_pad, pad_name, order, pad_step=40.0):
    """stones on a ring around the spire centre c, each one `step` higher; angular step searched so the edge gap is ~gap_t; ends with a checkpoint pad."""
    pn = route[-1]; prev = (pn[1], pn[2], pn[3], pn[4]); top = pn[5]
    th = th0; swept = 0.0; i = 0
    while True:
        i += 1
        kind = kind_fn(i)
        hs = 125.0 if kind == 'block' else 150.0
        dth = 0.0
        if i > 1:
            dth = 4.0
            while dth < 80.0:
                p = ring_pos(c, R, th + dirn * dth)
                g, sep = box_gap(prev, (p[0], p[1], hs, hs))
                if sep and g >= gap_t: break
                dth += 0.5
            if swept + dth > sweep - 14.0: break
        th += dirn * dth; swept += dth
        p = ring_pos(c, R, th)
        top += step
        nm = '%s_%d' % (prefix, i)
        place_kind(kind, nm, p[0], p[1], top, i)
        RING_TH[nm] = th
        prev = (p[0], p[1], hs, hs)
    dth = 4.0
    while dth < 90.0:
        p = ring_pos(c, R_pad, th + dirn * dth)
        g, sep = box_gap(prev, (p[0], p[1], 350.0, 350.0))
        if sep and g >= gap_t: break
        dth += 0.5
    th += dirn * dth
    p = ring_pos(c, R_pad, th); top += pad_step
    abs_stone(pad_name, p[0], p[1], top, 700.0, 700.0, 'pad_check', order=order, yaw=th)
    RING_TH[pad_name] = th
    log('spiral %s: %d stones, %.0f deg, ends at %.0f, %.0f top %.0f' % (prefix, i - 1, swept + dth, p[0], p[1], top))
    return p, th, top
def spire_mesh(name, seed, H, sides=40, rings=90):
    rnd = random.Random(seed); ph = [rnd.random() * 50 for _ in range(3)]
    verts = []; uvs = []
    for r in range(rings + 1):
        t = r / float(rings)
        flare = 1.0 + 0.5 * (1.0 - t) ** 6
        taper = 1.0 - 0.3 * t
        cap = 1.0 - 0.75 * max(0.0, (t - 0.94) / 0.06)
        for k in range(sides):
            a = 2 * math.pi * k / sides
            nz = NT.fbm(math.cos(a) * 1.7 + ph[0], math.sin(a) * 1.7 + t * H / 1100.0 + ph[1], 3)
            rad = (0.9 + 0.2 * (nz - 0.5) * 2.0) * flare * taper * cap
            verts.append((math.cos(a) * rad, math.sin(a) * rad, t)); uvs.append((k / float(sides) * 3.0, t * H / 1100.0))
    tris = []
    for r in range(rings):
        for k in range(sides):
            a = r * sides + k; b = r * sides + (k + 1) % sides
            c_ = a + sides; d_ = b + sides
            tris.append((a, b, c_)); tris.append((b, d_, c_))
    ci = len(verts); verts.append((0, 0, 1.0)); uvs.append((0.5, 0.5))
    for k in range(sides):
        a = rings * sides + k; b = rings * sides + (k + 1) % sides
        tris.append((a, b, ci))
    return verts, uvs, tris
def add_spire(name, c, top_z, rad):
    spires_todo.append((name, c[0], c[1], top_z, rad))
    solids.append((name, c[0] - rad * 1.15, c[0] + rad * 1.15, c[1] - rad * 1.15, c[1] + rad * 1.15, -900.0, top_z))

# ---- S9: ledge-grab staircase (+X): every step 175 cm up with a 120 cm gap -> only the ledge grab gets you up
section('9 Ledge-grab staircase')
turn((1, 0))
for i in range(11):
    stone('Stair_%d' % (i + 1), 260, 260, 120, 175, 'static', lat=(100.0 if i % 2 == 0 else -100.0))
stone('Pad_Checkpoint9', 600, 600, 200, 60, 'pad_check', order=9)
HEAD['stairs'] = cur['h']

# ---- S10: sprint highway A (+Y): long narrow runs, every gap needs a sprint (430 cm), timed spikes on the stones
section('10 Sprint highway')
turn((0, 1))
stone('RunA_0', 700, 300, 200, 40)
for i in range(4):
    stone('RunA_%d' % (i + 1), 600, 300, 430, 50)
stone('Pad_Checkpoint10', 700, 700, 430, 40, 'pad_check', order=10)
HEAD['runA'] = cur['h']

# ---- S11: elevator hall + moving / disappearing / crumbling platform chain (-X)
section('11 Platform chain')
turn((-1, 0))
lift('Mover_Lift_5', 260, 900.0, 180.0, 2.0)
stone('Pad_L0', 500, 500, 260, 30)
mover('Mover_D1', 600, 300, 1100, 430.0, 0.6, 40)
for i, g in enumerate((270, 285, 300, 310)):
    block('BlockD_%d' % (i + 1), i, g, 35, 1.9, 1.7, 0.8, 0.45, 80.0 if i % 2 else -80.0)
for i, (g, d) in enumerate(zip((300, 305, 310), (0.45, 0.40, 0.35))):
    crumble('CrumbleD_%d' % (i + 1), g, 30, d)
stone('Pad_Checkpoint11', 700, 700, 310, 30, 'pad_check', order=11)
HEAD['chain'] = cur['h']

# ---- S12: narrow beam run with traps (-Y): 110 cm wide beams, sprint gaps, flames and a pendulum on the way
section('12 Narrow beam run')
turn((0, -1))
stone('Beam_0', 700, 110, 220, 40)
for i in range(5):
    stone('Beam_%d' % (i + 1), 600, 110, 420, 55)
stone('Pad_Checkpoint12', 700, 700, 420, 40, 'pad_check', order=12)
HEAD['beams'] = cur['h']

# ---- S13: timing sequence (-X): big elevator, four fast spinners, six quick blinking blocks
section('13 Timing sequence')
turn((-1, 0))
lift('Mover_Lift_6', 260, 1500.0, 260.0, 2.0)
stone('Pad_L1', 500, 500, 260, 30)
for i, (g, d) in enumerate(zip((270, 280, 290, 290), (95.0, -130.0, 165.0, -190.0))):
    spinner('Spinner_D%d' % (i + 1), g, 50, d)
for i in range(6):
    block('BlockF_%d' % (i + 1), i, 310 if i else 300, 40, 1.4, 1.8, 0.9, 0.4, 80.0 if i % 2 else -80.0)
stone('Pad_Checkpoint13', 700, 700, 300, 30, 'pad_check', order=13)
HEAD['timing'] = cur['h']

# ---- S14: boost run (+Y): big lift, then long stones with 560 cm gaps (grab the speed boost on the pad, sprint all the way)
section('14 Boost run')
turn((0, 1))
lift('Mover_Lift_7', 260, 1200.0, 240.0, 2.0)
stone('Pad_Boost', 800, 700, 260, 30)
for i in range(5):
    stone('RunB_%d' % (i + 1), 800, 300, 560, 40)
BOOST_HOPS = set(['Pad_Boost'] + ['RunB_%d' % (i + 1) for i in range(5)])
stone('Pad_Checkpoint14', 800, 800, 560, 40, 'pad_check', order=14)
HEAD['boost'] = cur['h']

# ---- S15: long ledge-grab staircase (+X), 16 steps of 175 cm up with a 120 cm gap
section('15 Cloud staircase')
turn((1, 0))
for i in range(16):
    stone('Stair2_%d' % (i + 1), 260, 260, 120, 175, 'static', lat=(100.0 if i % 2 == 0 else -100.0))
stone('Pad_Checkpoint15', 600, 600, 200, 60, 'pad_check', order=15)
HEAD['stairs2'] = cur['h']

# ---- S16: summit gauntlet (-Y): spinner, crumble sprint run, final big lift, summit
section('16 Summit gauntlet')
turn((0, -1))
HEAD['summit'] = cur['h']
spinner('Spinner_E1', 260, 40, 140.0)
for i, d in enumerate((0.36, 0.32, 0.30, 0.28)):
    crumble('CrumbleE_%d' % (i + 1), 300, 30, d)
stone('Pad_E', 600, 400, 270, 30)
_lt = max(700.0, 16380.0 - 60.0 - cur['top'])
log('final lift travel %.0f (top before %.0f)' % (_lt, cur['top']))
lift('Mover_Lift_8', 260, _lt, max(190.0, _lt / 6.0), 1.5)
stone('Pad_Summit', 1000, 1000, 260, 60, 'pad_finish')
FIN = POS['Pad_Summit']
fl = spawn(unreal.FinishLine, FIN[0], FIN[1], FIN[2])
fl.marker.set_material(0, mats['finish'])
label(fl, 'FinishLine')

# ---- optional jump-boost shortcut over the crumbling run of lane B (needs the jump boost, validated with boosted limits)
SC_TOPS = tuple(JUMP1[2] + d for d in (150.0, 165.0, 190.0, 215.0, 235.0, 245.0))
SC_X = [c[0] + 285.0 for c in crumble_c] + [crumble_c[-1][0] - 285.0]
for k in range(6):
    cx, cy = SC_X[k], crumble_c[0][1] - 650.0
    static_box('Shortcut_%d' % (k + 1), cx, cy, SC_TOPS[k], 300.0, 300.0, T, 'static')
    RR('Shortcut_%d' % (k + 1), cx, cy, 150.0, 150.0, SC_TOPS[k], lst=alt_route)
alt_route.insert(0, ('Pad_Checkpoint4', JUMP1[0], JUMP1[1], 350.0, 350.0, JUMP1[2], False))
alt_route.append(('Pad_B2', PADB2[0], PADB2[1], 250.0, 250.0, PADB2[2], False))

# ======================================================================================
#  power-ups
# ======================================================================================
def powerup(name, kind, pos, mult, dur, resp, lat=(0.0, 0.0)):
    p = spawn(unreal.PowerUpPickup, pos[0] + lat[0], pos[1] + lat[1], pos[2] + 105.0)
    p.set_editor_property('type', unreal.PowerUpType.SPEED_BOOST if kind == 'speed' else unreal.PowerUpType.JUMP_BOOST)
    p.set_editor_property('multiplier', mult)
    p.set_editor_property('duration', dur)
    p.set_editor_property('respawn_time', resp)
    p.set_editor_property('base_material', M_CRYSTAL)
    label(p, name)
    log('powerup %s %s at %.0f, %.0f, %.0f' % (name, kind, pos[0] + lat[0], pos[1] + lat[1], pos[2]))
    return p
powerup('PowerUp_Speed_1', 'speed', SPEED1, 1.6, 6.0, 12.0)                      # before the first appearing blocks
powerup('PowerUp_Jump_Shortcut', 'jump', JUMP1, 1.5, 8.0, 10.0, lat=(-120.0, -260.0))     # opens the optional shortcut over the crumbles
powerup('PowerUp_Speed_2', 'speed', SPEED2, 1.6, 6.0, 12.0)                      # before the fast spinners
powerup('PowerUp_Jump_2', 'jump', JUMP2, 1.5, 6.0, 10.0)                         # helps with the widest gaps of the gauntlet
powerup('PowerUp_Speed_3', 'speed', SPEED3, 1.6, 6.0, 12.0)                      # run-up to the final lift and mover
powerup('PowerUp_Jump_3', 'jump', POS['Pad_Checkpoint8'], 1.5, 8.0, 10.0, lat=(-260.0, 260.0))   # base camp: skips some of the ledge staircase
powerup('PowerUp_Speed_4', 'speed', POS['Pad_Checkpoint10'], 1.6, 6.0, 12.0, lat=(0.0, 0.0))      # top of spire A: run the blinking bridge
powerup('PowerUp_Jump_4', 'jump', POS['Pad_Checkpoint12'], 1.5, 8.0, 10.0, lat=(200.0, 200.0))    # before the beams
powerup('PowerUp_Speed_5', 'speed', POS['Pad_Boost'], 1.6, 7.0, 12.0, lat=(0.0, 0.0))    # before spire B
powerup('PowerUp_Jump_5', 'jump', POS['Pad_Checkpoint14'], 1.5, 8.0, 10.0, lat=(150.0, 150.0))    # before the cloud tower
powerup('PowerUp_Speed_6', 'speed', POS['Pad_Checkpoint15'], 1.6, 6.0, 12.0, lat=(0.0, 0.0))      # summit gauntlet


# ======================================================================================
#  v2: health pickups, turrets + traps (placed along the climb, difficulty ramps with height), ambient audio
# ======================================================================================
def health_pickup(name, key, lat, heal=40.0, resp=25.0):
    pos = POS[key]
    p = spawn(unreal.PowerUpPickup, pos[0] + lat[0], pos[1] + lat[1], pos[2] + 105.0)
    p.set_editor_property('type', unreal.PowerUpType.HEALTH_REGEN)
    p.set_editor_property('heal_amount', heal)
    p.set_editor_property('respawn_time', resp)
    p.set_editor_property('base_material', M_CRYSTAL)
    label(p, name)
    log('health pickup %s at %.0f, %.0f, %.0f' % (name, pos[0] + lat[0], pos[1] + lat[1], pos[2]))
    return p
health_pickup('Health_CP2', 'Pad_Checkpoint2', (150.0, 230.0))
health_pickup('Health_CP3', 'Pad_Checkpoint3', (150.0, 230.0))
health_pickup('Health_CP4', 'Pad_Checkpoint4', (150.0, 240.0))
health_pickup('Health_CP5', 'Pad_Checkpoint5', (160.0, -230.0))
health_pickup('Health_CP6', 'Pad_Checkpoint6', (-150.0, 230.0))
health_pickup('Health_CP7', 'Pad_Checkpoint7', (180.0, -220.0), heal=50.0)
health_pickup('Health_CP8', 'Pad_Checkpoint8', (300.0, -300.0), heal=50.0)
health_pickup('Health_CP9', 'Pad_Checkpoint9', (150.0, 200.0), heal=50.0)
health_pickup('Health_SpA_mid', 'RunA_2', (0.0, 0.0), heal=40.0)
health_pickup('Health_CP10', 'Pad_Checkpoint10', (200.0, 200.0), heal=50.0)
health_pickup('Health_CP11', 'Pad_Checkpoint11', (200.0, -200.0), heal=50.0)
health_pickup('Health_CP12', 'Pad_Checkpoint12', (-200.0, -200.0), heal=50.0)
health_pickup('Health_Beams', 'Pad_Checkpoint13', (-200.0, 200.0), heal=50.0)
health_pickup('Health_SpB_mid', 'RunB_3', (0.0, 0.0), heal=40.0)
health_pickup('Health_CP14', 'Pad_Checkpoint14', (-200.0, 200.0), heal=60.0)
health_pickup('Health_CP15', 'Pad_Checkpoint15', (150.0, 0.0), heal=60.0)
health_pickup('Health_PadE', 'Pad_E', (0.0, 0.0), heal=50.0)
health_pickup('Health_Summit', 'Pad_Summit', (-300.0, -300.0), heal=60.0)

_tex_cliff = {'TexD': 'T_cliff_side_D', 'TexN': 'T_cliff_side_N', 'TexR': 'T_cliff_side_R'}
_tex_bark = {'TexD': 'T_pine_bark_D', 'TexN': 'T_pine_bark_N', 'TexR': 'T_pine_bark_R'}
mi_trap_body = make_mi('MI_Trap_Body', M_SIMPLE, vecs={'Tint': (0.30, 0.31, 0.32)}, scal={'UScale': 2.0, 'VScale': 2.0}, texs=_tex_cliff)
mi_trap_spike = make_mi('MI_Trap_Spike', M_SIMPLE, vecs={'Tint': (0.55, 0.53, 0.50)}, scal={'UScale': 1.0, 'VScale': 1.0}, texs=_tex_cliff)
mi_trap_plate = make_mi('MI_Trap_Plate', M_SIMPLE, vecs={'Tint': (0.28, 0.27, 0.25)}, scal={'UScale': 2.0, 'VScale': 2.0}, texs=_tex_cliff)
mi_trap_log = make_mi('MI_Trap_Log', M_SIMPLE, vecs={'Tint': (0.85, 0.65, 0.48)}, scal={'UScale': 1.0, 'VScale': 3.0}, texs=_tex_bark)
mi_trap_frame = make_mi('MI_Trap_Frame', M_SIMPLE, vecs={'Tint': (0.55, 0.42, 0.32)}, scal={'UScale': 1.0, 'VScale': 3.0}, texs=_tex_bark)
mi_glow = make_mi('MI_Trap_Glow', M_CRYSTAL, vecs={'Color': (1.0, 0.4, 0.08)})

# Turrets scale with ALTITUDE (C++ ApplyAltitudeCurve in BeginPlay): z=0 -> 2.5 s / 700 cm/s / damage 10 / telegraph 0.8 s ... z=summit -> 0.9 s / 1400 / 13 / 0.5 s,
# plus +1 burst shot above alpha 0.4 and +2 above 0.75.  Per-turret interval/speed/damage arguments below are ignored (kept for the old call sites).
ALT_HIGH_Z = FIN[2]
def turret(name, x, y, top, face, interval, speed, dmg, burst=0, delay=1.6, rng_=1700.0, ped=240.0):
    static_box(name + '_Ped', x, y, top, ped, ped, 70.0, 'static')
    yaw = math.degrees(math.atan2(face[1] - y, face[0] - x))
    t = spawn(unreal.TurretBot, x, y, top, yaw)
    for k, v in (('altitude_scaling', True), ('alt_low_z', 0.0), ('alt_high_z', ALT_HIGH_Z), ('curve_exponent', 0.7),
                 ('interval_low', 1.9), ('interval_high', 0.85), ('speed_low', 1050.0), ('speed_high', 1600.0),
                 ('damage_low', 10.0), ('damage_high', 13.0),
                 ('fire_interval', 2.5), ('projectile_speed', 700.0), ('damage', 10.0), ('extra_burst_shots', burst),
                 ('first_shot_delay', delay), ('range', rng_), ('glow_material', mi_glow), ('body_material', mi_trap_body)):
        try: t.set_editor_property(k, v)
        except Exception as ex: log('WARNING turret property %s: %s' % (k, ex))
    label(t, name)
    log('turret %s at %.0f, %.0f, %.0f  (altitude scaled)' % (name, x, y, top))
    return t
def tt(name, x, y, top, face, burst=0, delay=1.6): return turret(name, x, y, top, face, 0, 0, 0, burst, delay)
def perp_turret(name, key, h, off, burst=0, dz=0.0):
    cx, cy, top = POS[key]; px, py = -h[1], h[0]
    return tt(name, cx + px * off, cy + py * off, top + dz, (cx, cy), burst)
def ring_turret(name, key, c, off, burst=0, dz=0.0):
    th = math.radians(RING_TH[key]); cx, cy, top = POS[key]
    return tt(name, cx + math.cos(th) * off, cy + math.sin(th) * off, top + dz, (cx, cy), burst)

# lane A flank (south), gentle -> medium
turret('Turret_1', 2190, -2300, 110, (2190, LANE_A), 4.8, 500, 10, delay=3.0)
turret('Turret_2', 5000, -2300, 240, (5000, LANE_A), 4.3, 540, 10)
turret('Turret_3', 6400, -2300, 440, (6400, LANE_A), 4.0, 560, 10)
turret('Turret_4', 8250, -2300, 700, (8250, LANE_A), 3.6, 600, 10)
# lane B flank (north)
turret('Turret_5', 8000, 2350, 1170, (8000, LANE_B), 3.6, 620, 12)
turret('Turret_6', 6000, 2350, 1290, (6000, LANE_B), 3.3, 640, 12)
turret('Turret_7', 3400, 2350, 1450, (3400, LANE_B), 3.0, 650, 12)
turret('Turret_8', 1100, 2350, 1900, (1100, LANE_B), 3.0, 650, 12)
# lane C flanks, faster
turret('Turret_9', 1700, -850, 2170, (1700, 0), 2.8, 680, 12)
turret('Turret_10', 3700, -850, 2350, (3700, 0), 2.7, 700, 12)
turret('Turret_11', 6900, -850, 2520, (6900, 0), 2.6, 700, 12)
turret('Turret_12', 7900, -850, 2590, (7900, 0), 2.6, 720, 12)
turret('Turret_13', 10800, 850, 3140, (10800, 0), 2.5, 720, 14)
turret('Turret_14', 12200, -850, 3330, (12200, 0), 2.4, 740, 14, burst=1)
turret('Turret_15', 15600, 900, 4010, (15600, 0), 2.4, 750, 14, burst=1)
# ---- upper course: more turrets the higher you go (the altitude curve makes each one faster than the last)
perp_turret('Turret_16', 'Stair_3', HEAD['stairs'], 1000.0)
perp_turret('Turret_17', 'Stair_7', HEAD['stairs'], -1000.0)
perp_turret('Turret_18', 'Stair_10', HEAD['stairs'], 1000.0)
perp_turret('Turret_19', 'RunA_1', HEAD['runA'], 1000.0)
perp_turret('Turret_20', 'RunA_3', HEAD['runA'], -1000.0)
perp_turret('Turret_21', 'RunA_4', HEAD['runA'], 1000.0)
perp_turret('Turret_22', 'Pad_L0', HEAD['chain'], -1000.0)
perp_turret('Turret_23', 'Mover_D1@start', HEAD['chain'], 1000.0)
perp_turret('Turret_24', 'BlockD_2', HEAD['chain'], -1000.0)
perp_turret('Turret_25', 'CrumbleD_2', HEAD['chain'], 1000.0)
perp_turret('Turret_26', 'Beam_1', HEAD['beams'], 1000.0)
perp_turret('Turret_27', 'Beam_3', HEAD['beams'], -1000.0)
perp_turret('Turret_28', 'Beam_5', HEAD['beams'], 1000.0)
perp_turret('Turret_29', 'Beam_4', HEAD['beams'], -1000.0)
perp_turret('Turret_30', 'Pad_L1', HEAD['timing'], 1000.0)
perp_turret('Turret_31', 'Spinner_D2', HEAD['timing'], -1000.0)
perp_turret('Turret_32', 'BlockF_2', HEAD['timing'], 1000.0, burst=1)
perp_turret('Turret_33', 'BlockF_5', HEAD['timing'], -1000.0, burst=1)
perp_turret('Turret_34', 'Pad_Boost', HEAD['boost'], 1000.0, burst=1)
perp_turret('Turret_35', 'RunB_2', HEAD['boost'], -1000.0, burst=1)
perp_turret('Turret_36', 'RunB_4', HEAD['boost'], 1000.0, burst=1)
perp_turret('Turret_37', 'Pad_Checkpoint14', HEAD['boost'], -1000.0, burst=1)
perp_turret('Turret_38', 'Stair2_4', HEAD['stairs2'], 1000.0, burst=1)
perp_turret('Turret_39', 'Stair2_9', HEAD['stairs2'], -1000.0, burst=1)
perp_turret('Turret_40', 'Stair2_14', HEAD['stairs2'], 1000.0, burst=2)
perp_turret('Turret_41', 'Spinner_E1', HEAD['summit'], 1100.0, burst=1)
perp_turret('Turret_42', 'CrumbleE_2', HEAD['summit'], -1100.0, burst=2)
perp_turret('Turret_43', 'Pad_E', HEAD['summit'], 1100.0, burst=2)
tt('Turret_44', FIN[0] + 900.0, FIN[1] - 700.0, FIN[2], (FIN[0], FIN[1] - 700.0), burst=2)

def spikes(name, x, y, z, yaw, size, down, warn, up, off=0.0, dmg=15.0):
    s = spawn(unreal.SpikeTrap, x, y, z, yaw)
    for k, v in (('strip_size', unreal.Vector2D(size[0], size[1])), ('down_time', down), ('warn_time', warn), ('up_time', up),
                 ('start_offset', off), ('damage', dmg), ('spike_material', mi_trap_spike), ('plate_material', mi_trap_plate), ('warn_material', mi_glow)):
        s.set_editor_property(k, v)
    label(s, name)
    log('spike strip %s at %.0f, %.0f, %.0f' % (name, x, y, z))
    return s
P = POS
spikes('Spikes_Pad2', P['Pad_2'][0], P['Pad_2'][1] - 90, P['Pad_2'][2], 0.0, (260, 110), 2.4, 0.9, 1.0)
spikes('Spikes_TurnAB', P['Turn_AB_2'][0] - 100, P['Turn_AB_2'][1], P['Turn_AB_2'][2], 90.0, (250, 100), 2.2, 0.8, 1.0, off=0.7)
spikes('Spikes_Pad7', P['Pad_7'][0], P['Pad_7'][1] - 120, P['Pad_7'][2], 0.0, (240, 100), 1.8, 0.8, 1.1, off=0.5, dmg=15.0)

def pendulum(name, x, y, z, yaw, length, angle, period, phase=0.0):
    p = spawn(unreal.PendulumTrap, x, y, z, yaw)
    for k, v in (('log_length', length), ('max_angle', angle), ('period', period), ('phase_offset', phase),
                 ('log_material', mi_trap_log), ('frame_material', mi_trap_frame)):
        p.set_editor_property(k, v)
    label(p, name)
    log('pendulum %s at %.0f, %.0f, %.0f' % (name, x, y, z))
    return p
pendulum('Pendulum_PadC0', P['Pad_C0'][0] + 215, P['Pad_C0'][1], P['Pad_C0'][2], 90.0, 160.0, 45.0, 3.6)
pendulum('Pendulum_PadB2', P['Pad_B2'][0], P['Pad_B2'][1], P['Pad_B2'][2], 0.0, 180.0, 40.0, 3.2, phase=0.8)

def flame(name, x, y, z, yaw, length, idle, warn, burst, off=0.0):
    f = spawn(unreal.FlameJet, x, y, z, yaw)
    for k, v in (('flame_length', length), ('idle_time', idle), ('warn_time', warn), ('burst_time', burst), ('start_offset', off),
                 ('flame_material', mi_glow), ('body_material', mi_trap_body)):
        f.set_editor_property(k, v)
    label(f, name)
    log('flame jet %s at %.0f, %.0f, %.0f' % (name, x, y, z))
    return f
flame('Flame_PadB0', P['Pad_B0'][0] - 240, P['Pad_B0'][1] + 390, P['Pad_B0'][2], -90.0, 300.0, 2.4, 0.9, 1.3)
spikes('Spikes_L0', P['Pad_L0'][0], P['Pad_L0'][1] - 110, P['Pad_L0'][2], 0.0, (220, 90), 1.8, 0.8, 1.0, off=0.3)
spikes('Spikes_PadE', P['Pad_E'][0], P['Pad_E'][1], P['Pad_E'][2], 0.0, (220, 90), 1.4, 0.7, 1.0, off=0.9, dmg=18.0)
spikes('Spikes_CP12', P['Pad_Checkpoint12'][0] - 160, P['Pad_Checkpoint12'][1] + 200, P['Pad_Checkpoint12'][2], 90.0, (260, 100), 2.0, 0.8, 1.0, off=0.5, dmg=18.0)
flame('Flame_L1', P['Pad_L1'][0], P['Pad_L1'][1] + 135, P['Pad_L1'][2], -90.0, 230.0, 2.0, 0.8, 1.2, off=0.4)
flame('Flame_CP13', P['Pad_Checkpoint13'][0] - 200, P['Pad_Checkpoint13'][1] + 260, P['Pad_Checkpoint13'][2], -90.0, 300.0, 1.8, 0.7, 1.2, off=0.9)
flame('Flame_Pad8', P['Pad_8'][0], P['Pad_8'][1] + 195, P['Pad_8'][2], -90.0, 230.0, 1.9, 0.8, 1.3, off=0.8)
# ---- v4 traps on the new long runs: timed spike strips across the sprint highway, side flames over the narrow beams, flames on the boost run
for _k, _o in (('RunA_2', 0.0), ('RunA_4', 0.9)):
    _p = POS[_k]; spikes('Spikes_' + _k, _p[0], _p[1], _p[2], 90.0, (230, 100), 1.7, 0.7, 1.0, off=_o, dmg=18.0)
for _k, _sx, _o in (('Beam_2', 1, 0.0), ('Beam_4', -1, 1.0)):
    _p = POS[_k]; flame('Flame_' + _k, _p[0] + _sx * 140.0, _p[1], _p[2], 180.0 if _sx > 0 else 0.0, 300.0, 1.7, 0.7, 1.1, off=_o)
for _k, _sx, _o in (('RunB_2', 1, 0.3), ('RunB_4', -1, 1.1)):
    _p = POS[_k]; flame('Flame_' + _k, _p[0] + _sx * 140.0, _p[1], _p[2], 180.0 if _sx > 0 else 0.0, 300.0, 1.6, 0.7, 1.0, off=_o)
spikes('Spikes_Boost', POS['Pad_Boost'][0], POS['Pad_Boost'][1] - 20, POS['Pad_Boost'][2], 0.0, (240, 100), 1.6, 0.7, 1.0, off=0.4, dmg=18.0)

# ambient loops: wind + birds everywhere (quiet), waterfall roars are placed at the stream ends below
def ambient(name, sound, x, y, z, vol, inner, falloff, glob=False):
    a = spawn(unreal.AmbientLoop, x, y, z)
    a.set_editor_property('sound_name', sound)
    a.set_editor_property('volume', vol)
    a.set_editor_property('inner_radius', inner)
    a.set_editor_property('falloff', falloff)
    ok_ = False
    for pn in ('global_', 'global', 'b_global'):
        try:
            a.set_editor_property(pn, glob); ok_ = True; break
        except Exception: pass
    if not ok_: log('WARNING could not set global flag on ' + name)
    label(a, name)
    return a
ambient('Ambient_Wind', 'amb_wind', 0, 0, 0, 0.30, 1200.0, 6000.0, glob=True)
ambient('Ambient_Birds', 'amb_birds', 0, 0, 0, 0.28, 1200.0, 6000.0, glob=True)

# --- jump reachability + overlap self-check (JumpZ 500 -> apex ~127 cm; boosted x1.5 -> apex ~285 cm)
SPRINT_GAP, BOOST_GAP = 480.0, 600.0   # with a 600+ cm run-up: sprint (850 cm/s) clears 480; the boost run (speed boost, 1300 cm/s) 600
def jump_check(lst, max_step, max_gap, tag, ledge=None):
    bad = 0
    for (n1, x1, y1, hx1, hy1, t1, ride), (n2, x2, y2, hx2, hy2, t2, _r) in zip(lst[:-1], lst[1:]):
        if ride:
            log('ride    %-22s -> %-22s (rides %.0f cm)' % (n1, n2, t2 - t1))
            continue
        gx = max(0.0, abs(x2 - x1) - hx1 - hx2); gy = max(0.0, abs(y2 - y1) - hy1 - hy2)
        gap = math.hypot(gx, gy); step = t2 - t1
        flag = ''
        _along = (hx1 if abs(x2 - x1) >= abs(y2 - y1) else hy1) * 2.0
        _lim_gap, _lim_step = max_gap, max_step
        if tag.strip() == 'jump' and _along >= 600.0:
            _lim_gap, _lim_step = SPRINT_GAP, max_step
            if n1 in BOOST_HOPS: _lim_gap, _lim_step = BOOST_GAP, 60.0
        if gap > _lim_gap or step > _lim_step:
            if ledge and step <= ledge[0] and gap <= ledge[1] and step > 0:
                flag = '   (ledge grab hop)'
            else:
                flag = '   <<< TOO HARD'; bad += 1
        log('%s %-22s -> %-22s gap %5.0f cm  step %+4.0f cm%s' % (tag, n1, n2, gap, step, flag))
    return bad
bad = jump_check(route, MAX_STEP, MAX_GAP, 'jump   ', ledge=(LEDGE_STEP, LEDGE_GAP))
bad += jump_check(alt_route, ALT_MAX_STEP, ALT_MAX_GAP, 'altjump')
overlaps = 0
for i in range(len(solids)):
    for j in range(i + 1, len(solids)):
        a, b = solids[i], solids[j]
        if a[1] < b[2] and b[1] < a[2] and a[3] < b[4] and b[3] < a[4] and a[5] < b[6] and b[5] < a[6]:
            log('OVERLAP %s <-> %s' % (a[0], b[0])); overlaps += 1
log('SELF-CHECK: %d too-hard jumps, %d overlaps' % (bad, overlaps))
for _k, _v in POS.items(): log('POS %s %.0f %.0f %.0f' % ((_k,) + tuple(_v)))
log('CLIMB: start top %.0f, finish top %.0f (%.0f cm up), finish at %.0f, %.0f' % (TOP0, FIN[2], FIN[2] - TOP0, FIN[0], FIN[1]))
for (title, idx, top) in SECTIONS: log('SECTION %s: first element %s, top at end of previous section %.0f' % (title, route[idx][0], top))

# =====================================================================
#  NATURE THEME: world (terrain, lake, waterfalls, pillars, foliage, sky)
# =====================================================================
FINISH_Z = FIN[2]
decor_mesh('Finish_Banner', SM_FLAG_L, FIN[0] + 22, FIN[1], FIN[2] + 492, 1, 1, 1, mi_flag_gold)
decor_mesh('Finish_Crystal_Top', cone, FIN[0], FIN[1], FIN[2] + 600, 0.8, 0.8, 0.9, mi_crystal)
decor_mesh('Finish_Crystal_Bottom', cone, FIN[0], FIN[1], FIN[2] + 510, 0.8, 0.8, 0.9, mi_crystal, rot=(180.0, 0.0, 0.0))

# --- kill zone: instant death on touching the water. Box top sits exactly at the lake surface and covers the whole lake plane (46000 x 48000 at x=14000).
KZ_TOP = NT.WATER_Z + 6.0
KZ_HALF = V(24500, 25500, 1500)
kz = spawn(unreal.KillZone, 14000, 0, KZ_TOP - KZ_HALF.z)
kz.set_editor_property('zone_extent', KZ_HALF)
kz.zone.set_editor_property('box_extent', KZ_HALF)
label(kz, 'KillZone_Water')

# --- terrain
xs, ys = NT.terrain_axes(100.0)
log('terrain grid %d x %d' % (len(xs), len(ys)))
rows = NT.terrain_grid(xs, ys)
verts = []; uvs = []
for j, y in enumerate(ys):
    for i, x in enumerate(xs):
        verts.append((x, y, rows[j][i])); uvs.append((x / 1000.0, y / 1000.0))
tris = NT.grid_mesh_tris(len(xs), len(ys))
log('terrain heights done %.0fs' % (time.time() - T0))
TERRAIN_FLIP = False
sm_terrain = make_mesh('SM_Terrain', verts, uvs, tris, M_TERRAIN, nanite=False, collision=True, flip=TERRAIN_FLIP)
ta = spawn(unreal.StaticMeshActor, 0, 0, 0)
ta.static_mesh_component.set_editor_property('static_mesh', sm_terrain)
label(ta, 'Terrain')
del verts, uvs, tris
import bisect
TX, TY, TR = xs, ys, rows     # kept: exact mesh surface queries (same triangulation as NT.grid_mesh_tris)
def surf_tri(x, y):
    """(z, normal) of the actual terrain mesh triangle under (x, y)."""
    i = min(max(bisect.bisect_right(TX, x) - 1, 0), len(TX) - 2)
    j = min(max(bisect.bisect_right(TY, y) - 1, 0), len(TY) - 2)
    dx = TX[i + 1] - TX[i]; dy = TY[j + 1] - TY[j]
    u = min(max((x - TX[i]) / dx, 0.0), 1.0); v = min(max((y - TY[j]) / dy, 0.0), 1.0)
    za = TR[j][i]; zb = TR[j][i + 1]; zc = TR[j + 1][i]; zd = TR[j + 1][i + 1]
    if (i + j) & 1:
        if u + v <= 1.0: z = za + u * (zb - za) + v * (zc - za); gx = (zb - za) / dx; gy = (zc - za) / dy
        else: z = zd + (1 - u) * (zc - zd) + (1 - v) * (zb - zd); gx = (zd - zc) / dx; gy = (zd - zb) / dy
    else:
        if u >= v: z = za + u * (zb - za) + v * (zd - zb); gx = (zb - za) / dx; gy = (zd - zb) / dy
        else: z = za + v * (zc - za) + u * (zd - zc); gx = (zd - zc) / dx; gy = (zc - za) / dy
    l = math.sqrt(gx * gx + gy * gy + 1.0)
    return z, (-gx / l, -gy / l, 1.0 / l)
def surf(x, y): return surf_tri(x, y)[0]
# --- lake
la = spawn(unreal.StaticMeshActor, 14000, 0, NT.WATER_Z)
la.static_mesh_component.set_editor_property('static_mesh', plane)
la.set_actor_scale3d(V(460.0, 480.0, 1.0))
la.static_mesh_component.set_material(0, M_LAKE)
la.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
la.static_mesh_component.set_editor_property('cast_shadow', False)
label(la, 'Lake')

# --- waterfalls / streams (ribbons that follow the carved channels) + mist
for st in NT.STREAMS:
    rv, ruv, rt, end = NT.ribbon(st)
    sm_r = make_mesh('SM_' + st.name, rv, ruv, rt, M_FALL)
    ra = spawn(unreal.StaticMeshActor, 0, 0, 0)
    ra.static_mesh_component.set_editor_property('static_mesh', sm_r)
    ra.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    ra.static_mesh_component.set_editor_property('cast_shadow', False)
    label(ra, st.name)
    if end:
        big = st.width > 800
        for k, (rad, dz, dx) in enumerate(((1.0, 120.0, 0.0), (0.7, 380.0, 260.0), (0.75, 200.0, -300.0))):
            r = (700.0 if big else 330.0) * rad
            decor_mesh('%s_Mist_%d' % (st.name, k), sphere, end[0] + (dx if big else dx * 0.4), end[1] + (dx * 0.3 if st.axis == 'y' else 0.0) , NT.WATER_Z + dz,
                       r / 50.0, r / 50.0, r / 50.0 * 0.55, M_MIST)
        log('%s ends at %.0f, %.0f, %.0f' % (st.name, end[0], end[1], end[2]))
        ambient('Ambient_' + st.name, 'amb_waterfall', end[0], end[1], NT.WATER_Z + 300.0, 1.0 if big else 0.7, 1500.0 if big else 600.0, 9000.0 if big else 4500.0)
    else:
        log('WARNING %s ribbon never reached the lake' % st.name)

# --- rock pillars under the static pads
sm_pillars = []
for k in range(3):
    pv, puv, pt = NT.pillar_mesh(seed=31 + k)
    sm_pillars.append(make_mesh('SM_Pillar_%d' % k, pv, puv, pt, mats['pillar'], flip=True))
for idx, (name, cx, cy, bottom, rad) in enumerate(pillars_todo):
    zs = [surf(cx + math.cos(a) * rad * 1.6, cy + math.sin(a) * rad * 1.6) for a in (0, 0.785, 1.57, 2.356, 3.14, 3.93, 4.71, 5.5)] + [surf(cx, cy)]
    base = min(zs) - 90.0
    h = bottom + 8.0 - base
    if h < 40: continue
    decor_mesh('Pillar_' + name, sm_pillars[idx % 3], cx, cy, base, rad, rad, h, mats['pillar'], rot=(0.0, 0.0, idx * 47.0))
log('pillars: %d' % len(pillars_todo))
for idx, (name, cx, cy, bottom, w) in enumerate(islands_todo):
    Hh = max(160.0, w * 0.85); Rr = w * 0.5 * 0.97
    decor_mesh('Island_' + name, cone, cx, cy, bottom - Hh / 2.0 + 4.0, Rr / 50.0, Rr / 50.0, Hh / 100.0, mats['pillar'], rot=(180.0, 0.0, idx * 37.0))
log('floating-island undersides: %d' % len(islands_todo))
mi_spire = make_mi('MI_Spire_Rock', M_PILLAR, vecs={'Tint': (0.7, 0.7, 0.68)}, scal={'UScale': 1.0, 'VScale': 1.0})
for idx, (name, cx, cy, top_z, rad) in enumerate(spires_todo):
    sv, suv, st = spire_mesh('SM_' + name, 91 + idx, 1.0)
    zs = [surf(cx + math.cos(a) * rad * 1.7, cy + math.sin(a) * rad * 1.7) for a in (0, 0.785, 1.57, 2.356, 3.14, 3.93, 4.71, 5.5)] + [surf(cx, cy)]
    base = min(zs) - 120.0
    hh = top_z - base
    sv, suv, st = spire_mesh('SM_' + name, 91 + idx, hh)
    sm_sp = make_mesh('SM_' + name, sv, suv, st, mi_spire, nanite=False, collision=True, flip=True)
    sa = decor_mesh(name, sm_sp, cx, cy, base, rad, rad, hh, mi_spire, rot=(0.0, 0.0, idx * 61.0))
    sa.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS)
    log('spire %s base %.0f top %.0f height %.0f radius %.0f' % (name, base, top_z, hh, rad))

# --- foliage / rocks (hierarchical instances)
SC = spawn(unreal.ScatterActor, 0, 0, 0)
label(SC, 'Foliage')

# --- procedural conifers (the Poly Haven saplings are far too sparse to read as a forest at this scale)
def build_conifer_material():
    g = G('M_NatConifer')
    g.m.set_editor_property('two_sided', True)
    tc = g.mk(unreal.MaterialExpressionTextureCoordinate)
    u = g.mask(tc, 'r'); v = g.mask(tc, 'g')
    trunk_m = g.ss(4.0, 6.0, u)
    gt = g.mask(g.smp('T_grass_path_2_D', g.mul(tc, g.app(g.c(5.0), g.c(5.0)))), 'g')
    foliage = g.mul(g.add(g.mul(gt, 0.9), 0.35), g.lerp(g.c3(0.025, 0.07, 0.02), g.c3(0.07, 0.19, 0.045), g.sat(v)))
    bark = g.mul(g.smp('T_pine_bark_D', g.mul(tc, g.app(g.c(1.0), g.c(3.0)))), g.c3(0.45, 0.33, 0.25))
    shade = g.lerp(g.c(0.5), g.c(1.15), g.sat(v))
    col = g.mul(g.lerp(foliage, bark, trunk_m), shade)
    g.prop(col, unreal.MaterialProperty.MP_BASE_COLOR)
    g.prop(g.c(0.92), unreal.MaterialProperty.MP_ROUGHNESS)
    return g.finish()
M_CONIFER = build_conifer_material()

def conifer_mesh(name, seed):
    r = random.Random(seed)
    H = 1000.0
    verts = []; uvs = []; tris = []
    def vert(x, y, z, u, v):
        verts.append((x, y, z)); uvs.append((u, v)); return len(verts) - 1
    def tri(a, b, c, outward):
        pa, pb, pc = verts[a], verts[b], verts[c]
        e1 = (pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2]); e2 = (pc[0] - pa[0], pc[1] - pa[1], pc[2] - pa[2])
        cr = (e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0])
        cx, cy, cz = (pa[0] + pb[0] + pc[0]) / 3.0, (pa[1] + pb[1] + pc[1]) / 3.0, (pa[2] + pb[2] + pc[2]) / 3.0
        o = outward(cx, cy, cz)
        if cr[0] * o[0] + cr[1] * o[1] + cr[2] * o[2] < 0: b, c = c, b
        tris.append((a, b, c))
    # trunk
    N = 8; rings = []
    for (z, rad) in ((0.0, 26.0), (0.4 * H, 17.0), (0.8 * H, 7.0)):
        rings.append([vert(rad * math.cos(2 * math.pi * k / N), rad * math.sin(2 * math.pi * k / N), z, 10.0 + 2.0 * k / N, z / H) for k in range(N + 0)])
    for j in range(2):
        for k in range(N):
            k2 = (k + 1) % N
            a, b, c, d = rings[j][k], rings[j][k2], rings[j + 1][k2], rings[j + 1][k]
            out = lambda x, y, z: (x, y, 0.0)
            tri(a, b, c, out); tri(a, c, d, out)
    # foliage tiers
    nt = 7 + (seed % 2)
    NR = 13
    for i in range(nt):
        t = i / float(nt)
        zb = (0.13 + 0.115 * i) * H
        zt = zb + (0.32 - 0.06 * t) * H
        Rb = (0.30 - 0.20 * t) * H * r.uniform(0.9, 1.1)
        ring = []
        for k in range(NR):
            ang = 2 * math.pi * (k + r.uniform(-0.12, 0.12)) / NR
            rr = Rb * r.uniform(0.78, 1.12)
            ring.append(vert(rr * math.cos(ang), rr * math.sin(ang), zb - r.uniform(0.0, 0.05) * H, 2.0 * k / NR, zb / H))
        apex = vert(r.uniform(-8, 8), r.uniform(-8, 8), zt, 1.0, zt / H)
        ring_b = [vert(verts[q][0], verts[q][1], verts[q][2], uvs[q][0], uvs[q][1]) for q in ring]
        cen = vert(0.0, 0.0, zb + 0.03 * H, 1.0, zb / H)
        for k in range(NR):
            k2 = (k + 1) % NR
            tri(ring[k], ring[k2], apex, lambda x, y, z: (x, y, 0.35 * math.sqrt(x * x + y * y) + 1.0))
            tri(ring_b[k], ring_b[k2], cen, lambda x, y, z: (0.0, 0.0, -1.0))
    return make_mesh(name, verts, uvs, tris, M_CONIFER, False, False, False)
for _i, _seed in enumerate((11, 22, 33, 44)):
    conifer_mesh('SM_Conifer_%d' % _i, _seed)
rng = random.Random(2024)
def mesh_asset(rel):
    if rel.startswith('/'): return unreal.load_asset(rel)
    return unreal.load_asset('/Game/Nature/Models/%s' % rel)
def sample_pos():
    x = rng.uniform(-6500.0, 33000.0)
    y = (1 if rng.random() < 0.5 else -1) * (2200.0 + 15000.0 * rng.random() ** 1.7)
    return x, y
def in_stream(x, y, margin=1.5):
    for st in NT.STREAMS:
        s = x if st.axis == 'x' else y
        lat = abs((y - st.center_fn(s)) if st.axis == 'x' else (x - st.center_fn(s)))
        lo, hi = sorted((st.s0, st.s1))
        if lo - 200 < s < hi + 200 and lat < st.width * 0.5 * margin: return True
    return False

MESH_RAD = {}
MESH_BB = {}      # mesh name -> (bounds origin, box extent), local space
def near_pad(x, y, m):
    for (cx, cy, top, sx, sy) in pad_edges:
        if abs(x - cx) < sx / 2.0 + m and abs(y - cy) < sy / 2.0 + m: return True
    return False

def prep_meshes(rels, by, leaf):
    meshes = []
    for r in rels:
        m = mesh_asset(r)
        if m is None: log('MISSING mesh ' + r); continue
        b = m.get_bounds(); ext = b.box_extent
        dim = ext.z * 2.0 if by == 'height' else max(ext.x, ext.y, ext.z) * 2.0
        if leaf is not None:
            for si in range(len(m.static_materials)):
                src = m.get_material(si)
                if src is None or not src.get_path_name().startswith('/Game/Nature/Models'):
                    sn = str(m.static_materials[si].material_slot_name)
                    mdir = m.get_path_name().split('/StaticMeshes/')[0] + '/Materials/'
                    src = eal.load_asset(mdir + sn)
                    if src is None: log('no orig material for ' + m.get_name() + ' ' + sn)
                if src is not None and src.get_class().get_name() == 'Material' and src.get_path_name().startswith('/Game/Nature/Models'):
                    src.set_editor_property('used_with_instanced_static_meshes', True); src.set_editor_property('used_with_nanite', True)
                    mel.recompile_material(src); eal.save_loaded_asset(src)
                if src is not None and 'MaterialInstanceConstant' == src.get_class().get_name() and src.get_path_name().startswith('/Game/Nature/Models'):
                    m.set_material(si, leaf_mi_for(src, leaf))
            eal.save_loaded_asset(m)
        MESH_RAD[m.get_name()] = max(ext.x, ext.y)
        MESH_BB[m.get_name()] = (b.origin, ext)
        meshes.append((m, dim, b.origin.z - ext.z))
    return meshes

def scatter(label_, rels, count, zlo, zhi, nzmin, size, by, cull, shadow, sink=0.0, tilt=0.0, prob=None, ylim=None, collision=False, leaf=None, pts=None, foot=0.35, avoid_pads=False):
    meshes = prep_meshes(rels, by, leaf)
    if not meshes: return
    buckets = [[] for _ in meshes]
    n = 0; tries = 0; rej = {}
    src_pts = list(pts) if pts is not None else None
    while n < count and tries < count * 60:
        tries += 1
        if src_pts is not None:
            if not src_pts: break
            x, y = src_pts.pop()
        else:
            x, y = sample_pos()
        if ylim and not (ylim[0] <= abs(y) <= ylim[1]): continue
        z0, nrm = surf_tri(x, y)          # exact height + slope of the terrain MESH (not the analytic function)
        if z0 < zlo or z0 > zhi: rej['z'] = rej.get('z', 0) + 1; continue
        if prob and rng.random() > prob(z0, x, y): rej['prob'] = rej.get('prob', 0) + 1; continue
        if nrm[2] < nzmin: rej['slope'] = rej.get('slope', 0) + 1; continue
        if in_stream(x, y): rej['stream'] = rej.get('stream', 0) + 1; continue
        if avoid_pads and near_pad(x, y, 220.0): rej['pad'] = rej.get('pad', 0) + 1; continue
        k = rng.randrange(len(meshes))
        m, dim, base = meshes[k]
        target = rng.uniform(size[0], size[1])
        s = target / max(dim, 1.0)
        sxy = s * rng.uniform(0.9, 1.12)
        rot = unreal.Rotator(rng.uniform(-tilt, tilt), rng.uniform(-tilt, tilt), rng.uniform(0, 360))
        # bounds-based fit: rotate+scale the real local bounding box, find its lowest corners, sample the terrain mesh under them
        _bo, _be = MESH_BB[m.get_name()]
        tf0 = unreal.Transform(unreal.Vector(0, 0, 0), rot, unreal.Vector(sxy, sxy, s))
        offs = [tf0.transform_location(unreal.Vector(_bo.x + ex * _be.x, _bo.y + ey * _be.y, _bo.z + ez * _be.z)) for ex in (-1, 1) for ey in (-1, 1) for ez in (-1, 1)]
        zmin_off = min(o.z for o in offs); zmax_off = max(o.z for o in offs)
        low = [o for o in offs if o.z <= zmin_off + 0.25 * (zmax_off - zmin_off) + 1.0]
        _c = tf0.transform_location(_bo)       # geometry centre relative to the pivot (several meshes have their geometry far from the pivot)
        gz = [z0] + [surf(x + _c.x + (o.x - _c.x) * foot, y + _c.y + (o.y - _c.y) * foot) for o in low]
        z = min(gz)                                            # rest the lowest bounds point on the lowest ground under the footprint (high side gets buried)
        if max(gz) - z > 0.4 * target: rej['steep'] = rej.get('steep', 0) + 1; continue
        loc = unreal.Vector(x - _c.x, y - _c.y, z - zmin_off - sink * target - 3.0)    # (x,y) is where the GEOMETRY should stand    # +3 cm sink so nothing hovers
        buckets[k].append(unreal.Transform(loc, rot, unreal.Vector(sxy, sxy, s)))
        n += 1
    total = 0
    for (m, dim, base), tr in zip(meshes, buckets):
        if tr: total += SC.add_mesh_instances(m, tr, cull, shadow, collision)
    log('scatter %-10s %5d instances (%d tries) rejects %s %.0fs' % (label_, total, tries, rej, time.time() - T0))

fall_off = lambda hi, lo: (lambda z, x, y: max(0.0, min(1.0, (hi - z) / float(hi - lo))))
scatter('ferns', ['fern_02/fern_02_1k/StaticMeshes/fern_02_%s' % c for c in 'abcd'], 5200, -430, 1700, 0.8, (55, 130), 'height', 9000, False, leaf=(1.0, 1.1, 0.9))
scatter('shrubs', ['shrub_02/shrub_02_1k/StaticMeshes/shrub_02_%s' % c for c in 'abcd'] + ['shrub_03/shrub_03_1k/StaticMeshes/shrub_03_%s' % c for c in 'abcd'],
        2200, -430, 2800, 0.75, (110, 260), 'height', 16000, True, prob=fall_off(2800, 800), leaf=(1.0, 1.05, 0.9))
scatter('conifers', [GEN_DIR + '/SM_Conifer_%d' % i for i in range(4)], 3600, -300, 5200, 0.6, (650, 1900), 'height', 90000, True,
        prob=fall_off(5200, 2400), sink=0.0, foot=0.1, avoid_pads=True)
scatter('firs', ['fir_sapling/fir_sapling_1k/StaticMeshes/fir_sapling_%s' % c for c in 'abc'], 0, -300, 3200, 0.7, (260, 480), 'height', 20000, True,
        prob=fall_off(3200, 1500), sink=0.01, leaf=(0.95, 1.05, 0.9))
scatter('pines', ['pine_sapling_small/pine_sapling_small_1k/StaticMeshes/pine_sapling_small_%s' % c for c in 'abc'], 0, -300, 3200, 0.7, (240, 450), 'height', 20000, True,
        prob=fall_off(3200, 1500), sink=0.01, leaf=(0.95, 1.05, 0.9))
scatter('jacaranda', ['jacaranda_tree/jacaranda_tree_1k/StaticMeshes/jacaranda_tree_1k'], 0, -200, 700, 0.92, (950, 1200), 'height', 80000, True, ylim=(2600, 8000), leaf=(1.0, 1.0, 1.0))
scatter('stumps', ['tree_stump_01/tree_stump_01_1k/StaticMeshes/tree_stump_01_1k'], 90, -300, 900, 0.85, (70, 110), 'height', 8000, True, sink=0.05, leaf=(1.0, 1.0, 1.0))
rocks = ['rock_moss_set_01/rock_moss_set_01_1k/StaticMeshes/rock_moss_set_01_rock%02d' % i for i in range(1, 7)] + \
        ['rock_moss_set_02/rock_moss_set_02_1k/StaticMeshes/rock_moss_set_02_rock%02d' % i for i in range(7, 14)] + \
        ['rock_07/rock_07_1k/StaticMeshes/rock_07_1k', 'rock_09/rock_09_1k/StaticMeshes/rock_09_1k', 'stone_01/stone_01_1k/StaticMeshes/stone_01_1k']
scatter('rocks', rocks, 1700, -520, 7000, 0.35, (120, 480), 'max', 30000, True, sink=0.18, tilt=8.0, leaf=(1.0, 1.0, 1.0), avoid_pads=True, foot=0.7)
scatter('boulders', rocks, 110, -520, 4500, 0.4, (700, 1500), 'max', 80000, True, sink=0.25, tilt=6.0, leaf=(1.0, 1.0, 1.0), avoid_pads=True, foot=0.7)
# shore: dense ferns/shrubs + small stones along the waterline and on the lower slopes
scatter('shore_ferns', ['fern_02/fern_02_1k/StaticMeshes/fern_02_%s' % c for c in 'abcd'], 2600, -430, 120, 0.7, (45, 110), 'height', 9000, False, leaf=(0.9, 1.1, 0.85))
scatter('shore_rocks', rocks, 700, -520, 150, 0.3, (60, 220), 'max', 20000, True, sink=0.25, tilt=6.0, leaf=(1.0, 1.0, 1.0), foot=0.7)
scatter('slope_shrubs', ['shrub_02/shrub_02_1k/StaticMeshes/shrub_02_%s' % c for c in 'abcd'], 900, 100, 1800, 0.55, (90, 200), 'height', 14000, True, leaf=(0.95, 1.05, 0.85))
# mossy rocks + ferns hugging every pillar base
_ring = []
for (_n, _cx, _cy, _b, _rad) in pillars_todo:
    for _k in range(9):
        _a = rng.uniform(0, 6.283); _r = _rad * rng.uniform(1.5, 3.2)
        _ring.append((_cx + math.cos(_a) * _r, _cy + math.sin(_a) * _r))
# (removed: pillar rings sit under the water line - nothing to scatter on)
# (removed: pillar rings sit under the water line - nothing to scatter on)
# (pad-edge fern tufts removed: platforms are clean grass blocks now)
log('pad edge tufts: 0 (removed)')

# --- sky, sun, clouds, fog
sky = spawn(unreal.SkyAtmosphere, 0, 0, 0); label(sky, 'SkyAtmosphere')
sun = spawn(unreal.DirectionalLight, 0, 0, 1000)
sun.set_actor_rotation(unreal.Rotator(0.0, -34.0, 24.0), False)
sc = sun.get_component_by_class(unreal.DirectionalLightComponent)
sc.set_mobility(unreal.ComponentMobility.MOVABLE)
for k, v in (('intensity', 9.0), ('atmosphere_sun_light', True), ('light_source_angle', 0.6), ('volumetric_scattering_intensity', 1.8), ('enable_light_shaft_bloom', True), ('bloom_scale', 0.25), ('bloom_threshold', 0.2), ('bloom_tint', unreal.Color(255, 244, 220, 255))):
    try: sc.set_editor_property(k, v)
    except Exception as ex: log('sun %s failed: %s' % (k, ex))
label(sun, 'Sun')
cl = spawn(unreal.VolumetricCloud, 0, 0, 0); label(cl, 'VolumetricClouds')
clc = cl.get_component_by_class(unreal.VolumetricCloudComponent)
cmat = unreal.load_asset('/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst')
if cmat is not None:
    clc.set_editor_property('material', cmat)
    # cloud deck that the upper climb passes through (altitudes are in km above z=0: 0.11 .. 0.19 km = 110 .. 190 m)
    for _k, _v in (('layer_bottom_altitude', 0.11), ('layer_height', 0.08), ('tracing_start_max_distance', 60.0), ('tracing_max_distance', 40.0)):
        try: clc.set_editor_property(_k, _v)
        except Exception as ex: log('clouds %s failed: %s' % (_k, ex))
else:
    log('WARNING cloud material missing')
sl = spawn(unreal.SkyLight, 0, 0, 500)
slc = sl.get_component_by_class(unreal.SkyLightComponent)
slc.set_mobility(unreal.ComponentMobility.MOVABLE)
slc.set_editor_property('real_time_capture', True)
for _k, _v in (('intensity', 2.2), ('lower_hemisphere_is_black', False), ('lower_hemisphere_color', unreal.LinearColor(0.22, 0.28, 0.2, 1.0))):
    try: slc.set_editor_property(_k, _v)
    except Exception as ex: log('skylight %s failed: %s' % (_k, ex))
label(sl, 'SkyLight')
fog = spawn(unreal.ExponentialHeightFog, 0, 0, -400)
fgc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
for k, v in (('fog_density', 0.0045), ('fog_height_falloff', 0.012), ('fog_max_opacity', 0.9), ('start_distance', 3000.0), ('volumetric_fog', True)):
    try: fgc.set_editor_property(k, v)
    except Exception as ex: log('fog %s failed: %s' % (k, ex))
label(fog, 'ValleyFog')
ppv = spawn(unreal.PostProcessVolume, 0, 0, 0)
ppv.set_editor_property('unbound', True)
s = ppv.get_editor_property('settings')
for k, v in (('override_auto_exposure_bias', True), ('auto_exposure_bias', 0.3),
             ('override_bloom_intensity', True), ('bloom_intensity', 0.4),
             ('override_vignette_intensity', True), ('vignette_intensity', 0.3)):
    try: s.set_editor_property(k, v)
    except Exception as ex: log('post-process %s failed: %s' % (k, ex))
ppv.set_editor_property('settings', s)
label(ppv, 'PostProcess')

# --- cloud banks around the upper climb (soft mist puffs; kept clear of the route so they never hide a platform)
_rc = random.Random(4242); _puffs = 0
for _n in range(160):
    px_, py_ = _rc.uniform(6000, 29000), _rc.uniform(-9500, 9500)
    pz_ = _rc.uniform(9500, 18500)
    rr_ = _rc.uniform(900, 2300)
    if pz_ > 14500: pz_ = _rc.uniform(11500, 17200)
    near = False
    for (_n2, ex_, ey_, _hx, _hy, et_, _r) in route:
        if abs(et_ - pz_) < 900.0 and math.hypot(ex_ - px_, ey_ - py_) < rr_ + 900.0: near = True; break
    if near: continue
    decor_mesh('Cloud_%d' % _n, sphere, px_, py_, pz_, rr_ / 50.0, rr_ / 50.0 * _rc.uniform(0.8, 1.2), rr_ / 50.0 * 0.28, M_MIST, rot=(0.0, 0.0, _rc.uniform(0, 360)))
    _puffs += 1
log('cloud puffs: %d' % _puffs)

les.save_current_level()
log('level saved, actors: %d, total %.0fs' % (len(eas.get_all_level_actors()), time.time() - T0))
unreal.log('PJ_DONE')





