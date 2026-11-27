# Bounds-based floating audit of EVERY placed mesh (StaticMeshActors + all HISM/ISM instances) on the course map.
# Traces (complex collision, visibility channel) down from above each sample point of the object's lowest bounds.
# Run with Scripts\RunEditorScript.ps1 (full editor, -nullrhi). Output: C:/Temp/pj_float_out.txt (+ offender list)
import unreal, traceback, math, collections, time
OUT = 'C:/Temp/pj_float_out.txt'
MAP = '/Game/Maps/ObstacleCourse_Nature'
TOL = 25.0       # object counts as touching if a surface lies within TOL below its lowest sample point (or above it, i.e. embedded)
lines = []
def log(s):
    lines.append(s); unreal.log('PJFLOAT: ' + s)
def save():
    open(OUT, 'w').write('\n'.join(lines))
try:
    les = unreal.EditorLevelLibrary
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    log('load %s: %s' % (MAP, les.load_level(MAP)))
    world = les.get_editor_world()
    SL = unreal.SystemLibrary
    LASTN = []
    def trace_down(x, y, ztop, zbot):
        r = SL.line_trace_multi(world, unreal.Vector(x, y, ztop), unreal.Vector(x, y, zbot), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
        if isinstance(r, tuple):
            r = [x for x in r if isinstance(x, (list, tuple))][-1] if any(isinstance(x, (list, tuple)) for x in r) else []
        zs = [h.to_tuple()[5].z for h in r]; LASTN[:] = [h.to_tuple()[7].z for h in r]
        return zs
    # sanity probe
    z = trace_down(0.0, -1500.0, 20000.0, -5000.0)
    log('probe at (0,-1500): hits z=%s' % [round(v) for v in z])
    def classify(zs, pz, top_z):
        """zs = all surface z under the sample point. returns ('touch'|'float'|'buried', gap)"""
        if not zs: return ('nosurf', 0.0)
        below = [v for v in zs if v <= pz + TOL]
        inside = [v for v in zs if pz - TOL <= v <= top_z]
        if inside: return ('touch', 0.0)
        if below: return ('float', pz - max(below))
        return ('buried', min(zs) - top_z)     # every surface is above the object's top
    stats = collections.OrderedDict()
    offenders = []
    def add(kind, st, gaps, desc):
        d = stats.setdefault(kind, collections.Counter())
        d['total'] += 1; d[st] += 1
        if st in ('float', 'nosurf'): offenders.append((kind, st, gaps, desc))
    def audit_box(kind, tf_corner_fn, ext, orig, desc):
        # sample points: bottom centre + 4 shrunken bottom corners, in world space; use the lowest world z of the 8 corners as the base
        lx0, ly0, lz0 = orig.x - ext.x, orig.y - ext.y, orig.z - ext.z
        pts = []
        for (fx, fy) in ((0.0, 0.0), (0.5, 0.5), (0.5, -0.5), (-0.5, 0.5), (-0.5, -0.5)):
            pts.append(tf_corner_fn(orig.x + fx * ext.x, orig.y + fy * ext.y, lz0))
        topz = max(tf_corner_fn(orig.x + sx * ext.x, orig.y + sy * ext.y, orig.z + ext.z).z for sx in (-1, 1) for sy in (-1, 1))
        basez = min(tf_corner_fn(orig.x + sx * ext.x, orig.y + sy * ext.y, lz0).z for sx in (-1, 1) for sy in (-1, 1))
        res = []
        for p in pts:
            pz = min(p.z, basez + 40.0)    # a tilted object touches at its lowest corner; measure the gap from the lowest ~40cm
            zs = trace_down(p.x, p.y, topz + 4000.0, basez - 6000.0)
            c = classify(zs, basez, topz)
            if c[0] == 'float':
                bl = [(v, nn) for v, nn in zip(zs, LASTN) if v <= basez + TOL]
                nzb = max(bl)[1] if bl else 9
                c = (c[0], c[1], nzb, p.x, p.y)
            res.append(c)
        # overall verdict: touching if ANY sample touches; floating if none touch
        sts = [r[0] for r in res]
        if 'touch' in sts: st = 'touch'
        elif 'float' in sts: st = 'float'
        elif 'nosurf' in sts and all(s == 'nosurf' for s in sts): st = 'nosurf'
        else: st = 'buried'
        gap = min([r[1] for r in res if r[0] == 'float'] or [0.0])
        fl = [r for r in res if r[0] == 'float']
        extra = (' nz=%.2f xy=(%.0f,%.0f)' % (fl[0][2], fl[0][3], fl[0][4])) if fl else ''
        add(kind, st, gap, desc + ' basez=%.0f%s' % (basez, extra))
    t0 = time.time()
    # ---- StaticMeshActors
    sma = 0
    for a in eas.get_all_level_actors():
        cn = a.get_class().get_name()
        if cn == 'StaticMeshActor':
            comp = a.static_mesh_component
            m = comp.static_mesh
            if m is None: continue
            nm = m.get_name()
            lab = a.get_actor_label()
            if nm in ('SM_Terrain',) or lab in ('Lake', 'Terrain'): continue
            o, e = a.get_actor_bounds(False)
            tfs = lambda x, y, z: unreal.Vector(x, y, z)
            # actor bounds are world AABB: use directly with identity transform
            kind = 'SMA:' + (nm if not nm.startswith('SM_Pillar') else 'SM_Pillar') 
            if nm.startswith('SM_Fall') or nm.startswith('SM_Stream') or 'Fall' in lab: kind = 'SMA:waterfall ribbon'
            audit_box(kind, tfs, e, o, '%s [%s] at (%.0f,%.0f,%.0f) ext(%.0f,%.0f,%.0f)' % (lab, nm, o.x, o.y, o.z, e.x, e.y, e.z))
            sma += 1
        elif cn == 'ScatterActor' or True:
            pass
    log('static mesh actors audited: %d (%.0fs)' % (sma, time.time() - t0))
    # ---- instanced components
    for a in eas.get_all_level_actors():
        comps = a.get_components_by_class(unreal.InstancedStaticMeshComponent)
        for comp in comps:
            m = comp.static_mesh
            if m is None: continue
            b = m.get_bounds(); ext = b.box_extent; orig = b.origin
            n = comp.get_instance_count()
            nm = m.get_name()
            for i in range(n):
                r = comp.get_instance_transform(i, True)
                t = r[1] if isinstance(r, tuple) else r
                tf = lambda x, y, z, t=t: t.transform_location(unreal.Vector(x, y, z))
                sc = t.scale3d
                size = max(ext.x * sc.x, ext.y * sc.y, ext.z * sc.z) * 2.0
                root = nm.split('_1k')[0]
                for suf in ('_a', '_b', '_c', '_d'):
                    if root.endswith(suf): root = root[:-2]
                if root.startswith('SM_Conifer'): root = 'conifer'
                elif root.startswith('rock') or root.startswith('stone'): root = 'rock' + ('_BOULDER' if size >= 600 else '_mid' if size >= 200 else '_small')
                elif root.startswith('fern'): root = 'fern'
                elif root.startswith('shrub'): root = 'shrub'
                elif 'stump' in root: root = 'stump'
                audit_box('ISM:' + root, tf, ext, orig, '%s #%d piv=(%.0f,%.0f,%.0f) sc=%.2f ext=(%.0f,%.0f,%.0f) orig=(%.0f,%.0f,%.0f)' % (nm, i, t.translation.x, t.translation.y, t.translation.z, sc.x, ext.x, ext.y, ext.z, orig.x, orig.y, orig.z))
                if (i + 1) % 2000 == 0: unreal.log('PJFLOAT progress %s %d/%d %.0fs' % (nm, i + 1, n, time.time() - t0))
    log('done %.0fs' % (time.time() - t0))
    log('%-34s %7s %7s %7s %7s %7s' % ('type', 'total', 'touch', 'FLOAT', 'buried', 'nosurf'))
    tt = collections.Counter()
    for k, d in stats.items():
        log('%-34s %7d %7d %7d %7d %7d' % (k, d['total'], d['touch'], d['float'], d['buried'], d['nosurf']))
        tt.update(d)
    log('%-34s %7d %7d %7d %7d %7d' % ('ALL', tt['total'], tt['touch'], tt['float'], tt['buried'], tt['nosurf']))
    offenders.sort(key=lambda o: -o[2])
    log('--- worst offenders (kind, state, gap, desc)')
    for o in offenders[:120]:
        log('%s | %s | gap %.0f | %s' % o)
    open('C:/Temp/pj_float_offenders.txt', 'w').write('\n'.join('%s|%s|%.0f|%s' % o for o in offenders))
except Exception:
    log('EXC ' + traceback.format_exc().replace('\n', ' | '))
save()
open('C:/Temp/pj_AuditFloat_done.txt', 'w').write('done')
unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')

