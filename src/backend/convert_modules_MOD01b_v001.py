# Read-only Setup projection of the pinned MOD01b resolver, GPL-2.0-only.
import hashlib
from pathlib import Path
import json
import struct
ROOT = Path(__file__).resolve().parent

def digest(data):
    return hashlib.sha256(data).hexdigest()

def file_digest(path):
    with Path(path).open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()

def override_index(game):
    """Retail 00723220: root, then direct child dirs; first AddKey wins.

    00723318/00723409/0072348e pass sort=0. Preserve filesystem enumeration
    order, not alphabetical order. Sibling duplicates are retained in evidence.
    """
    root = Path(game) / 'Override'
    result, duplicates = {}, {}
    if not root.is_dir():
        return result, duplicates
    dirs = [root] + [x for x in root.iterdir() if x.is_dir()]
    for directory in dirs:
        for path in directory.iterdir():
            if not path.is_file():
                continue
            key = path.name.lower()
            if key in result:
                duplicates.setdefault(key, [str(result[key])]).append(str(path))
            else:
                result[key] = path
    return result, duplicates

class Resources:
    def __init__(self, game):
        import geometry_MOD01b_v001 as g
        self.g = g
        self.game = Path(game).resolve()
        self.files = {x.name.lower(): x for x in (self.game / 'Modules').iterdir() if x.is_file()}
        self.overrides, self.duplicates = override_index(self.game)
        # Parse only the KEY index. PyKotor's eager FileResource construction
        # repeatedly resolves filesystem paths; keep BIF reads lazy and bounded.
        raw = (self.game/'chitin.key').read_bytes()
        if raw[:8] != b'KEY V1  ':
            raise ValueError('unsupported KEY header')
        bif_count, key_count, file_offset, key_offset = struct.unpack_from('<4I', raw, 8)
        bifs = []
        for i in range(bif_count):
            _, offset, length, _ = struct.unpack_from('<IIHH', raw, file_offset+i*12)
            filename = raw[offset:offset+length].split(b'\0')[0].decode('ascii').replace('\\','/')
            path = (self.game/filename).resolve()
            if not path.is_relative_to(self.game):
                raise ValueError('KEY BIF path escapes install')
            bifs.append(path)
        self.base = {}
        for i in range(key_count):
            name, typ, resource_id = struct.unpack_from('<16sHI', raw, key_offset+i*22)
            self.base.setdefault((name.split(b'\0')[0].decode('ascii').lower(), g.R.from_id(typ)),
                                 (bifs[resource_id >> 20], resource_id & 0xfffff))
        self.file_cache = {}
        self.geometry_cache = {}
        self.mode = 'wok_portal'

    def file_record(self, path):
        path = Path(path).resolve()
        st = path.stat()
        key = (str(path), st.st_size, st.st_mtime_ns)
        if key not in self.file_cache:
            self.file_cache[key] = dict(path=str(path), size=st.st_size, mtime_ns=st.st_mtime_ns, sha256=file_digest(path))
        return dict(self.file_cache[key])

    def module(self, name):
        self.name = name
        self.local, self.used, self.queries, self.module_files = {}, {}, {}, []
        self.portals, self.room_results, self.reference_walk = [], [], []
        self.key_record = self.file_record(self.game / 'chitin.key')
        # 00531c50 chooses MOD before the main RIM for CURRENTGAME; 00715c00
        # suppresses _s.rim when MOD exists. Never merge stock ARE/GIT into MOD.
        names = [name + '.mod'] if name + '.mod' in self.files else [name + '.rim', name + '_s.rim']
        for filename in names:
            p = self.files.get(filename)
            if not p:
                continue
            self.module_files.append(self.file_record(p))
            raw = p.read_bytes()
            capsule = self.g.read_erf(raw) if p.suffix.lower() == '.mod' else self.g.read_rim(raw)
            for r in capsule:
                self.local.setdefault((str(r.resref).lower(), r.restype), (r.data, p))
        key = self.game / 'chitin.key'
        self.key_record = self.file_record(key)

    def get(self, name, typ, required=True):
        key = (str(name).lower(), typ)
        resource = key[0] + '.' + typ.extension
        self.queries[resource] = int(typ)
        p = self.overrides.get(resource)
        if p:
            data = p.read_bytes()
        elif key in self.local:
            data, p = self.local[key]
        elif key in self.base:
            p, resource_index = self.base[key]
            with p.open('rb') as f:
                header = f.read(20)
                if header[:8] != b'BIFFV1  ':
                    raise ValueError('unsupported BIF header '+str(p))
                count, _, table_offset = struct.unpack_from('<3I', header, 8)
                if resource_index >= count:
                    raise ValueError('KEY resource outside BIF table')
                f.seek(table_offset+resource_index*16)
                _, offset, size, _ = struct.unpack('<4I', f.read(16))
                f.seek(offset)
                data = f.read(size)
                if len(data) != size:
                    raise ValueError('truncated BIF resource')
        else:
            self.used[resource] = dict(missing=True)
            if required:
                raise ValueError('missing resource ' + resource)
            return None
        rec = self.file_record(p)
        rec.update(resource_sha256=digest(data), resource_size=len(data))
        if resource in self.duplicates:
            rec['override_duplicates'] = self.duplicates[resource]
            # Fail closed for sibling duplicates until native A/W enumeration
            # parity is qualified on the player's filesystem. Root wins exactly.
            rec['ambiguous_siblings'] = Path(self.duplicates[resource][0]).parent != self.game / 'Override'
        self.used[resource] = rec
        return data

    def fingerprint(self):
        value = dict(resources=self.used, queries=self.queries, module_sources=self.module_files, chitin_key=self.key_record)
        return dict(value, sha256=digest(json.dumps(value, sort_keys=True).encode()))

    def refresh_fingerprint(self, name, receipt):
        self.module(name)
        for resource, type_id in receipt['source_fingerprint']['queries'].items():
            self.get(resource.rsplit('.', 1)[0], self.g.R.from_id(type_id), False)
        return self.fingerprint()
