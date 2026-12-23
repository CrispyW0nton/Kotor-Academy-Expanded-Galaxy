"""Checks that "Install Basilisk.exe" contains exactly the code in this folder.

Usage (Python 3.14):  py -3.14 compare_with_exe.py "path/to/Install Basilisk.exe"
The program is only read, never started.
"""
import marshal, pathlib, struct, sys, types, zlib

HERE = pathlib.Path(__file__).resolve().parent
exe = pathlib.Path(sys.argv[1]).read_bytes()

# PyInstaller appends its archive to the program; this is the archive's end mark.
mark = exe.rfind(b"MEI\014\013\012\013\016")
_, length, toc, toc_length, version, _ = struct.unpack("!8sIIII64s", exe[mark:mark + 88])
start = mark + 88 - length
if version != sys.version_info[0] * 100 + sys.version_info[1]:
    sys.exit(f"Please run this with Python {version // 100}.{version % 100}, the version inside the installer.")

entries, table, pos = {}, exe[start + toc:start + toc + toc_length], 0
while pos < len(table):
    size, offset, packed, _, compressed, _ = struct.unpack("!IIIIBc", table[pos:pos + 18])
    name = table[pos + 18:pos + size].rstrip(b"\0").decode()
    entries[name] = (start + offset, packed, compressed)
    pos += size


def read(name):
    offset, packed, compressed = entries[name]
    data = exe[offset:offset + packed]
    return zlib.decompress(data) if compressed else data


def shape(code):
    constants = tuple(shape(c) if isinstance(c, types.CodeType) else repr(c) for c in code.co_consts)
    return code.co_name, code.co_code, code.co_names, code.co_varnames, constants


library = read(next(n for n in entries if n.lower().endswith(".pyz")))
index = dict(marshal.loads(library[struct.unpack("!i", library[8:12])[0]:]))
_, offset, packed = index["installer_core"]
shipped = {
    "installer.py": marshal.loads(read("installer")),
    "installer_core.py": marshal.loads(zlib.decompress(library[offset:offset + packed])),
}

same = True
for name, code in shipped.items():
    source = compile((HERE / name).read_bytes(), code.co_filename, "exec", dont_inherit=True, optimize=0)
    equal = shape(source) == shape(code)
    same &= equal
    print(f"{name}: {'identical to the code in the program' if equal else 'DIFFERENT'}")
sys.exit(0 if same else 1)
