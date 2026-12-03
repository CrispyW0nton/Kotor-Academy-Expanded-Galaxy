"""Installed-only JA startup and MODRT01 contract, with no project discovery.

The release must supply a reviewed MODRT01 source contract. It pins whole input
files from the accepted baseline; unknown or changed inputs yield native control.
No runtime parser is allowed to rediscover a developer source tree.
"""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import time
import zipfile

from installer.common_v1 import Refused, contained, no_links, read_json, target, write_json
from installer.launch_protocol_v1 import Cancelled

CONFIG = 'RUNTIME/launch_v1.json'
ENGINE = 'RUNTIME/ja/dist/openjk_sp.x86_64.exe'
COMPILER = 'RUNTIME/input/kja_keys_INPUT01.exe'
BASE = 'ja/base'
MODULES = 'RUNTIME/ja/base/launch_modules_v1.json'
REQUIRED = (
    CONFIG, ENGINE, COMPILER,
    'RUNTIME/ja/base/jagamex86_64.dll', 'RUNTIME/ja/base/kja.cfg',
    'RUNTIME/ja/dist/rdsp-vanilla_x86_64.dll', 'RUNTIME/ja/dist/SDL2.dll',
    'RUNTIME/ja/dist/msvcp140.dll', 'RUNTIME/ja/dist/vcruntime140.dll',
    'RUNTIME/ja/dist/vcruntime140_1.dll', 'GAME/BasiliskLauncher.exe',
    'GAME/KotorPatcher.dll', 'GAME/patch_config.toml', 'GAME/patches/kja-bridge-k2.dll',
    'GAME/patches/kja_handoff.ini',
)
CRITICAL_ALLOWLIST = set(REQUIRED) | {
    'GAME/patches/custom-animation-core.dll', 'GAME/sqlite3.dll',
    'GAME/msvcp140.dll', 'GAME/vcruntime140.dll', 'GAME/vcruntime140_1.dll',
    'GAME/BasiliskLauncher.dll', 'GAME/BasiliskLauncher.runtimeconfig.json',
    'GAME/BasiliskLauncher.deps.json',
}


def installed_config(root):
    cfg = read_json(target(root, CONFIG), 64 * 1024)
    if cfg.get('schema') != 'KJA installed launch v1':
        raise Refused('Missing installed runtime contract. Choose Repair or start plain KOTOR II.')
    # No arbitrary executable or command line from local configuration.
    if not re.fullmatch('[a-z0-9_]{1,31}', cfg.get('map', '')):
        raise Refused('Invalid hidden Jedi Academy startup map')
    for n in ('keymap', 'creature_ini'):
        if n in cfg:
            p = contained(root, cfg[n])
            if not p.is_relative_to(Path(root) / 'patches'):
                raise Refused('Runtime input must be a game patches file: ' + n)
    if cfg.get('peer_autorestart', False):
        raise Refused('This installed launch contract requires peer_autorestart=false')
    import configparser
    handoff = configparser.ConfigParser(interpolation=None, strict=True)
    handoff.read_string(target(root, 'GAME/patches/kja_handoff.ini').read_text(encoding='utf-8-sig'))
    if handoff.get('peer', 'peer_autorestart', fallback='0').strip() != '0':
        raise Refused('Installed peer auto-restart must be disabled; Repair or start plain')
    # A manual bridge restart must also be unable to escape the launcher job or
    # resurrect a developer path. Only this service creates the hidden process.
    if any(handoff.get('peer', k, fallback='').strip() for k in ('exe','cwd','basepath','homepath','pidfile')):
        raise Refused('Installed peer process paths must be empty; Repair or start plain')
    return cfg


def source_inventory(root):
    """Name/type topology covers new Override winners and added module capsules.

    Exact bytes of every contributing source are separately hash/identity pinned.
    A new path changes this token even if no previously installed path changed.
    """
    root, names = Path(root), []
    for rel in ('Override', 'Modules'):
        top = no_links(root / rel)
        if not top.exists():
            continue
        stack = [(top, 0)]
        while stack:
            directory, depth = stack.pop()
            no_links(directory)
            with os.scandir(directory) as it:
                for e in it:
                    if e.is_symlink() or getattr(e.stat(follow_symlinks=False), 'st_file_attributes', 0) & 0x400:
                        raise Refused('Linked mod input is unsupported')
                    kind = 'd' if e.is_dir(follow_symlinks=False) else 'f'
                    names.append([str(Path(e.path).relative_to(root)).replace('\\', '/').casefold(), kind])
                    if kind == 'd' and rel == 'Override' and depth == 0:
                        stack.append((Path(e.path), 1))
    return hashlib.sha256(json.dumps(sorted(names), separators=(',', ':')).encode()).hexdigest()


def module_rows(root):
    try:
        data = read_json(target(root, MODULES), 16 * 1024 * 1024)
    except FileNotFoundError:
        return {}, []
    if data.get('schema') != 'KJA MODRT01 source contract v1':
        raise Refused('Invalid installed module contract')
    rows = data.get('modules', [])
    if not isinstance(rows, list) or len(rows) > 2000:
        raise Refused('Module contract exceeds budget')
    return data, rows


def module_sources(root):
    data, rows = module_rows(root)
    result = {}
    for r in rows:
        for f in r.get('sources', []):
            # These are read-only baseline references, not install destinations.
            parts = f['target'].split('/')
            if parts[0] != 'GAME' or parts[1].casefold() in ('saves', 'cloudsaves', '.kja', 'swkotor2.ini'):
                raise Refused('Invalid module source reference')
            target(root, f['target'])
            if not re.fullmatch('[0-9a-f]{64}', f['sha256']):
                raise Refused('Module source requires a whole-file SHA256')
            if f['target'] in result and result[f['target']] != f['sha256']:
                raise Refused('Conflicting module source pins')
            result[f['target']] = f['sha256']
    return [dict(target=k, sha256=v) for k, v in result.items()]


def validate_packages(root, progress):
    """Install/Verify only: read actual map/object bytes, never a JSON ready flag."""
    _, rows = module_rows(root)
    for i, row in enumerate(rows):
        progress.check()
        if row.get('status') != 'READY':
            continue
        module = row['module']
        if not re.fullmatch('[a-z0-9_]{1,16}', module) or row.get('runtime_abi') != 2:
            raise Refused('Module ABI/name is invalid')
        if row.get('frame') != [36, 0, 0, 0, 0]:
            raise Refused('Module coordinate frame is invalid')
        if not row.get('sources') or not re.fullmatch('[0-9a-f]{64}', row.get('qualification_sha256', '')):
            raise Refused('Module lacks reviewed source-qualification evidence')
        package = target(root, row['package'])
        if not row['package'].startswith('RUNTIME/ja/base/'):
            raise Refused('Module package must stay in installed JA base')
        with zipfile.ZipFile(package) as z:
            if len({n.casefold() for n in z.namelist()}) != len(z.namelist()):
                raise Refused('Duplicate/case-colliding package members')
            for suffix, key in (('bsp', 'map_sha256'), ('objects2', 'objects2_sha256')):
                info = z.getinfo('maps/kja_' + module + '.' + suffix)
                if info.file_size > 256 * 1024 * 1024:
                    raise Refused('Module member exceeds verification budget')
                h = hashlib.sha256()
                with z.open(info) as stream:
                    first = stream.read(64)
                    if suffix == 'objects2' and first.splitlines()[0].strip() != b'MOD01b 2':
                        raise Refused('Module objects2 ABI mismatch')
                    h.update(first)
                    while b := stream.read(1024 * 1024):
                        progress.check()
                        h.update(b)
                if h.hexdigest() != row[key]:
                    raise Refused('Module package differs: ' + module)
        progress.detail = f'{i+1}/{len(rows)} module packages verified'


def module_args(root, home, verified, progress):
    """Reuse only byte-verified packages/sources with unchanged full identities.

    A broken module affects its native-control verdict, never the Play action.
    Any topology change disables all collision rows until the explicit new profile
    is qualified; no claim that arbitrary newly installed mods are compatible.
    """
    data, rows = module_rows(root)
    try:
        good_topology = (data.get('source_inventory_sha256') == source_inventory(root) and
                         verified.checked.get(MODULES) is not None and
                         verified.checked.get(MODULES) == verified.get('qualified_contract'))
    except (Refused, OSError):
        good_topology = False
    lines = ['[launch]', 'protocol=2', 'modrt=1', 'idle_map=kja_idle', 'idle_present=1']
    verdicts = []
    for i, row in enumerate(rows, 1):
        progress.check()
        m = row.get('module', '')
        if not re.fullmatch('[a-z0-9_]{1,16}', m):
            continue
        pins = [dict(target=row.get('package'), sha256=row.get('package_sha256')), *row.get('sources', [])]
        ready = (good_topology and verified.get('modules_qualified') == '1' and
                 row.get('status') == 'READY' and row.get('runtime_abi') == 2 and
                 row.get('frame') == [36, 0, 0, 0, 0] and bool(row.get('sources')) and
                 all(p['target'] in verified.checked and verified.checked[p['target']] == p['sha256'] for p in pins))
        status = 'READY' if ready else 'stale'
        reason = 'verified_unchanged' if ready else 'inputs_or_topology_unqualified'
        lines += ['[module.' + m + ']', 'status=' + status, 'reason=' + reason, 'map=kja_' + m,
                  'map_sha256=' + (row.get('map_sha256', '') if ready else ''),
                  'objects2_sha256=' + (row.get('objects2_sha256', '') if ready else ''),
                  'frame=36,0,0,0,0', 'legacy=0', 'profile=installed_beta',
                  'package=' + Path(row.get('package', '')).name, 'fingerprint=installed_whole_source_pins']
        verdicts.append(dict(module=m, status=status, reason=reason))
        progress.detail = f'{i}/{len(rows)} module verdicts reused or held under native control'
    status = home / 'modrt01_launch' / ('kja_modules_status_MODRT01_' + str(time.time_ns()) + '.ini')
    status.parent.mkdir(parents=True, exist_ok=True)
    with status.open('x', encoding='ascii', newline='\r\n') as f:
        f.write('\n'.join(lines) + '\n')
    ini = target(root, 'RUNTIME/ja/base/kja_modules.ini')
    cfg = home / 'base/kja_modules_launch.cfg'
    with cfg.open('x', encoding='utf-8') as f:
        f.write(f'set kja_modules_status "{status}"\nset kja_modules_ini "{ini}"\n')
    write_json(status.with_suffix('.json'), dict(modules=verdicts, source_topology_matches=good_topology))
    return ['+set', 'kja_modules_status', str(status), '+set', 'kja_modules_ini', str(ini)], verdicts


def prepare(root, cfg, session, verified, progress):
    home = no_links(session / 'ja_home')
    (home / 'base').mkdir(parents=True, exist_ok=False)
    compiler = target(root, COMPILER)
    keymap = contained(root, cfg.get('keymap', 'patches/kja_keymap.ini'))
    ini = contained(root, 'swkotor2.ini')
    # Compiler receives input filenames and emits stdout; no --output argument.
    # Never run the decoder frontend (which discovers developer/stock JA paths).
    try:
        result = subprocess.run([str(compiler), str(keymap), str(ini), 'binds'],
                                capture_output=True, timeout=10, creationflags=0x08000000)
    except subprocess.TimeoutExpired as e:
        raise Refused('Your controls compiler timed out. Start plain KOTOR II or Repair.') from e
    if result.returncode or len(result.stdout) > 1024 * 1024:
        raise Refused('Input bindings could not be compiled. Start plain KOTOR II or Repair.')
    binds = result.stdout.decode('ascii')
    with (home / 'base/kja_binds.cfg').open('x', encoding='ascii') as f:
        f.write(binds)
    try:
        module_cvars, verdicts = module_args(root, home, verified, progress)
    except Cancelled:
        raise
    except (Refused, OSError, ValueError, KeyError, TypeError) as e:
        progress.say('Modules: compatibility is uncertain; keeping native KOTOR control. ' + str(e))
        module_cvars = ['+set', 'kja_modules_status', 'none', '+set', 'kja_modules_ini',
                        str(Path(root) / '.kja/runtime/ja/base/kja_modules.ini')]
        verdicts = [dict(status='stale', reason='module_check_error', message=str(e))]
    args = [str(target(root, ENGINE)), '+set', 'fs_basepath', str(Path(root) / '.kja/runtime/ja'),
            '+set', 'fs_homepath', str(home), '+set', 'kja_enable', '1', '+set', 'kja_hidden', '1',
            '+set', 'logfile', '2', '+set', 'r_fullscreen', '0', '+set', 'r_mode', '-1',
            '+set', 'r_customwidth', '320', '+set', 'r_customheight', '240',
            '+set', 'r_swapInterval', '0', '+set', 'com_introPlayed', '1', '+set', 'kja_startup', '1',
            '+exec', 'kja.cfg', '+devmap', cfg['map'], '+exec', 'kja_binds.cfg', *module_cvars,
            '+set', 'kja_combat02_config', str(Path(root) / 'patch_config.toml')]
    if cfg.get('creature_ini'):
        args += ['+set', 'kja_cr02_ini', str(contained(root, cfg['creature_ini']))]
    return home, args, verdicts
