# Builds /Game/Maps/MainMenu from the freshly built course map: keeps the scenery (terrain, lake, rocks, foliage, sky, fog, ambient loops),
# removes every gameplay actor, adds a "MenuCamera" at a scenic pose and sets MainMenuGameMode. Run after every BuildCourse.py run
# (the course build deletes the materials the scenery references). Launch with Scripts\RunEditorScript.ps1.
import unreal, traceback
MENU_CAM = (-2000.0, 0.0, 900.0, -15.0, 0.0, 0.0)     # x, y, z, pitch, yaw, roll
COURSE = '/Game/Maps/ObstacleCourse_Nature'
MENU = '/Game/Maps/MainMenu'
KEEP = ('DirectionalLight', 'SkyLight', 'SkyAtmosphere', 'ExponentialHeightFog', 'VolumetricCloud', 'PostProcessVolume',
        'StaticMeshActor', 'ScatterActor', 'AmbientLoop', 'WorldSettings')
def log(s): unreal.log('PJMENUMAP: ' + s)
try:
    les = unreal.EditorLevelLibrary
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    log('load course: %s' % les.load_level(COURSE))
    killed = 0; kept = 0
    for a in eas.get_all_level_actors():
        cn = a.get_class().get_name()
        if cn in KEEP: kept += 1; continue
        eas.destroy_actor(a); killed += 1
    log('kept %d, removed %d gameplay actors' % (kept, killed))
    cam = eas.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(*MENU_CAM[:3]))
    cam.set_actor_rotation(unreal.Rotator(roll=MENU_CAM[5], pitch=MENU_CAM[3], yaw=MENU_CAM[4]), False)
    cam.set_actor_label('MenuCamera')
    gm = unreal.load_class(None, '/Script/ProjectJump.MainMenuGameMode')
    ws = les.get_editor_world().get_world_settings()
    ws.set_editor_property('default_game_mode', gm)
    log('game mode override: %s' % gm)
    if unreal.EditorAssetLibrary.does_asset_exist(MENU): unreal.EditorAssetLibrary.delete_asset(MENU)
    ok = unreal.EditorLoadingAndSavingUtils.save_map(les.get_editor_world(), MENU)
    log('saved %s -> %s' % (MENU, ok))
except Exception:
    log('EXC ' + traceback.format_exc().replace('\n', ' | '))
open('C:/Temp/pj_menumap_done.txt', 'w').write('done')
unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')
