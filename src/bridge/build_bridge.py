"""Build the Kotor Academy bridge (kja-bridge-k2.dll, 32-bit) for one campaign from this folder.
Run in a Visual Studio 2022 x86 environment (vcvarsall.bat x86 10.0.26100.0 -vcvars_ver=14.44), from this folder:
    python build_bridge.py k1      -> k1/out/k1/kja-bridge-k2.dll   (KOTOR I campaign)
    python build_bridge.py k2      -> k2/out/k2/kja-bridge-k2.dll   (KOTOR II campaign)"""
import hashlib, json, subprocess, sys
from pathlib import Path
g = sys.argv[1]; here = Path(__file__).resolve().parent; root = here / g
rec = json.loads((here / f'{g}_build.json').read_text())
(root / 'obj' / g).mkdir(parents=True, exist_ok=True); (root / 'out' / g).mkdir(parents=True, exist_ok=True)
for u in rec['units']:
    rsp = root / 'obj' / g / f"{u['unit']}.rsp"
    rsp.write_text(' '.join(u['options'] + ['/c', '"%s"' % u['source'], '/Fo"%s"' % u['object']]))
    if subprocess.run(['cl.exe', '@' + str(rsp)], cwd=root).returncode: sys.exit('compile failed: ' + u['unit'])
if rec['link'].get('import_stub'):
    subprocess.run(['ml.exe', '/nologo', '/safeseh', '/c', '/Fo' + f'obj/{g}/imports.obj', 'imports.asm'], cwd=root, check=True)
rsp = root / 'out' / g / 'link.rsp'
rsp.write_text('\n'.join(rec['link']['options'] + ['"%s"' % o for o in rec['link']['objects']]))
subprocess.run(['link.exe', '@' + str(rsp)], cwd=root, check=True)
out = root / rec['link']['output']; print(out, hashlib.sha256(out.read_bytes()).hexdigest()); print('shipped:', rec['shipped_sha256'])
