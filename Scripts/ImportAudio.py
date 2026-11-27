# Imports SourceAudio/*.wav (procedural CC0 sounds) into /Game/Audio as S_<name>. amb_* are looped.
import unreal, os, traceback
SRC = 'C:/Users/Tom/Documents/Unreal Projects/ProjectJump/SourceAudio'
eal = unreal.EditorAssetLibrary
def log(s): unreal.log('PJA: ' + s)
try:
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    tasks = []
    for f in sorted(os.listdir(SRC)):
        if not f.lower().endswith('.wav'): continue
        n = f[:-4]
        t = unreal.AssetImportTask()
        t.set_editor_property('filename', SRC + '/' + f)
        t.set_editor_property('destination_path', '/Game/Audio')
        t.set_editor_property('destination_name', 'S_' + n)
        t.set_editor_property('replace_existing', True)
        t.set_editor_property('automated', True)
        t.set_editor_property('save', True)
        tasks.append(t)
    tools.import_asset_tasks(tasks)
    cnt = 0
    for f in sorted(os.listdir(SRC)):
        if not f.lower().endswith('.wav'): continue
        n = f[:-4]
        a = unreal.load_asset('/Game/Audio/S_%s' % n)
        if not a:
            log('MISSING S_%s' % n); continue
        if n.startswith('amb_') or n.startswith('music_'):
            a.set_editor_property('looping', True)
        eal.save_loaded_asset(a)
        cnt += 1
    log('imported %d sounds' % cnt)
except Exception:
    log('FAIL ' + traceback.format_exc().replace('\n', ' | '))

open('C:/Temp/pj_aud_done.txt','w').write('ok')
