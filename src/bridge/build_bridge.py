"""Build the Kotor Academy bridge (kja-bridge-k2.dll, 32-bit) for one campaign from this folder.

Run from a Visual Studio 2022 x86 prompt (vcvarsall.bat x86 10.0.26100.0 -vcvars_ver=14.44):
    python build_bridge.py k2      -> k2/out/kja-bridge-k2.dll   (KOTOR II campaign)
    python build_bridge.py k1      -> k1/out/kja-bridge-k2.dll   (KOTOR I campaign)

Sources and include folders are passed to cl as absolute paths, together with /d1trimfile:<game folder>\\.
MSVC derives the names of internal (anonymous namespace) symbols from the trimmed source name, and those names
decide where functions land in the image, so a build with relative paths produces the same code at different
addresses. With absolute paths the image matches the shipped one except for the link timestamp."""
import hashlib, json, re, subprocess, sys
from pathlib import Path

game = sys.argv[1]
here = Path(__file__).resolve().parent
root = here / game
rec = json.loads((here / f'{game}_build.json').read_text())
(root / 'obj').mkdir(exist_ok=True)
(root / 'out').mkdir(exist_ok=True)


# The shipped DLLs were compiled from a folder spelled BRIDGE. The trimmed path keeps its spelling, so pass it the same
# way; Windows resolves it to bridge/ regardless.
def spelled(path):
    return re.sub(r'^bridge(?=/)', 'BRIDGE', path)


def absolute(option):
    m = re.fullmatch(r'/I"?([^"]+)"?', option)
    return f'/I"{root / spelled(m.group(1))}"' if m else option


for unit in rec['units']:
    obj = root / 'obj' / f"{unit['unit']}.obj"
    args = [absolute(o) for o in unit['options']]
    args += [f'"{root / spelled(unit["source"])}"', f'/Fo"{obj}"', f'/d1trimfile:{root}\\']
    rsp = root / 'obj' / f"{unit['unit']}.rsp"
    rsp.write_text('\n'.join(args))
    if subprocess.run(['cl.exe', '@' + str(rsp)], cwd=root / 'obj').returncode:
        sys.exit('compile failed: ' + unit['unit'])

link = rec['link']
if link.get('import_stub'):
    subprocess.run(['ml.exe', '/nologo', '/safeseh', '/c', '/coff', '/Fo' + str(root / 'obj' / 'imports.obj'),
                    str(root / 'imports.asm')], check=True)

out = root / 'out' / 'kja-bridge-k2.dll'
args = link['options'] + [f'/DEF:{root / "exports.def"}', f'/OUT:{out}', f'/IMPLIB:{root / "out" / "kja-bridge-k2.lib"}']
args += [f'"{root / "obj" / o}"' for o in link['objects']]
(root / 'out' / 'link.rsp').write_text('\n'.join(args))
subprocess.run(['link.exe', '@' + str(root / 'out' / 'link.rsp')], check=True)
print(out, hashlib.sha256(out.read_bytes()).hexdigest())
print('shipped', rec['shipped_sha256'])
