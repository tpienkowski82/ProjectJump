# Generates + imports the Minecraft-style block textures into /Game/Course/Blocks (run once with RunEditorScript; the chunk is taken from BuildCourse.py)
import unreal, random, math, os, traceback
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
def log(s): unreal.log('PJ: ' + s)
PJ_BLOCKS_ONLY = True
try:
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
    
    make_block_textures(True)
except Exception:
    log('FAIL ' + traceback.format_exc().replace('\n', ' | '))
open('C:/Temp/pj_ImportBlocks_done.txt', 'w').write('done')