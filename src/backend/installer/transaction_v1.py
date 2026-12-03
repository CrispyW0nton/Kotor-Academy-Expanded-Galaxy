"""Recoverable same-volume install/update/uninstall, ported from BETAREL01.

Production CLI admission belongs to release_v1 and profile_v1. This engine is also
exercised on synthetic data. Original backup chains are never garbage-collected.
"""
import os
from pathlib import Path
import re
import shutil
import uuid

from installer.common_v1 import (Refused, contained, digest, durable_replace, hash_value,
                                 no_links, object_digest, read_json, state, target, write_json)
from installer.lease_v1 import lease
from installer import metadata_v1

MARGIN = 32 * 1024 * 1024


def control(root):
    return no_links(Path(root) / '.kja')


def current(root):
    c = control(root)
    if not (c / 'current.json').exists():
        return None
    ptr = read_json(c / 'current.json', 8192)
    receipt = contained(c, ptr['receipt'])
    if not ptr['receipt'].startswith('transactions/') or digest(receipt) != ptr['sha256']:
        raise Refused('Committed receipt changed; retain backups and investigate')
    rec = read_json(receipt)
    if rec.get('root') != str(Path(root).resolve()):
        raise Refused('Receipt belongs to a different installation path')
    return rec


def no_update(root):
    if os.path.lexists(control(root) / 'update.json'):
        raise Refused('Incomplete/stale update marker exists. Run Recover; never delete the marker by hand.')


def admission_record(root):
    """Bounded commit projection: launch never reads/hashes the full file ledger."""
    c = control(root)
    if not (c / 'current.json').exists():
        return None
    ptr = read_json(c / 'current.json', 8192)
    name = ptr.get('admission', '')
    if (not re.fullmatch(r'transactions/[0-9a-f]{32}/admission.json', name) or
            ptr.get('receipt') != name.replace('admission.json', 'receipt.json')):
        raise Refused('No compact admission record; update this installation with the current setup')
    path = contained(c, name)
    if path.stat().st_size > 64 * 1024 or digest(path) != ptr.get('admission_sha256'):
        raise Refused('Compact admission record changed or exceeds its budget')
    rec = read_json(path, 64 * 1024)
    if (rec.get('root') != str(Path(root).resolve()) or rec.get('transaction') != name.split('/')[1] or
            rec.get('receipt_sha256') != ptr.get('sha256')):
        raise Refused('Compact admission root/transaction/receipt mismatch')
    return rec


def check_image(root, expected):
    hash_value(expected)
    if state(Path(root) / 'swkotor2.exe') != expected:
        raise Refused('Unsupported swkotor2.exe image. This build requires the exact qualified Steam image; do not replace your EXE.')


def destination(root, row):
    path = target(root, row['target'])
    if row['target'].split('/')[0] in ('DESKTOP', 'STARTMENU') and row.get('shortcut_path') != str(path):
        raise Refused('Owned shortcut destination changed; preserve existing links and receipts')
    return path


def verify_rows(root, rows):
    errors = []
    for r in rows:
        path = destination(root, r)
        if state(path) != r['sha256'] or ('installed_metadata' in r and metadata_v1.capture(path) != r['installed_metadata']):
            errors.append(r['target'])
    if errors:
        raise Refused('Installed files changed: ' + ', '.join(errors[:12]))


def original(root, row):
    if row['original_sha256'] == 'absent':
        return None
    p = contained(control(root), row['original_backup'])
    if not row['original_backup'].startswith('transactions/') or state(p) != row['original_sha256']:
        raise Refused('Original backup changed: ' + row['target'])
    if metadata_v1.capture(p) != row['original_signature']:
        raise Refused('Original backup metadata/streams changed: ' + row['target'])
    return p


def copy_checked(source, destination, expected):
    no_links(source)
    no_links(destination, writable=True)
    if destination.exists():
        raise Refused('Staging/backup file unexpectedly exists')
    # CopyFileW preserves named streams. Explicitly preserve and verify owner,
    # group, DACL, creation/write times and attributes before any replacement.
    if os.name == 'nt':
        import ctypes
        copy = ctypes.WinDLL('kernel32', use_last_error=True).CopyFileW
        copy.argtypes = [ctypes.c_wchar_p, ctypes.c_wchar_p, ctypes.c_int]
        copy.restype = ctypes.c_int
        if not copy(str(source), str(destination), True):
            raise ctypes.WinError(ctypes.get_last_error())
        shutil.copystat(source, destination)
    else:
        shutil.copy2(source, destination)
    with destination.open('r+b') as stream:
        os.fsync(stream.fileno())
    metadata_v1.preserve(source, destination)
    if digest(destination) != expected:
        raise Refused('Copy verification failed')
    if metadata_v1.capture(source) != metadata_v1.capture(destination):
        raise Refused('Backup/staging metadata verification failed')


def metadata(path):
    st = path.stat()
    return {'size': st.st_size, 'mtime_ns': st.st_mtime_ns, 'atime_ns': st.st_atime_ns,
            'mode': st.st_mode, 'file_id': st.st_ino, 'device': st.st_dev,
            'attributes': getattr(st, 'st_file_attributes', None)}


def _checkpoint(callback, event):
    if callback:
        callback(event)


def _transact(root, changes, *, build, status, previous, spec, checkpoint, verify_candidate=None, kept_rows=()):
    c = control(root)
    txn = uuid.uuid4().hex
    t = c / 'transactions' / txn
    for i, row in enumerate(changes):
        dst = destination(root, row)
        row['before_metadata'] = metadata_v1.capture(dst)
        row['installed_metadata'] = (row['before_metadata'] if row.get('unchanged') else
                                     metadata_v1.capture(row['source']) if row['source'] else None)
        # A game on I: and shell folders on C: still require an atomic rename on
        # each destination volume. External link stages are unique and journaled.
        row['stage_path'] = str(dst.parent / f'.KotorAcademy-{txn}-{i}.tmp' if row.get('shortcut_path') else t / 'stage' / str(i))
        if row.pop('needs_original', False):
            row['original_backup'] = f'transactions/{txn}/backups/{i}'
    marker = {'schema': 1, 'transaction': txn, 'phase': 'PREPARING', 'action': status,
              'exe_sha256': spec['profile']['exe_sha256']}
    if spec.get('delta_trial') or spec.get('delta_rollback'):
        marker['delta_recovery'] = True
    c.mkdir(exist_ok=True)
    write_json(c / 'update.json', marker, replace=True)
    _checkpoint(checkpoint, 'marker')
    t.mkdir(parents=True)
    (t / 'backups').mkdir()
    (t / 'stage').mkdir()
    plan = {'schema': 1, 'transaction': txn, 'root': str(root), 'files': changes,
            'previous_pointer': read_json(c / 'current.json') if (c / 'current.json').exists() else None}
    write_json(t / 'plan.json', plan)
    _checkpoint(checkpoint, 'plan')
    for i, row in enumerate(changes):
        dst = destination(root, row)
        if state(dst) != row['before_sha256'] or metadata_v1.capture(dst) != row['before_metadata']:
            raise Refused('Preimage changed during preparation: ' + row['target'])
        if row.get('unchanged'):
            continue
        if row['before_sha256'] != 'absent':
            copy_checked(dst, t / 'backups' / str(i), row['before_sha256'])
        if row['sha256'] != 'absent':
            stage = no_links(row['stage_path'], writable=True)
            stage.parent.mkdir(parents=True, exist_ok=True)
            copy_checked(Path(row['source']), stage, row['sha256'])
    marker.update(phase='COMMITTING', plan_sha256=digest(t / 'plan.json'))
    write_json(c / 'update.json', marker, replace=True)
    _checkpoint(checkpoint, 'prepared')
    for i, row in enumerate(changes):
        dst = destination(root, row)
        if state(dst) != row['before_sha256'] or metadata_v1.capture(dst) != row['before_metadata']:
            raise Refused('Preimage changed at replacement: ' + row['target'])
        if row.get('unchanged'):
            continue
        dst.parent.mkdir(parents=True, exist_ok=True)
        write_json(t / f'intent-{i:05d}.json', {'target': row['target'], 'before': row['before_sha256'],
                                              'after': row['sha256']})
        _checkpoint(checkpoint, f'intent:{i}')
        if row['sha256'] == 'absent':
            if dst.exists():
                dst.unlink()
        else:
            durable_replace(Path(row['stage_path']), dst)
        if state(dst) != row['sha256']:
            raise Refused('Post-write verification failed: ' + row['target'])
        _checkpoint(checkpoint, f'replace:{i}')
    verify_rows(root, changes)
    files = []
    if status == 'COMMITTED':
        if kept_rows:
            verify_rows(root, kept_rows)
            files.extend(kept_rows)
        for row in changes:
            if row.get('retired'):
                continue
            files.append({k: v for k, v in row.items() if k not in ('source', 'retired')})
    receipt = {'schema': 1, 'status': status, 'transaction': txn, 'root': str(root), 'build': build,
               'exe_sha256': spec['profile']['exe_sha256'],
               'manifest_sha256': spec.get('release_manifest_sha256', object_digest(spec)),
               'release_index_sha256': spec.get('release_index_sha256'),
               'profile': spec['profile'], 'critical': spec.get('critical', []),
               'launch': spec.get('launch', {'qualified': False}), 'files': files,
               'shortcuts': spec.get('owned_shortcuts', []),
               'previous_transaction': previous['transaction'] if previous else None}
    if verify_candidate is not None:
        receipt.update(plan_sha256=marker['plan_sha256'], public_version=spec.get('public_version'),
                       update_kind=spec.get('update_kind', 'apply'))
    elif status == 'COMMITTED' and spec.get('public_version'):
        receipt['public_version'] = spec['public_version']
    if spec.get('delta_trial'):
        receipt['delta_trial'] = True
    write_json(t / 'receipt.json', receipt)
    _checkpoint(checkpoint, 'receipt')
    admission = {k: receipt[k] for k in ('schema', 'status', 'transaction', 'root', 'build',
                                        'exe_sha256', 'manifest_sha256', 'release_index_sha256', 'critical')}
    admission['receipt_sha256'] = digest(t / 'receipt.json')
    if 'public_version' in receipt:
        admission['public_version'] = receipt['public_version']
    if 'update_kind' in receipt:
        admission['update_kind'] = receipt['update_kind']
    if receipt.get('delta_trial'):
        admission['delta_trial'] = True
    write_json(t / 'admission.json', admission)
    if verify_candidate is not None:
        verify_candidate(receipt, admission)
    write_json(c / 'current.json', {'receipt': f'transactions/{txn}/receipt.json',
                                   'sha256': digest(t / 'receipt.json'),
                                   'admission': f'transactions/{txn}/admission.json',
                                   'admission_sha256': digest(t / 'admission.json')}, replace=True)
    _checkpoint(checkpoint, 'published')
    (c / 'update.json').unlink()
    return receipt


def _space(root, changes):
    needed = MARGIN
    for row in changes:
        if row.get('unchanged'):
            continue
        dst = destination(root, row)
        needed += dst.stat().st_size if dst.is_file() else 0
        needed += Path(row['source']).stat().st_size if row['source'] else 0
        if os.name == 'nt':
            for path in (dst, Path(row['source']) if row['source'] else None):
                if path is not None and path.is_file():
                    needed += sum(x['bytes'] for x in metadata_v1.streams(path).values())
    if shutil.disk_usage(root)[2] < needed:
        raise Refused(f'Insufficient game-volume space: need {needed} bytes including backups/staging/margin')
    return needed


def install(root, store, spec, *, update=False, checkpoint=None, verify_candidate=None, object_sources=None):
    root = no_links(root).resolve()
    store = no_links(store).resolve()
    with lease(root):
        no_update(root)
        check_image(root, spec['profile']['exe_sha256'])
        previous = current(root)
        active = previous and previous['status'] == 'COMMITTED'
        if bool(active) != update:
            raise Refused('Use Update for an installed build, or Install for an uninstalled profile')
        prev = {r['target'].casefold(): r for r in previous['files']} if active else {}
        if active:
            verify_rows(root, previous['files'])
        rows, names = [], set()
        protect_running = spec.get('update_kind') == 'apply' and verify_candidate is not None
        for r in spec['files']:
            dst = destination(root, r)
            key = r['target'].casefold()
            if key in names:
                raise Refused('Case-insensitive destination collision')
            names.add(key)
            hash_value(r['sha256'])
            source = (object_sources or {}).get(r['sha256'])
            if source is None:
                source = contained(store, r['sha256'])
            else:
                source = no_links(source)
            if not isinstance(r['bytes'], int) or r['bytes'] < 0 or state(source) != r['sha256'] or source.stat().st_size != r['bytes']:
                raise Refused('Corrupt/missing payload object: ' + r['target'])
            before = state(dst)
            if dst.exists() and getattr(dst.stat(), 'st_file_attributes', 0) & (0x1 | 0x4 | 0x1000 | 0x4000):
                raise Refused('Read-only/system/offline/encrypted target is unsupported: ' + r['target'])
            if before != r['before_sha256']:
                raise Refused('Unsupported mod/preimage state: ' + r['target'])
            old = prev.get(key)
            if r['target'].split('/')[0] in ('DESKTOP', 'STARTMENU') and before != 'absent' and not old:
                raise Refused('An unowned shortcut cannot be replaced')
            if old and (old['target'] != r['target'] or before != old['sha256']):
                raise Refused('Update predecessor/case mismatch')
            stable = key.startswith(('runtime/setup/', 'runtime/launcher/'))
            if protect_running and stable and (not old or before != r['sha256']):
                raise Refused('The stable setup and launcher payload requires a new installer: ' + r['target'])
            rows.append({**r, 'source': str(source),
                         'unchanged': bool(protect_running and old and before == r['sha256']), 'original_sha256': old['original_sha256'] if old else before,
                         'original_backup': old['original_backup'] if old else None,
                         'original_signature': old['original_signature'] if old else metadata_v1.capture(dst),
                         'original_metadata': old.get('original_metadata') if old else (metadata(dst) if dst.exists() else None),
                         'needs_original': old is None and before != 'absent'})
        retired = spec.get('retirements', [])
        if len(set(x.casefold() for x in retired)) != len(retired):
            raise Refused('Duplicate retirement')
        removed = set(prev) - names
        if removed != {x.casefold() for x in retired}:
            raise Refused('Removed outputs need an exact explicit retirement list')
        for name in retired:
            old = prev[name.casefold()]
            if protect_running and name.casefold().startswith(('runtime/setup/', 'runtime/launcher/')):
                raise Refused('The stable setup and launcher payload cannot be retired by an update')
            src = original(root, old)
            rows.append({'target': old['target'], 'shortcut_path': old.get('shortcut_path'), 'sha256': old['original_sha256'], 'before_sha256': old['sha256'],
                         'source': str(src) if src else None, 'retired': True})
        _space(root, rows)
        return _transact(root, rows, build=spec['build'], status='COMMITTED', previous=previous,
                         spec=spec, checkpoint=checkpoint, verify_candidate=verify_candidate)


def verify(root):
    root = no_links(root).resolve()
    with lease(root):
        no_update(root)
        rec = current(root)
        if not rec or rec['status'] != 'COMMITTED':
            raise Refused('No committed install')
        check_image(root, rec['exe_sha256'])
        verify_rows(root, rec['files'])
        for row in rec['files']:
            original(root, row)
        return {'status': 'VERIFIED', 'build': rec['build'], 'files_checked': len(rec['files'])}


def uninstall(root, *, checkpoint=None):
    root = no_links(root).resolve()
    with lease(root):
        no_update(root)
        rec = current(root)
        if not rec or rec['status'] != 'COMMITTED':
            raise Refused('No committed install')
        check_image(root, rec['exe_sha256'])
        verify_rows(root, rec['files'])
        rows = []
        for r in rec['files']:
            src = original(root, r)
            rows.append({'target': r['target'], 'shortcut_path': r.get('shortcut_path'), 'before_sha256': r['sha256'], 'sha256': r['original_sha256'],
                         'source': str(src) if src else None})
        _space(root, rows)
        return _transact(root, rows, build=rec['build'], status='UNINSTALLED', previous=rec,
                         spec={'profile': rec['profile']}, checkpoint=checkpoint)


def rollback_update(root, *, verify_candidate, checkpoint=None):
    """Reverse only a sealed public update using the same journal and backups."""
    root = no_links(root).resolve()
    with lease(root):
        no_update(root)
        rec = current(root)
        if not rec or rec.get('status') != 'COMMITTED' or rec.get('update_kind') != 'apply':
            raise Refused('No previous public update to roll back')
        check_image(root, rec['exe_sha256'])
        verify_rows(root, rec['files'])
        t = control(root) / 'transactions' / rec['transaction']
        plan_path = no_links(t / 'plan.json')
        if digest(plan_path) != rec['plan_sha256']:
            raise Refused('Update plan changed; preserve the backups')
        plan = read_json(plan_path)
        ptr = plan['previous_pointer']
        previous_id = rec['previous_transaction']
        if (not re.fullmatch('[0-9a-f]{32}', previous_id or '') or plan['root'] != str(root) or
                plan['transaction'] != rec['transaction'] or
                ptr['receipt'] != f'transactions/{previous_id}/receipt.json'):
            raise Refused('Previous update receipt pointer is invalid')
        previous_path = contained(control(root), ptr['receipt'])
        if digest(previous_path) != ptr['sha256']:
            raise Refused('Previous update receipt changed')
        previous = read_json(previous_path)
        if (previous['root'] != str(root) or previous['status'] != 'COMMITTED' or
                previous['exe_sha256'] != rec['exe_sha256']):
            raise Refused('Previous receipt does not belong to this profile')
        previous_rows = {r['target']: r for r in previous['files']}
        verify_rows(root, plan['files'])
        rows = []
        for i, row in enumerate(plan['files']):
            name, before = row['target'], row['before_sha256']
            old = previous_rows.pop(name, None)
            if old is not None:
                if before != old['sha256'] or row['before_metadata'] != old['installed_metadata']:
                    raise Refused('Previous update preimage does not match the previous receipt')
                original(root, old)
            src = None
            if before != 'absent':
                src = destination(root, row) if row.get('unchanged') else no_links(t / 'backups' / str(i))
                if state(src) != before or metadata_v1.capture(src) != row['before_metadata']:
                    raise Refused('Previous backup changed; preserve current install')
            rows.append({**(old or {}), 'target': name, 'shortcut_path': row.get('shortcut_path'),
                         'before_sha256': row['sha256'], 'sha256': before, 'source': str(src) if src else None,
                         'unchanged': bool(row.get('unchanged')), 'retired': old is None})
        if previous_rows:
            raise Refused('Previous ownership is incomplete in the update plan')
        _space(root, rows)
        spec = {'profile': previous['profile'], 'critical': previous['critical'], 'launch': previous['launch'],
                'owned_shortcuts': previous['shortcuts'], 'release_manifest_sha256': previous['manifest_sha256'],
                'release_index_sha256': previous.get('release_index_sha256'), 'public_version': previous.get('public_version'),
                'update_kind': 'rollback', 'delta_rollback': bool(rec.get('delta_trial'))}
        return _transact(root, rows, build=previous['build'], status='COMMITTED', previous=rec,
                         spec=spec, checkpoint=checkpoint, verify_candidate=verify_candidate)


def recover(root):
    root = no_links(root).resolve()
    with lease(root, recovery=True):
        c = control(root)
        marker = read_json(c / 'update.json', 8192)
        txn = marker.get('transaction', '')
        if marker.get('schema') != 1 or not re.fullmatch('[0-9a-f]{32}', txn):
            raise Refused('Malformed recovery marker; preserve it and backups')
        check_image(root, marker['exe_sha256'])
        t = no_links(c / 'transactions' / txn)
        if marker.get('phase') == 'PREPARING':
            # COMMITTING is durably published before any destination write.
            (c / 'update.json').unlink()
            return {'status': 'PREPARATION_ABORTED', 'transaction': txn}
        if marker.get('phase') != 'COMMITTING' or digest(t / 'plan.json') != marker.get('plan_sha256'):
            raise Refused('Recovery plan identity/digest mismatch')
        plan = read_json(t / 'plan.json')
        if plan['transaction'] != txn or plan['root'] != str(root):
            raise Refused('Recovery root/transaction mismatch')
        rec = current(root)
        if rec and rec['transaction'] == txn:
            # For uninstall the plan contains restored files while the receipt has
            # an empty ownership set. Check the plan, not only that empty set.
            verify_rows(root, plan['files'])
            if rec['status'] == 'COMMITTED':
                verify_rows(root, rec['files'])
            result = 'COMMIT_FINISHED'
        else:
            for i, r in enumerate(plan['files']):
                now = state(destination(root, r))
                meta = metadata_v1.capture(destination(root, r))
                is_before = now == r['before_sha256'] and meta == r['before_metadata']
                is_after = now == r['sha256'] and meta == r['installed_metadata']
                if not (is_before or is_after):
                    raise Refused('Recovery preserved a later user edit: ' + r['target'])
                if r['before_sha256'] != 'absent' and not r.get('unchanged'):
                    backup = t / 'backups' / str(i)
                    if state(backup) != r['before_sha256'] or metadata_v1.capture(backup) != r['before_metadata']:
                        raise Refused('Recovery backup bytes/metadata/streams changed')
            for i in reversed(range(len(plan['files']))):
                r = plan['files'][i]
                dst = destination(root, r)
                if state(dst) == r['before_sha256'] and metadata_v1.capture(dst) == r['before_metadata']:
                    continue
                if r['before_sha256'] == 'absent':
                    dst.unlink()
                else:
                    temp = (dst.parent if r.get('shortcut_path') else t) / ('restore-' + uuid.uuid4().hex + '.tmp')
                    copy_checked(t / 'backups' / str(i), temp, r['before_sha256'])
                    durable_replace(temp, dst)
                if state(dst) != r['before_sha256'] or metadata_v1.capture(dst) != r['before_metadata']:
                    raise Refused('Recovery restore verification failed')
            result = 'ROLLED_BACK'
        write_json(t / ('recovery-' + uuid.uuid4().hex + '.json'), {'status': result, 'transaction': txn})
        (c / 'update.json').unlink()
        return {'status': result, 'transaction': txn}
