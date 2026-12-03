"""Player mod change scan. Only .kja/state is written; content changes require merge_apply.

Identity is a fast hint, not an integrity guarantee. Native runtime image/hook gates remain authoritative.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import stat
import time
import uuid

from installer.common_v1 import Refused, digest, no_links, read_json, target, write_json
from installer.lease_v1 import lease
from installer import transaction_v1 as tx
from installer.modscan_formats_v1 import FormatError, read_2da
from installer.modscan_rules_v1 import DEPENDENCIES, MENU_GUIS, build_contract, differences, gui_differences, merge_needed

MAX_TABLE = 64 * 1024 * 1024
HISTORY_CAP = 4 * 1024 * 1024
HISTORY_KEEP = 3
SNAPSHOT = 'modscan_snapshot_v1.json'
CATALOG = 'modscan_catalog_v1.json'
EXCLUDED = {'saves', 'cloudsaves', 'save', 'screenshots', 'swkotor2.ini', 'swkotor.ini',
            'keybindings.ini', 'keybinds.ini', 'steam_autocloud.vdf'}
ASSETS = {'.mdl', '.mdx', '.tga', '.tpc', '.dds', '.txi', '.wav', '.mp3', '.ogg', '.bik', '.lip'}


def _emit(progress, text):
    if progress:
        progress(text)


def _state(root, state_dir):
    root = no_links(root).resolve()
    state_dir = no_links(state_dir, writable=True).absolute()
    if state_dir != root / '.kja/state':
        raise Refused('Mod records must stay in this installation’s .kja/state folder')
    state_dir.mkdir(parents=True, exist_ok=True)
    return root, state_dir


def _read(path, reads):
    no_links(path)
    if path.stat().st_size > MAX_TABLE:
        raise FormatError('This file is too large for a quick content check')
    reads.append(str(path))
    return path.read_bytes()


def _relative_target(value):
    if value.startswith('GAME/'):
        return value[5:]
    if value.startswith('RUNTIME/'):
        return '.kja/runtime/' + value[8:]
    return None


def _catalog(root, state_dir, admission, reads, progress=None):
    """One full ledger read on install/build change; warm launches use the projection."""
    key = admission.get('receipt_sha256') if admission else None
    cache = state_dir / CATALOG
    if cache.exists():
        previous = read_json(cache, 64 * 1024 * 1024)
        if previous.get('receipt_sha256') == key:
            return previous
    rec = tx.current(root)
    owned, critical, contracts, issues = {}, {}, {}, []
    if rec and rec.get('status') == 'COMMITTED':
        for row in rec.get('files', []):
            rel = _relative_target(row['target'])
            if not rel:
                continue
            if any(x.casefold() in EXCLUDED for x in rel.split('/')):
                issues.append('Protected path was excluded from mod ownership: ' + rel)
                continue
            owned[rel.casefold()] = {'path': rel, 'sha256': row['sha256'], 'target': row['target']}
            if Path(rel).suffix.casefold() in ('.2da', '.tlk', '.jrl'):
                if rel.casefold() in rec.get('modscan_contracts', {}):
                    contracts[rel.casefold()] = rec['modscan_contracts'][rel.casefold()]
                    continue
                try:
                    _emit(progress, 'Reading compatibility baseline: ' + rel)
                    data = _read(target(root, row['target']), reads)
                    if hashlib.sha256(data).hexdigest() != row['sha256']:
                        raise FormatError('Installed shared file changed before its trusted baseline was made')
                    original = tx.original(root, row)
                    before = _read(original, reads) if original else None
                    contracts[rel.casefold()] = build_contract(Path(rel).name, data, before,
                        rec.get('modscan_requirements', {}).get(row['target']))
                except (OSError, ValueError, Refused) as e:
                    issues.append(rel + ': ' + str(e))
        for row in admission.get('critical', []):
            rel = _relative_target(row['target'])
            if rel:
                critical[rel.casefold()] = {'path': rel, 'sha256': row['sha256']}
    result = {'schema': 1, 'receipt_sha256': key, 'build': rec.get('build') if rec else None,
              'owned': owned, 'critical': critical, 'contracts': contracts, 'issues': issues,
              'exe_sha256': admission.get('exe_sha256') if admission else None,
              'coexistence': rec.get('modscan_coexistence', {}) if rec else {}}
    write_json(cache, result, replace=True)
    return result


def _windows_ids(directory):
    """Batch NTFS file IDs: one directory handle, no content opens. stdlib ctypes only.

    DirEntry.stat on Windows omits file IDs; os.stat per file costs seconds for 40k files.
    FILE_ID_BOTH_DIR_INFO supplies IDs without losing os.scandir traversal.
    """
    import ctypes
    from ctypes import wintypes as w
    k = ctypes.WinDLL('kernel32', use_last_error=True)
    k.CreateFileW.argtypes = [w.LPCWSTR, w.DWORD, w.DWORD, w.LPVOID, w.DWORD, w.DWORD, w.HANDLE]
    k.CreateFileW.restype = w.HANDLE
    k.GetFileInformationByHandleEx.argtypes = [w.HANDLE, ctypes.c_int, w.LPVOID, w.DWORD]
    k.GetFileInformationByHandleEx.restype = w.BOOL
    k.CloseHandle.argtypes = [w.HANDLE]
    handle = k.CreateFileW(str(directory), 1, 7, None, 3, 0x02200000, None)
    if handle == w.HANDLE(-1).value:
        raise ctypes.WinError(ctypes.get_last_error())
    buffer = ctypes.create_string_buffer(65536)
    result = {}
    try:
        while k.GetFileInformationByHandleEx(handle, 10, buffer, len(buffer)):
            offset = 0
            while True:
                nxt = ctypes.c_uint32.from_buffer(buffer, offset).value
                length = ctypes.c_uint32.from_buffer(buffer, offset + 60).value
                file_id = ctypes.c_uint64.from_buffer(buffer, offset + 96).value
                name = ctypes.wstring_at(ctypes.addressof(buffer) + offset + 104, length // 2)
                result[name] = file_id
                if not nxt:
                    break
                offset += nxt
        error = ctypes.get_last_error()
        if error != 18:
            raise ctypes.WinError(error)
    finally:
        k.CloseHandle(handle)
    return result


def inventory(root, progress=None):
    files, errors, incomplete = {}, [], set()
    todo = [(root, '')]
    count = 0
    while todo:
        directory, prefix = todo.pop()
        try:
            ids = _windows_ids(directory) if os.name == 'nt' else None
            with os.scandir(directory) as entries:
                for entry in entries:
                    low = entry.name.casefold()
                    if low in EXCLUDED:
                        continue
                    rel = prefix + entry.name
                    st = entry.stat(follow_symlinks=False)
                    if entry.is_symlink() or getattr(st, 'st_file_attributes', 0) & 0x400:
                        errors.append(rel + ': linked path was skipped')
                        incomplete.add(rel.casefold())
                        continue
                    if stat.S_ISDIR(st.st_mode):
                        allow = (not prefix and (low in ('override', 'modules', 'lips', 'movies', 'sounds', 'sound', 'music', 'patches', '.kja') or low.startswith('stream')))
                        allow |= bool(prefix) and (prefix.casefold() != '.kja/' or low == 'runtime')
                        # Installer logs/backup folders are grouping evidence, never scanned as resources.
                        if low in ('backup', 'backups', 'tslpatchdata', 'holopatcher'):
                            files[(rel + '/').casefold()] = [0, st.st_mtime_ns, 0, 'trace']
                            continue
                        if allow:
                            todo.append((Path(entry.path), rel + '/'))
                        continue
                    if prefix.casefold() == '.kja/' or not stat.S_ISREG(st.st_mode):
                        continue
                    fid = ids.get(entry.name) if ids is not None else st.st_ino
                    if fid is None:
                        raise OSError('Directory changed while its identities were read')
                    files[rel.casefold()] = [st.st_size, st.st_mtime_ns, fid, rel]
                    count += 1
                    if count % 4000 == 0:
                        _emit(progress, 'Checking installed mods: ' + str(count) + ' files…')
        except OSError as e:
            incomplete.add(prefix.casefold())
            errors.append((prefix or '.') + ': ' + str(e))
    return files, errors, incomplete


def _finding(cls, severity, path, reason, action):
    return {'class': cls, 'severity': severity, 'path': path, 'mod': None, 'reason': reason, 'action': action}


def _judge(root, rel, change, cat, reads):
    key, suffix = rel.casefold(), Path(rel).suffix.casefold()
    owned = cat['owned'].get(key)
    critical = cat['critical'].get(key)
    if critical:
        try:
            ok = (change != 'GONE' and no_links(root / rel).stat().st_size <= MAX_TABLE and
                  digest(root / rel) == critical['sha256'])
        except (OSError, Refused):
            ok = False
        reads.append(rel)
        if ok:
            return []
        return [_finding('RUNTIME', 'REPAIR_NEEDED', rel,
            'A file Jedi Academy mode needs is missing or changed.', 'Repair Kotor Academy, or start plain KOTOR II.')]
    if key == 'swkotor2.exe' or ('/' not in rel and suffix in ('.dll', '.asi')):
        return [_finding('INJECTORS', 'NOTICE', rel,
            ('The game image changed. Jedi Academy mode checks this image before using hooks.' if key == 'swkotor2.exe' else
             'Loader and renderer compatibility is ' + cat.get('coexistence', {}).get(key, 'unknown') + '.'),
            'Keep this mod. Use plain KOTOR II if Jedi Academy mode cannot start.')]
    if suffix in ('.2da', '.tlk', '.jrl') and owned:
        contract = cat['contracts'].get(key)
        if change == 'GONE':
            return [_finding('SHARED TABLE EXTENDED', 'CONFLICT', rel, 'A shared file Kotor Academy uses was removed.', 'Review a merge or Repair this file.')]
        if not contract:
            return [_finding('SHARED TABLE EXTENDED', 'NOTICE', rel, 'The trusted compatibility baseline is unavailable.', 'Keep this file; review it in Mods before changing it.')]
        try:
            data = _read(root / rel, reads)
            diffs = differences(contract, data)
            if diffs:
                result = [_finding('SHARED TABLE EXTENDED', 'CONFLICT', rel,
                    'Kotor Academy needs ' + '; '.join(diffs) + '.', 'Preview a merge of only the needed cells; your file is backed up before applying.')]
                if suffix in ('.2da', '.tlk'):
                    result.append(_finding('SAVE RISK', 'NOTICE', rel,
                        'Changed or moved rows or strings can change existing saved characters, items or dialogue.',
                        'Keep your saves. Review this conflict before continuing an existing playthrough.'))
                return result
            return [_finding('SHARED TABLE EXTENDED', 'COMPATIBLE', rel,
                'The rows, columns and strings Kotor Academy checks are still present. Added content is kept.', 'Keep this mod.')]
        except (OSError, ValueError, Refused) as e:
            return [_finding('UNKNOWN', 'NOTICE', rel, 'Could not check this file: ' + str(e), 'Keep it and review this path in Mods.')]
    if suffix == '.mod' and owned:
        area = Path(rel).stem
        return [_finding('MODULE REPLACED', 'CONFLICT', rel, 'The ' + area + ' area was ' + ('removed' if change == 'GONE' else 'replaced') + '. Other areas can still run.',
                         'Keep the mod, or choose Repair for this area.'),
                _finding('SAVE RISK', 'NOTICE', rel, 'An existing save in ' + area + ' may need the previous area files.', 'Keep your saves and the previous area version.')]
    if suffix in ASSETS and owned:
        return [_finding('ASSET REPLACED', 'NOTICE', rel,
            'This mod’s version will be shown or played.' if change != 'GONE' else 'This Kotor Academy asset was removed.', 'Keep the mod, or choose Repair for this asset.')]
    if suffix == '.2da' and Path(rel).name.casefold() in DEPENDENCIES and change != 'GONE':
        try:
            data = _read(root / rel, reads)
            table = read_2da(data)
            dep = DEPENDENCIES[Path(rel).name.casefold()]
            if Path(rel).name.casefold() == 'camerastyle.2da' and (not data.startswith(b'2DA V2.b\n') or
                    len(data) > 65536 or not 0 < len(table.rows) <= 64 or len(table.columns) > 64):
                return [_finding('NEW TABLE / SCRIPT / GUI', 'NOTICE', rel,
                    'The camera reader cannot use this format or size; embedded camera styles will be used.',
                    'Keep the mod, or use a binary camera table within the supported size.')]
            missing = [c for c in dep.get('columns', []) if c.casefold() not in {x.casefold() for x in table.columns}]
            if missing:
                return [_finding('NEW TABLE / SCRIPT / GUI', 'NOTICE', rel,
                    'A runtime table lacks columns: ' + ', '.join(missing) + '.',
                    'Review this table. ' + ('Kotor Academy can use ' + dep['fallback'] + '.' if dep.get('fallback') else 'Compatibility needs a content review.'))]
            return [_finding('NEW TABLE / SCRIPT / GUI', 'NOTICE', rel,
                'Known runtime columns are present. Values and other mod interactions have not all been checked.', 'Keep the mod; review any changed feature in game.')]
        except (OSError, ValueError, Refused) as e:
            return [_finding('UNKNOWN', 'NOTICE', rel, 'Could not check this file: ' + str(e), 'Keep it and review this path in Mods.')]
    if suffix == '.gui' and Path(rel).name.casefold() in MENU_GUIS and change != 'GONE':
        try:
            missing = gui_differences(Path(rel).name.casefold(), _read(root / rel, reads))
            return [_finding('NEW TABLE / SCRIPT / GUI', 'NOTICE', rel,
                ('Kotor Academy menu controls are missing or changed: ' + ', '.join(missing[:6]) + '.' if missing else
                 'The expected menu controls are present; other visual changes have not been checked.'),
                'Keep the mod. Review the main menu before starting a playthrough.')]
        except (OSError, ValueError, Refused) as e:
            return [_finding('UNKNOWN', 'NOTICE', rel, 'Could not check this file: ' + str(e), 'Keep it and review this path in Mods.')]
    return [_finding('UNKNOWN', 'NOTICE', rel, 'Compatibility has not been checked for this change.', 'Keep this mod. Review this file if a feature stops working.')]


def _group(changes, snapshot):
    """Folder/time batches are labelled as batches, never invented mod titles."""
    groups, mapping = [], {}
    changed_keys = {c[0] for c in changes}
    traces = [(v[3], v[1]) for k, v in snapshot.items() if k in changed_keys and v[3] != 'trace' and
              Path(k).name in ('installlog.rtf', 'installlog.txt', 'changes.ini', 'holopatcher.log')]
    for key, kind, rel, ident in sorted(changes, key=lambda c: (str(Path(c[2]).parent).casefold(), c[3][1])):
        parent = str(Path(rel).parent).replace('\\', '/')
        stamp = ident[1]
        evidence = [p for p, ts in traces if abs(ts - stamp) <= 120 * 10**9 and
                    str(Path(p).parent).replace('\\', '/').casefold() in ('.', parent.casefold())]
        match = next((g for g in reversed(groups) if abs(g['last_ns'] - stamp) <= 120 * 10**9 and
                      ((evidence and g['evidence'] == evidence) or (not evidence and not g['evidence'] and
                        g['folder'].casefold() == parent.casefold()))), None)
        if match is None:
            match = {'id': uuid.uuid4().hex, 'name': 'Files in ' + parent, 'folder': parent, 'paths': [],
                     'last_ns': stamp, 'evidence': [], 'grouping': 'same-folder modification-time window; not a proven mod identity'}
            groups.append(match)
        match['paths'].append(rel)
        match['last_ns'] = stamp
        match['evidence'] = evidence
        if match['evidence']:
            match['name'] = 'Install batch (' + match['evidence'][0] + ')'
        mapping[key] = match['id']
    return groups, mapping


def _status(findings):
    severities = {f['severity'] for f in findings}
    return ('REPAIR_NEEDED' if 'REPAIR_NEEDED' in severities else 'REPAIR_SUGGESTED' if 'CONFLICT' in severities
            else 'NOTICE' if 'NOTICE' in severities else 'CLEAN')


def _history(state_dir, report, choice):
    path = no_links(state_dir / 'launch_history.jsonl', writable=True)
    row = {k: report[k] for k in ('id', 'time', 'build', 'counts', 'mods_found', 'status', 'seconds')}
    row['choice'] = choice
    row['verdicts'] = report['findings']
    data = (json.dumps(row, ensure_ascii=True, separators=(',', ':')) + '\n').encode('utf8')
    if len(data) > HISTORY_CAP:
        # The full verdicts remain in the snapshot's durable mod memory.
        row['verdicts'] = [{'mod': g['id'], 'paths': len(g['paths'])} for g in report['mods']]
        row['details'] = 'See mod memory in ' + SNAPSHOT
        data = (json.dumps(row, separators=(',', ':')) + '\n').encode('utf8')
    if path.exists() and path.stat().st_size + len(data) > HISTORY_CAP:
        for i in range(HISTORY_KEEP, 0, -1):
            src = state_dir / ('launch_history.jsonl' + ('.' + str(i - 1) if i > 1 else ''))
            dst = state_dir / ('launch_history.jsonl.' + str(i))
            no_links(src, writable=True)
            no_links(dst, writable=True)
            if src.exists():
                os.replace(src, dst)
    with path.open('ab') as stream:
        stream.write(data)
        stream.flush()
        os.fsync(stream.fileno())


def record_start(root, report, choice):
    with lease(root):
        _, state_dir = _state(root, Path(root) / '.kja/state')
        _history(state_dir, report, choice)


def scan(root, state_dir, *, progress=None, record=True, choice='reviewed', baseline=False):
    """Return status, summary, new findings and durable unresolved findings. No content writes."""
    started = time.perf_counter()
    root = no_links(root).resolve()
    with lease(root):
        root, state_dir = _state(root, state_dir)
        tx.no_update(root)
        reads = []
        _emit(progress, 'Checking installed mods…')
        admission = tx.admission_record(root)
        cat = _catalog(root, state_dir, admission, reads, progress)
        oldpath = state_dir / SNAPSHOT
        old = read_json(oldpath, 128 * 1024 * 1024) if oldpath.exists() else None
        now, errors, incomplete = inventory(root, progress)
        first = old is None
        prior = old.get('files', {}) if old else {}
        # A failed listing cannot turn every unreadable child into a false removal.
        for key, value in prior.items():
            if any(key.startswith(prefix) for prefix in incomplete) and key not in now:
                now[key] = value
        changes = []
        if not first and not baseline:
            for key, ident in now.items():
                if ident[3] == 'trace':
                    continue
                if key not in prior:
                    changes.append((key, 'NEW', ident[3], ident))
                elif ident[:3] != prior[key][:3]:
                    changes.append((key, 'CHANGED', ident[3], ident))
            for key, ident in prior.items():
                if key not in now and ident[3] != 'trace':
                    changes.append((key, 'GONE', ident[3], ident))
        groups, mapping = _group(changes, now)
        findings = []
        memory = old.get('mods', []) if old else []
        active = old.get('active', {}) if old else {}
        for key, kind, rel, ident in changes:
            _emit(progress, 'Checking changed file: ' + rel)
            found = _judge(root, rel, kind, cat, reads)
            for f in found:
                f['mod'] = mapping[key]
                f['change'] = kind
            findings.extend(found)
            active[key] = found
        # Baseline does not report mods. Missing critical files must still surface at the next start.
        if first or baseline:
            if baseline:
                active = {}
            for key, row in cat['critical'].items():
                if key not in now:
                    active[key] = _judge(root, row['path'], 'GONE', cat, reads)
        for g in groups:
            g['findings'] = [f for f in findings if f['mod'] == g['id']]
            g['accepted'] = False
            g['found_at'] = time.time()
            memory.append(g)
        unresolved = [f for batch in active.values() for f in batch if f['severity'] in ('CONFLICT', 'REPAIR_NEEDED')]
        diagnostics = [_finding('UNKNOWN', 'NOTICE', '.', e, 'Keep your files. Check Mods again when this path is readable.') for e in errors]
        diagnostics += [_finding('UNKNOWN', 'NOTICE', '.kja', s, 'Keep your files. Rebuild the trusted baseline through setup.') for s in cat['issues']]
        count = {kind.lower(): sum(c[1] == kind for c in changes) for kind in ('NEW', 'CHANGED', 'GONE')}
        overall = _status(findings + unresolved + diagnostics)
        summary = ('Mod baseline recorded.' if first or baseline else 'No new mod changes.' if not changes
                   else str(len(groups)) + ' new or changed file batch' + ('es' if len(groups) != 1 else '') + ' found. Open Mods for details.')
        result = {'id': uuid.uuid4().hex, 'time': time.time(), 'build': cat['build'], 'status': overall,
                  'summary': summary, 'findings': findings + diagnostics, 'unresolved': unresolved,
                  'counts': count, 'mods_found': len(groups), 'mods': groups, 'baseline': first or baseline,
                  'files_checked': len(now), 'content_reads': len(reads), 'seconds': 0,
                  'recorded': True, 'decision_required': overall == 'REPAIR_NEEDED'}
        snapshot = {'schema': 1, 'receipt_sha256': cat['receipt_sha256'], 'files': now, 'mods': memory,
                    'active': active, 'last_scan': result['id']}
        # A single atomic snapshot commits identities and verdict memory together.
        _emit(progress, 'Saving the mod record…')
        write_json(oldpath, snapshot, replace=True)
        result['seconds'] = round(time.perf_counter() - started, 6)
        if record:
            _history(state_dir, result, choice)
        result['seconds'] = round(time.perf_counter() - started, 6)
        _emit(progress, result['summary'])
        return result


def mods(root):
    """Scan new changes and return previously remembered batches as well."""
    report = scan(root, Path(root) / '.kja/state', record=False)
    snapshot = read_json(Path(root) / '.kja/state' / SNAPSHOT, 128 * 1024 * 1024)
    report['remembered_mods'] = snapshot['mods']
    return report


def accept(root, mod_id, choice='keep'):
    with lease(root):
        _, state_dir = _state(root, Path(root) / '.kja/state')
        data = read_json(state_dir / SNAPSHOT, 128 * 1024 * 1024)
        matches = [m for m in data['mods'] if m['id'] == mod_id]
        if len(matches) != 1:
            raise Refused('Choose a mod from this installation’s Mods list')
        matches[0].update(accepted=True, choice=choice, accepted_at=time.time())
        write_json(state_dir / SNAPSHOT, data, replace=True)
        return {'status': 'RECORDED', 'mod': mod_id, 'choice': choice}


def merge_preview(root, relative):
    with lease(root):
        root, state_dir = _state(root, Path(root) / '.kja/state')
        cat = read_json(state_dir / CATALOG, 64 * 1024 * 1024)
        row = cat['owned'].get(relative.casefold())
        if not row or relative.casefold() not in cat['contracts']:
            raise Refused('Choose a shared file with a trusted baseline from Mods')
        dst = target(root, row['target'])
        before = _read(dst, [])
        after = merge_needed(cat['contracts'][relative.casefold()], before)
        return {'status': 'MERGE_PREVIEW', 'path': row['path'], 'target': row['target'],
                'before_sha256': hashlib.sha256(before).hexdigest(), 'after_sha256': hashlib.sha256(after).hexdigest(),
                'bytes': len(after), 'contract_sha256': hashlib.sha256(json.dumps(cat['contracts'][relative.casefold()], sort_keys=True).encode()).hexdigest(),
                'warning': 'Only needed cells will be restored. Existing saves can depend on these row numbers.'}


def merge_apply(root, relative, expected_before, expected_after, *, confirmed=False):
    """Explicit player action only; uses the original metadata-preserving transaction engine."""
    if not confirmed:
        raise Refused('Preview the merge and explicitly choose Apply first')
    from installer import profile_v1
    with lease(root):
        profile_v1.require_games_closed()
        root, state_dir = _state(root, Path(root) / '.kja/state')
        tx.no_update(root)
        preview = merge_preview(root, relative)
        if preview['before_sha256'] != expected_before or preview['after_sha256'] != expected_after:
            raise Refused('The file or merge changed. Review a fresh merge preview.')
        rec = tx.current(root)
        tx.check_image(root, rec['exe_sha256'])
        cat = read_json(state_dir / CATALOG, 64 * 1024 * 1024)
        # Refuse stale contracts after an update, before preparing any replacement.
        if cat['receipt_sha256'] != tx.admission_record(root)['receipt_sha256']:
            raise Refused('Kotor Academy was updated. Scan Mods and preview this merge again.')
        dst = target(root, preview['target'])
        merged = merge_needed(cat['contracts'][relative.casefold()], _read(dst, []))
        stage = state_dir / ('merge-' + uuid.uuid4().hex + '.bin')
        tx.copy_checked(dst, stage, expected_before)
        with stage.open('r+b') as stream:
            stream.write(merged)
            stream.truncate()
            stream.flush()
            os.fsync(stream.fileno())
        from installer import metadata_v1
        metadata_v1.preserve(dst, stage)
        old = next(r for r in rec['files'] if r['target'] == preview['target'])
        change = {**old, 'before_sha256': expected_before, 'sha256': expected_after,
                  'source': str(stage), 'needs_original': False}
        tx._space(root, [change])
        profile_v1.require_games_closed()
        # _transact backs up the exact player's file before its first replacement.
        # Keep every unaffected ownership row; the engine extension is confined to this explicit merge.
        spec = {'profile': rec['profile'], 'critical': rec['critical'], 'launch': rec.get('launch', {}),
                'release_manifest_sha256': rec['manifest_sha256'], 'release_index_sha256': rec.get('release_index_sha256'),
                'modscan_requirements': rec.get('modscan_requirements', {}),
                'modscan_contracts': cat['contracts'], 'modscan_coexistence': cat['coexistence'],
                'owned_shortcuts': rec.get('shortcuts', [])}
        retained = [r for r in rec['files'] if r['target'] != preview['target']]
        result = tx._transact(root, [change], build=rec['build'], status='COMMITTED', previous=rec,
                              spec=spec, checkpoint=None, retained_files=retained)
        return {'status': 'MERGED', 'path': relative, 'transaction': result['transaction'],
                'backup': '.kja/transactions/' + result['transaction'] + '/backups/0'}


def main(argv=None):
    parser = argparse.ArgumentParser(description='Show installed mod changes without changing game content.')
    parser.add_argument('command', choices=['mods'])
    parser.add_argument('--game', type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        result = mods(args.game)
        print(json.dumps(result, indent=2))
        return 0
    except (Refused, OSError, ValueError) as e:
        print('Could not record mod changes: ' + str(e))
        return 2


if __name__ == '__main__':
    raise SystemExit(main())
