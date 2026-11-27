# Imports the Poly Haven (CC0) textures and models into /Game/Nature. Run in the full editor (-nullrhi ok); see RunEditorScript.ps1
import unreal, os, traceback
ROOT = 'C:/Users/Tom/Documents/Unreal Projects/ProjectJump/ThirdParty/PolyHaven'
eal = unreal.EditorAssetLibrary
def log(s): unreal.log('PJN: ' + s)
try:
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    # ---- textures ----
    tasks = []
    for f in sorted(os.listdir(ROOT + '/tex')):
        if not f.endswith('.jpg'): continue
        base, kind = f[:-4].rsplit('_', 1) if not f.endswith('nor_gl.jpg') else (f[:-len('_nor_gl.jpg')], 'nor_gl')
        if f.endswith('_Diffuse.jpg'): base, suf = f[:-len('_Diffuse.jpg')], 'D'
        elif f.endswith('_nor_gl.jpg'): base, suf = f[:-len('_nor_gl.jpg')], 'N'
        elif f.endswith('_Rough.jpg'): base, suf = f[:-len('_Rough.jpg')], 'R'
        else: continue
        t = unreal.AssetImportTask()
        t.set_editor_property('filename', ROOT + '/tex/' + f)
        t.set_editor_property('destination_path', '/Game/Nature/Textures')
        t.set_editor_property('destination_name', 'T_%s_%s' % (base, suf))
        t.set_editor_property('replace_existing', True)
        t.set_editor_property('automated', True)
        t.set_editor_property('save', True)
        tasks.append(t)
    tools.import_asset_tasks(tasks)
    for a in eal.list_assets('/Game/Nature/Textures', False, False):
        tex = unreal.load_asset(a)
        n = tex.get_name()
        if n.endswith('_N'):
            tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property('srgb', False)
        elif n.endswith('_R'):
            tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property('srgb', False)
        eal.save_loaded_asset(tex)
    log('textures done: %d' % len(eal.list_assets('/Game/Nature/Textures', False, False)))
    # ---- models (Interchange glTF) ----
    mgr = unreal.InterchangeManager.get_interchange_manager_scripted()
    for m in sorted(os.listdir(ROOT + '/models')):
        d = ROOT + '/models/' + m
        gl = [x for x in os.listdir(d) if x.endswith('.gltf')][0]
        try:
            sd = unreal.InterchangeManager.create_source_data(d + '/' + gl)
            params = unreal.ImportAssetParameters()
            params.is_automated = True
            res = mgr.import_asset('/Game/Nature/Models/%s/' % m, sd, params)
            log('model %s -> %s' % (m, [o.get_name() for o in res] if res else res))
        except Exception:
            log('MODEL FAIL %s %s' % (m, traceback.format_exc().replace('\n', ' | ')))
    eal.save_directory('/Game/Nature', True, True)
    ar = unreal.AssetRegistryHelpers.get_asset_registry()
    for a in ar.get_assets_by_path('/Game/Nature/Models', recursive=True):
        log('asset %s %s' % (a.package_name, a.asset_class_path.asset_name))
except Exception:
    log('EXC ' + traceback.format_exc().replace('\n', ' | '))
open('C:/Temp/pj_nature_done.txt', 'w').write('done')
unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')
