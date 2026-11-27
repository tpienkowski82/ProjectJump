import unreal
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level('/Game/Maps/ObstacleCourse_Draft')
import math
n = 0; bad = 0
for a in eas.get_all_level_actors():
    comps = a.get_components_by_class(unreal.StaticMeshComponent)
    if not comps: continue
    c = comps[0]
    m = c.get_material(0)
    mname = m.get_name() if m else 'NONE'
    parent = ''
    if m and isinstance(m, unreal.MaterialInstanceConstant):
        parent = m.get_editor_property('parent').get_name()
    col = ''
    if m and isinstance(m, unreal.MaterialInstanceConstant):
        for p in m.get_editor_property('vector_parameter_values'):
            if str(p.parameter_info.name) == 'GlowColor':
                lc = p.parameter_value
                col = '(%.2f,%.2f,%.2f)' % (lc.r, lc.g, lc.b)
    n += 1
    if mname == 'NONE' or not parent.startswith('M_Tron'): bad += 1
    unreal.log('PJV: %-18s %-22s -> %-26s parent=%s glow=%s' % (a.get_actor_label(), a.get_class().get_name(), mname, parent, col))
    if isinstance(a, unreal.MovingPlatform):
        loc = a.get_actor_location(); off = a.get_editor_property('target_offset')
        unreal.log('PJV_MOVER %s start=(%.0f,%.0f,%.0f) end=(%.0f,%.0f,%.0f) scale=%s' % (a.get_actor_label(), loc.x, loc.y, loc.z, loc.x+off.x, loc.y+off.y, loc.z+off.z, a.mesh.get_editor_property('relative_scale3d')))
unreal.log('PJV_SUMMARY meshes=%d not_tron=%d' % (n, bad))