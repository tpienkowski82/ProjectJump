import json, os, sys, urllib.request
OUT = r'C:\Users\Tom\Documents\Unreal Projects\ProjectJump\ThirdParty\PolyHaven'
UA = {'User-Agent': 'ProjectJump-asset-fetch/1.0'}
def get(url, dest=None):
    req = urllib.request.Request(url, headers=UA)
    data = urllib.request.urlopen(req, timeout=120).read()
    if dest:
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        open(dest, 'wb').write(data)
    return data
TEX = {'grass_path_2':'2k','rock_face':'2k','cliff_side':'2k','forrest_ground_01':'2k','mossy_rock':'2k','brown_planks_05':'2k','pine_bark':'2k','aerial_grass_rock':'2k'}
MOD = ['pine_sapling_small','fir_sapling','fern_02','shrub_03','shrub_02','rock_moss_set_01','rock_moss_set_02','rock_07','rock_09','stone_01','tree_stump_01','jacaranda_tree']
for t, res in TEX.items():
    try:
        f = json.loads(get('https://api.polyhaven.com/files/' + t))
        for m in ('Diffuse', 'nor_gl', 'Rough'):
            if m not in f: print('MISSING', t, m, list(f)[:12]); continue
            r = res if res in f[m] else sorted(f[m])[0]
            u = f[m][r]['jpg']['url'] if 'jpg' in f[m][r] else list(f[m][r].values())[0]['url']
            ext = os.path.splitext(u)[1]
            get(u, os.path.join(OUT, 'tex', '%s_%s%s' % (t, m, ext)))
        get('https://api.polyhaven.com/info/' + t, os.path.join(OUT, 'tex', t + '_info.json'))
        print('OK tex', t)
    except Exception as e:
        print('FAIL tex', t, e)
for mname in MOD:
    try:
        f = json.loads(get('https://api.polyhaven.com/files/' + mname))
        g = f['gltf']
        r = '1k' if '1k' in g else sorted(g)[0]
        entry = g[r]['gltf']
        d = os.path.join(OUT, 'models', mname)
        get(entry['url'], os.path.join(d, os.path.basename(entry['url'])))
        for rel, inc in entry.get('include', {}).items():
            get(inc['url'], os.path.join(d, rel))
        get('https://api.polyhaven.com/info/' + mname, os.path.join(d, mname + '_info.json'))
        print('OK model', mname, r, len(entry.get('include', {})))
    except Exception as e:
        print('FAIL model', mname, e)
