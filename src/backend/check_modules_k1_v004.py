"""MODRT01 v002 (JA-START r18): MODRT01 v001 plus a per-row fingerprint memo. Read-only on both game installs.

v002 = v001 with one change: the KOTOR II source-fingerprint re-resolve (about 99% of the launch check, ~1.3 s per row)
is memoized per row. A memo verdict is reused only if ALL of these still hold, else the row is re-checked exactly as
in v001:
  * memo env: memo schema, Python major.minor, game and runtime paths, sha256 of this file and of the MOD01b checker,
    resolver and geometry sources, sha256 of the runtime/home jagamex86_64.dll and of the engine EXE (when passed);
  * row key: sha256 of the canonical row text (incl. its recorded source_fingerprint) + sha256 of the whole package;
  * game-side dependencies recorded when the verdict was computed: which of <m>.mod/.rim/_s.rim exist in Modules, the
    Override winner and sibling duplicates of every queried resource (an os.scandir mirror of the resolver's
    override_index; equality on the real install is part of the JA-START proof), and
    size + mtime_ns of every file the resolver used (chitin.key, module capsules, Override files, BIFs). The resolver
    itself already trusts size + mtime_ns for these files (check_modules_MOD01b_v001.QuickResources).
Every other v001 test (status, map name, frame, ABI, bsp/objects2 hashes, objects2 version, shadowing, legacy/waived)
still runs on every launch. Errors are never memoized. KJA_MODRT_NO_MEMO=1 disables the memo (v001 behaviour).
The memo is ``<home>/modrt01_launch/kja_modules_memo_MODRT01_v002.json`` (atomic replace; unreadable = ignored).

v001 description follows.

Reads the module install in the JA runtime (``<runtime>/base``):
  * ``kja_modules_install_MODRT01_v001.json`` (schema "MODRT01 install v1", written by
    tools/install_module_maps_MODRT01_v001.py): one row per module with its own pk3, content hashes and frame;
  * and/or the MOD01b manifest ``kja_modules_manifest_v001.json`` (schema "MOD01b manifest v1", single pk3).
MODRT01 rows win over MOD01b rows for the same module.

A row is READY only if: status READY in the manifest, the package holds maps/kja_<m>.bsp (+ .objects2 unless legacy)
with exactly the recorded SHA-256, the frame is the global KJA frame (36 u/m, zero origin, zero yaw), runtime ABI 2,
the source fingerprint still matches the effective KOTOR II resources (Override > module > chitin; legacy rows and
explicitly waived rows excepted, both labelled), and no other pk3 or loose file in base/home can shadow the map.

The plcaa legacy exemption (C007 decision P1): when no row covers plcaa and kja_testkit.pk3 holds maps/kja_plcaa.bsp,
a legacy READY row is added (no objects2, no MOD01b teleport). Set KJA_MODRT_NO_LEGACY=1 to disable.

Writes only new files under the JA home: ``modrt01_launch/kja_modules_status_MODRT01_<ns>.{ini,json}`` and
``base/kja_modules_launch.cfg`` (cvars for VERT05-restarted JA processes). Never raises from launch_args.
(v002 also replaces ``modrt01_launch/kja_modules_memo_MODRT01_v002.json``.)
"""
from __future__ import annotations
import argparse, hashlib, io, json, os, re, sys, time, traceback, zipfile
from pathlib import Path
sys.dont_write_bytecode = True
# Project root (also when run from a staging copy of tools/).
ROOT = Path(__file__).resolve().parent
INSTALL_NAME = 'kja_modules_install_MODRT01_v001.json'
MOD01B_NAME = 'kja_modules_manifest_v001.json'
INSTALL_SCHEMA = 'MODRT01 install v1'
IDLE_MAP = 'kja_idle'
NAME = re.compile(r'[a-z0-9_]{1,16}')
HEX = re.compile(r'[0-9a-f]{64}')
PASS_THROUGH = ('missing', 'stale', 'no_collision', 'disabled', 'version')


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def frame_of(row):
    f = row.get('frame') or {}
    upm = float(f.get('units_per_metre', 36.0)); origin = [float(x) for x in f.get('origin_m', [0, 0, 0])]
    yaw = float(f.get('yaw_deg', 0.0))
    if len(origin) != 3: raise ValueError('frame origin')
    return [upm, *origin, yaw]


def frame_text(values):
    return ','.join('%g' % v for v in values)


def global_frame(values):
    return values == [36.0, 0.0, 0.0, 0.0, 0.0]


def pk3_maps(path: Path):
    try:
        with zipfile.ZipFile(path) as z:
            return {n.lower() for n in z.namelist() if n.lower().startswith('maps/kja_') and n.lower().endswith('.bsp')}
    except (OSError, zipfile.BadZipFile):
        return set()


def load_rows(base: Path, log):
    """Return {module: row} in MODRT01 shape. MOD01b rows are converted; MODRT01 rows override."""
    rows = {}
    mod01b = base / 'base' / MOD01B_NAME
    if mod01b.is_file():
        data = json.loads(mod01b.read_text(encoding='utf-8'))
        if data.get('schema') != 'MOD01b manifest v1': raise ValueError('MOD01b manifest schema')
        for r in data.get('modules', []):
            m = r.get('module', '')
            if not NAME.fullmatch(m): raise ValueError('invalid MOD01b module ' + repr(m))
            status = r.get('status')
            if status == 'owned_by_KIT01': continue  # handled by the legacy exemption below
            rows[m] = dict(module=m, status=status, profile=data.get('profile', 'mod01b_manifest'), map='kja_' + m,
                           package=data.get('pk3'), map_sha256=r.get('map_sha256'), objects2_sha256=r.get('objects2_sha256'),
                           frame=dict(units_per_metre=36, origin_m=[0, 0, 0], yaw_deg=0), legacy=False,
                           runtime_abi=r.get('runtime_abi'), source_fingerprint=r.get('source_fingerprint'),
                           fingerprint='mod01b_manifest', manifest=str(mod01b))
        log(f'MODRT01 manifest {mod01b.name} rows={len(rows)}')
    install = base / 'base' / INSTALL_NAME
    if install.is_file():
        data = json.loads(install.read_text(encoding='utf-8'))
        if data.get('schema') != INSTALL_SCHEMA: raise ValueError('MODRT01 install schema')
        for r in data.get('modules', []):
            m = r.get('module', '')
            if not NAME.fullmatch(m): raise ValueError('invalid install module ' + repr(m))
            rows[m] = dict(r, manifest=str(install))
        log(f'MODRT01 manifest {install.name} rows={len(data.get("modules", []))}')
    return rows


def _tools_path():
    if str(ROOT / 'tools') not in sys.path: sys.path.insert(0, str(ROOT / 'tools'))


def _row_records(fp):
    """JKAINT01 (Claude, 2026-11-05): {resolved path: file record} of ONE row's recorded fingerprint."""
    out = {}
    for rec in list((fp or {}).get('resources', {}).values()) + (fp or {}).get('module_sources', []) + [(fp or {}).get('chitin_key', {})]:
        if isinstance(rec, dict) and 'path' in rec: out.setdefault(str(Path(rec['path']).resolve()), rec)
    return out


def _row_prior_resources(old):
    """JKAINT01 (Claude, 2026-11-05): MOD01b QuickResources seeds ONE shared prior with setdefault (first row wins), so the recorded file
    record a row is compared against depended on row order - some rows record sha256=null for the same file another row hashed. Adding
    the 202tel / dxm_101 attended rows flipped 711kor and dxm_990 from READY to stale/fingerprint and gave dxm_101 54 false differences
    (fresh full resolution: zero). The checked row's OWN record is used first (same size + mtime_ns trust as v002), then the shared prior."""
    class RowPriorResources(old.QuickResources):
        row_prior = {}
        def file_record(self, path):
            p = Path(path).resolve(); st = p.stat(); own = self.row_prior.get(str(p))
            if own and own.get('size') == st.st_size and own.get('mtime_ns') == st.st_mtime_ns:
                self.quick += 1; return {k: own.get(k) for k in ('path', 'size', 'mtime_ns', 'sha256')}
            return super().file_record(path)
    return RowPriorResources


def fingerprint_check(game: Path, row, cache):
    """(ok, deps): the v001 fingerprint verdict plus every game-side input it depended on (for the memo)."""
    _tools_path()
    import check_modules_MOD01b_v001 as old
    resolver = cache.get('resolver')
    if resolver is None:  # one resolver; the checked row's own records first, then every row's prior (size+mtime quick checks)
        resolver = cache['resolver'] = _row_prior_resources(old)(game, cache['prior'])
    resolver.row_prior = _row_records(row.get('source_fingerprint'))
    fresh = resolver.refresh_fingerprint(row['module'], row)
    ok = (not any(x.get('ambiguous_siblings') for x in resolver.used.values())
          and old.semantic(fresh) == old.semantic(row['source_fingerprint']))
    return ok, deps_of(resolver, fresh, row['module'])


def fingerprint_ok(game: Path, row, cache):
    """True if the recorded fingerprint still equals the effective KOTOR II resources (MOD01b semantics)."""
    return fingerprint_check(game, row, cache)[0]


# ---- JA-START r18 memo -------------------------------------------------------------------------------------------
MEMO_NAME = 'kja_modules_memo_MODRT01_v002.json'
MEMO_SCHEMA = 'MODRT01 memo v1'
CODE_FILES = ('check_modules_MOD01b_v001.py', 'convert_modules_MOD01b_v001.py', 'geometry_MOD01b_v001.py')


def _opt(p):
    return str(p) if p is not None else None


def deps_of(resolver, fresh, module):
    """What the verdict depended on, in the resolver's own path spelling (convert_modules_MOD01b_v001.Resources)."""
    files = {}
    for rec in [fresh.get('chitin_key') or {}, *fresh.get('module_sources', []), *fresh.get('resources', {}).values()]:
        if 'path' in rec: files[rec['path']] = [rec['size'], rec['mtime_ns']]
    names = {n: _opt(resolver.files.get(n)) for n in (module + '.mod', module + '.rim', module + '_s.rim')}
    over = {q: [_opt(resolver.overrides.get(q)), resolver.duplicates.get(q)] for q in sorted(fresh.get('queries', {}))}
    return dict(files=files, modules=names, override=over)


def _scan(directory: Path):
    with os.scandir(directory) as it: return list(it)


def override_index_fast(game: Path):
    """convert_modules_MOD01b_v001.override_index (retail 00723220: root, then direct child dirs, first AddKey wins,
    enumeration order) with the same path spelling, but from os.scandir entry attributes: no stat per file (the
    TSLRCM Override has ~9.4k files; the Path version spends ~2.2 s in is_file/is_dir). Equality on the real install
    is asserted by the JA-START proof."""
    root = Path(game) / 'Override'
    result, duplicates = {}, {}
    if not root.is_dir(): return result, duplicates
    top = _scan(root)
    listing = [(root, top)] + [(root / e.name, _scan(root / e.name)) for e in top if e.is_dir()]
    for directory, entries in listing:
        for e in entries:
            if not e.is_file(): continue
            key, path = e.name.lower(), directory / e.name
            if key in result: duplicates.setdefault(key, [str(result[key])]).append(str(path))
            else: result[key] = path
    return result, duplicates


class GameState:
    """Modules listing + Override index in the resolver's own spelling (convert_modules_MOD01b_v001.Resources)."""
    def __init__(self, game):
        g = Path(game).resolve()
        self.files = {e.name.lower(): g / 'Modules' / e.name for e in _scan(g / 'Modules') if e.is_file()}
        self.overrides, self.duplicates = override_index_fast(g)
        self.stats = {}  # rows share BIFs, chitin.key and capsules: stat each path once per launch

    def stat(self, p):
        if p not in self.stats:
            try: st = os.stat(p); self.stats[p] = [st.st_size, st.st_mtime_ns]
            except OSError: self.stats[p] = None
        return self.stats[p]


def deps_ok(deps, state):
    for n, p in deps['modules'].items():
        if _opt(state.files.get(n)) != p: return False
    for q, (winner, duplicates) in deps['override'].items():
        if _opt(state.overrides.get(q)) != winner or state.duplicates.get(q) != duplicates: return False
    for p, recorded in deps['files'].items():
        if state.stat(p) != list(recorded): return False
    return True


def file_sha(p):
    try: return sha256(Path(p).read_bytes())
    except OSError: return None


def memo_env(game, base, home, engine=None):
    binaries = {}
    for p in (Path(base) / 'base' / 'jagamex86_64.dll', Path(home) / 'base' / 'jagamex86_64.dll', engine):
        if p is not None and (p == engine or Path(p).exists()): binaries[str(Path(p).resolve()).lower()] = file_sha(p)
    code = {Path(__file__).name: file_sha(Path(__file__).resolve())}
    code.update({n: file_sha(ROOT / 'tools' / n) for n in CODE_FILES})
    return dict(schema=MEMO_SCHEMA, python=list(sys.version_info[:2]), game=str(Path(game).resolve()).lower(),
                base=str(Path(base).resolve()).lower(), code=code, binaries=binaries)


def row_key(row, package_sha256):
    return sha256(json.dumps(dict(row=row, package_sha256=package_sha256), sort_keys=True, separators=(',', ':'),
                             default=str).encode('utf-8'))


class Memo:
    """Per-row fingerprint verdicts. A verdict is reused only for the same env, row key and unchanged deps."""
    def __init__(self, home, env):
        self.path = Path(home).resolve() / 'modrt01_launch' / MEMO_NAME
        self.env, self.entries, self.kept, self.state = env, {}, {}, None
        self.hits = self.rechecked = 0
        self.note = 'cold'
        try:
            data = json.loads(self.path.read_text(encoding='utf-8'))
            if data.get('schema') != MEMO_SCHEMA: self.note = 'schema_changed'
            elif data.get('env') != env: self.note = 'env_changed'
            else: self.entries, self.note = dict(data.get('entries') or {}), 'warm'
        except FileNotFoundError:
            pass
        except Exception as e:  # unreadable memo = cold start, never a launch failure
            self.note = 'unreadable:' + type(e).__name__

    def verdict(self, game, module, key, compute):
        """(ok, 'hit'|'miss'). compute() is the v001 check; its exceptions propagate (and are not memoized)."""
        e = self.entries.get(module)
        if isinstance(e, dict) and e.get('key') == key and isinstance(e.get('ok'), bool):
            try:
                if self.state is None: self.state = GameState(game)
                if deps_ok(e['deps'], self.state):
                    self.hits += 1; self.kept[module] = e
                    return e['ok'], 'hit'
            except Exception:
                pass
        ok, deps = compute()
        self.rechecked += 1
        self.kept[module] = dict(key=key, ok=bool(ok), deps=deps)
        return bool(ok), 'miss'

    def save(self):
        """Write the verdicts of this launch only (rows no longer present are dropped). Atomic; True if written."""
        if self.note == 'warm' and self.kept == self.entries: return False
        self.path.parent.mkdir(parents=True, exist_ok=True)
        tmp = self.path.with_name(self.path.name + '.%d.tmp' % os.getpid())
        tmp.write_text(json.dumps(dict(schema=MEMO_SCHEMA, env=self.env, entries=self.kept), sort_keys=True), encoding='utf-8')
        os.replace(tmp, self.path)
        return True

    def summary(self):
        return dict(state=self.note, hits=self.hits, rechecked=self.rechecked, path=str(self.path))


K1_HOSTS = frozenset(["danm13","danm14aa","danm14ab","danm14ac","danm14ad","danm14ae","danm15","danm16","ebo_m12aa","ebo_m40aa","ebo_m40ad","ebo_m41aa","ebo_m46ab","001ebo","end_m01ab","kas_m22aa","kas_m22ab","kas_m23aa","kas_m23ab","kas_m23ac","kas_m23ad","kas_m24aa","kas_m25aa","korr_m33aa","korr_m33ab","korr_m34aa","korr_m35aa","korr_m36aa","korr_m37aa","korr_m38aa","korr_m38ab","korr_m39aa","lev_m40aa","lev_m40ab","lev_m40ac","lev_m40ad","liv_m99aa","m12ab","manm26aa","manm26ab","manm26ac","manm26ad","manm26ae","manm26mg","manm27aa","manm28aa","manm28ab","manm28ac","manm28ad","sta_m45aa","sta_m45ab","sta_m45ac","sta_m45ad","stunt_00","stunt_03a","stunt_06","stunt_07","stunt_12","stunt_14","stunt_16","stunt_18","stunt_19","stunt_31b","stunt_34","stunt_35","stunt_42","stunt_44","stunt_50a","stunt_51a","stunt_54a","stunt_55a","stunt_56a","stunt_57","tar_m02aa","tar_m02ab","tar_m02ac","tar_m02ad","tar_m02ae","tar_m02af","tar_m03aa","tar_m03ab","tar_m03ad","tar_m03ae","tar_m03af","tar_m03mg","tar_m04aa","tar_m05aa","tar_m05ab","tar_m08aa","tar_m09aa","tar_m09ab","tar_m10aa","tar_m10ab","tar_m10ac","tar_m11aa","tar_m11ab","tat_m17aa","tat_m17ab","tat_m17ac","tat_m17ad","tat_m17ae","tat_m17af","tat_m17ag","tat_m17mg","tat_m18aa","tat_m18ab","tat_m18ac","tat_m20aa","unk_m41aa","unk_m41ab","unk_m41ac","unk_m41ad","unk_m42aa","unk_m43aa","unk_m44aa","unk_m44ab","unk_m44ac"])

# The one KOTOR I area whose Jedi Academy map keeps its own name (director, Nov 28 2026: the Foundry ships to players).
K1_OWN_MAPS = {'kja_foundry': 'kja_kja_foundry'}

def campaign_map(row, module):
    campaign = row.get('campaign', 'k2')
    if campaign == 'k1':
        if module in K1_OWN_MAPS: return K1_OWN_MAPS[module]
        if module not in K1_HOSTS: raise ValueError('unknown K1 host')
        return 'kja_k1_' + module
    if campaign != 'k2': raise ValueError('unknown campaign')
    return 'kja_' + module


def check(game: Path, base: Path, home: Path, log=print, memo: Memo | None = None):
    started = time.perf_counter()
    base, home = Path(base), Path(home)
    rows = load_rows(base, log)
    testkit = base / 'base' / 'kja_testkit.pk3'
    if 'plcaa' not in rows and os.environ.get('KJA_MODRT_NO_LEGACY') != '1' and 'maps/kja_plcaa.bsp' in pk3_maps(testkit):
        with zipfile.ZipFile(testkit) as z: digest = sha256(z.read('maps/kja_plcaa.bsp'))
        rows['plcaa'] = dict(module='plcaa', status='READY', profile='legacy_KIT01_P1', map='kja_plcaa',
                             package=testkit.name, map_sha256=digest, objects2_sha256=None,
                             frame=dict(units_per_metre=36, origin_m=[0, 0, 0], yaw_deg=0), legacy=True, runtime_abi=2,
                             fingerprint='legacy', manifest='(implicit legacy exemption P1)')
        log('MODRT01 legacy exemption plcaa -> kja_plcaa (KIT01, no objects2, no teleport)')
    # Every pk3/loose map JA can see. A READY map must come from exactly its own package.
    seen = {}
    for directory in (base / 'base', home / 'base'):
        if not directory.is_dir(): continue
        for p in sorted(directory.glob('*.pk3')):
            for n in pk3_maps(p): seen.setdefault(n, set()).add(str(p.resolve()).lower())
        maps = directory / 'maps'
        if maps.is_dir():
            for p in maps.glob('kja_*.bsp'): seen.setdefault('maps/' + p.name.lower(), set()).add('loose:' + str(p.resolve()).lower())
    results, cache = [], dict(prior=[r['source_fingerprint'] for r in rows.values() if r.get('source_fingerprint')])
    for m in sorted(rows):
        r = rows[m]; status = r.get('status'); reason = ''
        try: named = campaign_map(r, m)
        except ValueError: named = ''  # a row for a host this build does not know is refused alone, not the campaign
        out = dict(module=m, source_status=status, map=named, map_sha256=r.get('map_sha256') or '',
                   objects2_sha256=r.get('objects2_sha256') or '', legacy=bool(r.get('legacy')),
                   profile=str(r.get('profile') or '').encode('ascii', 'replace').decode()[:31], package=r.get('package') or '',
                   fingerprint=r.get('fingerprint') or '', frame='', manifest=r.get('manifest'))
        try:
            values = frame_of(r); out['frame'] = frame_text(values)
            if status != 'READY':
                status = status if status in PASS_THROUGH else 'unqualified'; reason = 'manifest_' + str(r.get('status'))
            elif r.get('map') not in (None, campaign_map(r, m)): status, reason = 'unqualified', 'map_name'
            elif not global_frame(values): status, reason = 'unqualified', 'frame_unsupported'
            elif not out['legacy'] and r.get('runtime_abi') != 2: status, reason = 'version', 'runtime_abi'
            elif not HEX.fullmatch(out['map_sha256']) or (not out['legacy'] and not HEX.fullmatch(out['objects2_sha256'])):
                status, reason = 'stale', 'hash_missing'
            else:
                package = (base / 'base' / out['package']).resolve()
                if not out['package'] or package.parent != (base / 'base').resolve() or not package.is_file():
                    status, reason = 'missing', 'package_missing'
                else:
                    # v002: hash the exact bytes that are verified (package sha256 is part of the memo row key).
                    data = package.read_bytes(); package_sha = sha256(data); out['package_sha256'] = package_sha
                    with zipfile.ZipFile(io.BytesIO(data)) as z:
                        names = {n.lower(): n for n in z.namelist()}
                        bsp = z.read(names['maps/' + campaign_map(r, m) + '.bsp']) if 'maps/' + campaign_map(r, m) + '.bsp' in names else None
                        obj = z.read(names['maps/' + campaign_map(r, m) + '.objects2']) if 'maps/' + campaign_map(r, m) + '.objects2' in names else None
                    if bsp is None or (obj is None and not out['legacy']): status, reason = 'missing', 'package_member'
                    elif sha256(bsp) != out['map_sha256']: status, reason = 'stale', 'bsp_hash'
                    elif not out['legacy'] and sha256(obj) != out['objects2_sha256']: status, reason = 'stale', 'objects2_hash'
                    elif not out['legacy'] and obj.splitlines()[0].strip() != b'MOD01b 2': status, reason = 'version', 'objects2_version'
                    elif seen.get('maps/' + campaign_map(r, m) + '.bsp', set()) != {str(package).lower()}: status, reason = 'stale', 'shadowed'
                    elif out['fingerprint'] in ('legacy',) and out['legacy']: status, reason = 'READY', 'legacy'
                    elif out['fingerprint'] == 'waived': status, reason = 'READY', 'fingerprint_waived'
                    elif not r.get('source_fingerprint'): status, reason = 'stale', 'no_fingerprint'
                    else:
                        if memo is None:
                            ok = fingerprint_ok(Path(game), r, cache); out['memo'] = 'off'
                        else:
                            ok, out['memo'] = memo.verdict(Path(game), m, row_key(r, package_sha),
                                                           lambda: fingerprint_check(Path(game), r, cache))
                        status, reason = ('READY', 'fingerprint_ok') if ok else ('stale', 'fingerprint')
        except Exception as e:  # any surprise is a non-READY row, never a launch failure
            status, reason = 'stale', 'error:' + type(e).__name__
        out.update(status=status, reason=reason)
        results.append(out)
    idle = 'maps/' + IDLE_MAP + '.bsp' in seen
    result = dict(schema='MODRT01 launch v1', game=str(game), base=str(base), home=str(home), idle_map=IDLE_MAP,
                  idle_present=idle, modules=results)
    if memo is not None:
        result['memo'] = memo.summary()
        log('MODRT01 memo state=%s hits=%d rechecked=%d check_s=%.2f' % (memo.note, memo.hits, memo.rechecked,
                                                                          time.perf_counter() - started))
    return result


def write_status(result, home: Path, ini_path: Path):
    home = Path(home).resolve()
    out = home / 'modrt01_launch'; out.mkdir(parents=True, exist_ok=True)
    status = out / ('kja_modules_status_MODRT01_' + str(time.time_ns()) + '.ini')
    lines = ['; MODRT01 v001 launch status. Generated; never edit.', '[launch]', 'protocol=2', 'modrt=1',
             'idle_map=' + result['idle_map'], 'idle_present=' + ('1' if result['idle_present'] else '0')]
    for r in result['modules']:
        lines += ['[module.' + r['module'] + ']', 'status=' + r['status'], 'reason=' + r['reason'], 'map=' + r['map'],
                  'map_sha256=' + (r['map_sha256'] if r['status'] == 'READY' else ''),
                  'objects2_sha256=' + (r['objects2_sha256'] if r['status'] == 'READY' else ''),
                  'frame=' + r['frame'], 'legacy=' + ('1' if r['legacy'] else '0'), 'profile=' + r['profile'],
                  'package=' + r['package'], 'fingerprint=' + r['fingerprint']]
    with status.open('x', encoding='ascii', newline='\r\n') as f: f.write('\n'.join(lines) + '\n')
    with status.with_suffix('.json').open('x', encoding='utf-8') as f: json.dump(dict(result, modules_ini=str(ini_path)), f, indent=2)
    cfg = home / 'base' / 'kja_modules_launch.cfg'; cfg.parent.mkdir(parents=True, exist_ok=True)
    text = ('// MODRT01 v002: generated per launch by tools/check_modules_MODRT01_v002.py. JA execs this file when\n'
            '// kja_modules_status is unset (VERT05 peer restarts pass no module cvars).\n'
            'set kja_modules_status "%s"\nset kja_modules_ini "%s"\n' % (status, ini_path))
    tmp = cfg.with_name(cfg.name + '.tmp'); tmp.write_text(text, encoding='utf-8'); os.replace(tmp, cfg)
    return status

