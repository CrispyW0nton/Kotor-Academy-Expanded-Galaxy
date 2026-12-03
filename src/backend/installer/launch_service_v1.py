"""Installed Play service. No keeper, project tree, download or automatic repair."""
import contextlib
import os
from pathlib import Path
import sqlite3
import time
import uuid
import zipfile

from installer.common_v1 import Refused, digest, no_links, target, write_json
from installer.lease_v1 import lease
from installer.launch_protocol_v1 import Progress, Cancelled
from installer.launch_state_v1 import VerifiedState, state_dir
from installer import transaction_v1 as tx, runtime_launch_v1 as runtime, modscan_bridge_v1

# Measured loader 62,231,634 + bridge 22,235,648 bytes already exceed the old
# 64 MiB cap. This is a read budget, not a relaxed image/hook/write safeguard.
MAX_CRITICAL_FILES, MAX_CRITICAL_BYTES = 32, 128 * 1024 * 1024


def _admission(root, *, preview, verified=None, progress=None):
    start = time.monotonic()
    tx.no_update(root)
    rec = tx.admission_record(root)
    if not rec or rec['status'] != 'COMMITTED':
        raise Refused('No committed installation. Install or Recover first.')
    # The 6.3 MiB executable is always read; native hook gates are never relaxed.
    tx.check_image(root, rec['exe_sha256'])
    all_critical = rec.get('critical', [])
    if len(all_critical) > MAX_CRITICAL_FILES or len({r['target'] for r in all_critical}) != len(all_critical):
        raise Refused('Critical launch set exceeds its budget or has duplicates')
    # A mod/payload difference can never become a Play blocker just because the
    # release accidentally classified it as critical.
    critical = [r for r in all_critical if r['target'] in runtime.CRITICAL_ALLOWLIST]
    if preview:  # preserve the historical read-only projection preview contract
        critical = all_critical
    size, changed = 0, []
    for row in critical:
        p = target(root, row['target'])
        try:
            size += p.stat().st_size
            if size > MAX_CRITICAL_BYTES:
                raise Refused('Critical launch bytes exceed the bounded-check budget')
            actual = verified.file_hash(row['target'], p, progress=progress) if verified else digest(p)
        except FileNotFoundError:
            actual = None
        if actual != row['sha256']:
            changed.append(row['target'])
    missing = sorted(set(runtime.REQUIRED) - {r['target'] for r in critical}) if not preview else []
    if missing or changed:
        raise Refused('Repair the required runtime files, or start plain KOTOR II: ' + ', '.join(changed + missing))
    return dict(status='ADMISSION_PREVIEW' if preview else 'ADMITTED', build=rec['build'],
                exe_hashes=1, critical_files=len(critical), critical_hashes=len(critical), critical_bytes=size,
                full_payload_hashes=0, seconds=round(time.monotonic()-start, 6),
                runtime_ready=False, processes_started=0)


def _catalog(root, rec, v, *, full=None):
    if v.get('catalog_ready') != '1':
        full = full if full is not None else tx.current(root)  # once per receipt
        fullpins = {r['target']: r['sha256'] for r in full['files']}
        if any(fullpins.get(r['target']) != r['sha256'] for r in rec.get('critical', [])):
            raise Refused('Compact critical pins disagree with the committed receipt')
        v.catalog(full['files'])
        try:
            sources = runtime.module_sources(root)
        except (Refused, OSError, ValueError, KeyError, TypeError):
            sources = []
            v.set('modules_qualified', '0')
        current = {r[0]: r[1] for r in v.rows()}
        if any(r['target'] in current and current[r['target']] != r['sha256'] for r in sources):
            sources = []
            v.set('modules_qualified', '0')
        if sources:
            v.catalog(sources)
        v.commit()


def seed(root, *, progress=None, host=None, candidate=None):
    """Full byte read after install/update/rollback, and explicit Verify. Holds lease."""
    progress = progress or Progress(lambda line: print(line, flush=True))
    if host is None:
        from installer.launch_native_v1 import WindowsHost
        host = WindowsHost()
    with lease(root):
        host.games_closed()
        if candidate is None:
            tx.no_update(root)
        rec = candidate[1] if candidate else tx.admission_record(root)
        if not rec or rec['status'] != 'COMMITTED':
            raise Refused('No committed install for a full runtime read')
        v = VerifiedState(root, rec)
        try:
            _catalog(root, rec, v, full=candidate[0] if candidate else None)
            with progress.phase(8, 'Reading all installed runtime and payload files', 'several minutes for 10 GB'):
                v.set('modules_qualified', '0')
                v.commit()
                result = v.full(progress)
                runtime.validate_packages(root, progress)
                if not result['different']:
                    v.set('modules_qualified', '1')
                    v.set('qualified_contract', v.checked.get(runtime.MODULES, ''))
                return result
        finally:
            v.close()


def verify_files(root, *, progress=None, host=None):
    progress = progress or Progress(lambda line: print(line, flush=True))
    if host is None:
        from installer.launch_native_v1 import WindowsHost
        host = WindowsHost()
    with lease(root):
        host.games_closed()
        with progress.phase(2, 'Verifying every installed file and retained original backup', 'several minutes'):
            result = tx.verify(root)  # retain full streams, metadata and original-backup rules
        result['verified_state'] = seed(root, progress=progress, host=host)
        return result


def stamp(p):
    try:
        s = p.stat()
        return s.st_mtime_ns, s.st_size, s.st_ino
    except FileNotFoundError:
        return None


def repair_check(root, *, progress=None, host=None):
    """Explicit complete repair assessment; retain changed mods, never overwrite them.

    The existing release engine has no conflict-preserving replacement command.
    This returns a concrete list for a reviewed repair transaction, not an
    invented successful repair or an implicit reinstall over player edits.
    """
    progress = progress or Progress(lambda line: print(line, flush=True))
    if host is None:
        from installer.launch_native_v1 import WindowsHost
        host = WindowsHost()
    with lease(root):
        host.games_closed()
        tx.no_update(root)
        rec = tx.current(root)
        if not rec or rec['status'] != 'COMMITTED':
            raise Refused('No committed installation to assess')
        changed, backups = [], []
        with progress.phase(2, 'Reading all files and backups for the repair plan', 'several minutes'):
            image_matches = digest(root / 'swkotor2.exe') == rec['exe_sha256']
            for i, row in enumerate(rec['files'], 1):
                progress.check()
                try:
                    tx.verify_rows(root, [row])
                except (Refused, OSError) as e:
                    changed.append(dict(target=row['target'], reason=str(e)))
                try:
                    tx.original(root, row)
                except (Refused, OSError) as e:
                    backups.append(dict(target=row['target'], reason=str(e)))
                progress.detail = f'{i}/{len(rec["files"])} files and backups read'
        return dict(status='REPAIR_PLAN_ONLY', executable_matches=image_matches,
                    changed=changed, backup_errors=backups, game_files_written=0,
                    message='Changed files are preserved. Apply needs a reviewed conflict-preserving repair transaction; this lane does not implement replacement.')


def watch(root, host, loader, progress, *, plain, grace, start_timeout, patch_timeout, launched_wall, ja_child=None):
    """Follow Steam replacement processes by exact root and creation time; never kill them."""
    started = time.monotonic()
    bridge, error = root / 'patches/kja_bridge.log', root / 'Basilisk-launch-error.txt'
    baseline = host.patch_baseline
    seen, last, appeared, warned, identities, ja_lost = False, None, None, False, [], False
    trial = getattr(progress, 'update_trial', None)
    bridge_seen = False
    while True:
        progress.check()
        now = time.monotonic()
        if ja_child and not ja_lost and ja_child.poll() is not None:
            progress.say('Hidden Jedi Academy has stopped. KOTOR II can continue under native control; no retry will occur.')
            ja_lost = True
        processes = host.inventory(root, launched_wall)
        games = [p for p in processes if p['name'].casefold() == 'swkotor2.exe']
        trial = getattr(progress, 'update_trial', None)
        if trial is not None:
            trial.observe(games)
            bridge_now = stamp(bridge)
            bridge_seen |= bool(games and bridge_now is not None and bridge_now != baseline[0])
        launchers = [p for p in processes if p['name'].casefold() == 'basilisklauncher.exe']
        if games:
            if not seen:
                appeared = now
                progress.say('KOTOR II is running. Jedi Academy will close when the game ends.')
            seen, last = True, now
            for p in games:
                ident = {k: p[k] for k in ('pid', 'create_time', 'exe')}
                if ident not in identities:
                    identities.append(ident)
            if (not plain and not warned and now-appeared > patch_timeout and stamp(bridge) == baseline[0]
                    and stamp(error) is not None and stamp(error) != baseline[1]):
                progress.say('KOTOR started WITHOUT Kotor Academy patches: the loader timed out waiting for Steam. '
                             'Quit normally, then press Play again. No automatic retry will occur.')
                warned = True
        elif seen and (launchers or loader.poll() is None):
            last = now
        elif seen and now-last >= grace:
            break
        elif not seen and now-started >= start_timeout:
            raise Refused('KOTOR II did not appear after waiting for Steam. Inspect the loader error, then press Play again.')
        progress.detail = ('game running; no checks or repairs during play' if games else
                           f'waiting for Steam/relaunch; {now-started:.1f}s since loader start')
        time.sleep(.1)
    result = dict(kotor_processes=identities, unpatched_start_detected=warned, hidden_ja_stopped_during_play=ja_lost)
    if trial is not None:
        result['updated_bridge_seen'] = bridge_seen
    return result


def admission(root, *, preview=False, plain=False, host=None, progress=None,
              scanner=None, grace=25, start_timeout=180, ja_timeout=90, patch_timeout=90):
    root = no_links(root).resolve()
    progress = progress or Progress(lambda line: print(line, flush=True))
    if preview:
        with lease(root):
            with progress.phase(2, 'Checking launch admission without starting a game', 'under two seconds warm'):
                return _admission(root, preview=True, progress=progress)
    if host is None:
        from installer.launch_native_v1 import WindowsHost
        host = WindowsHost()
    with progress.phase(1, 'Reserving this installation', 'less than one second'):
        guard = lease(root)
        guard.__enter__()
    v, job, session = None, None, None
    session_log = None
    original_emit = progress.emit
    report = dict(status='STARTING', plain=plain)
    try:
        tx.no_update(root)
        host.games_closed()  # before ANY state/home/control writes
        directory = state_dir(root)
        session = no_links(directory / 'sessions' / (str(time.time_ns()) + '-' + uuid.uuid4().hex))
        session.mkdir(parents=True, exist_ok=False)
        report['session'] = str(session.relative_to(root))
        import psutil
        write_json(session / 'start.json', dict(report, started_at=time.time(),
                   backend_pid=os.getpid(), backend_created=psutil.Process().create_time()))
        try:
            session_log = (session / 'launcher.log').open('x', encoding='utf-8', errors='replace', buffering=1)
        except OSError:
            pass
        if session_log:
            def emit(line):
                original_emit(line)
                try:
                    session_log.write(line + '\n')
                except OSError:
                    pass
            progress.emit = emit
        if not plain:
            rec = tx.admission_record(root)
            if not rec or rec.get('status') != 'COMMITTED':
                raise Refused('No committed install; Install or Recover first')
            v = VerifiedState(root, rec)
            with progress.phase(2, 'Checking the executable and required runtime files', 'under two seconds warm'):
                report['admission'] = _admission(root, preview=False, verified=v, progress=progress)
                cfg = runtime.installed_config(root)
                if v.get('catalog_ready') == '1':
                    report['quick'] = v.scan(progress)
                else:
                    # Lost/new cache is uncertainty, never a 10 GB first-start
                    # penalty. Critical inputs above were read in full. Build
                    # the full catalog and read all payload bytes after play.
                    v.set('modules_qualified', '0')
                    v.set('suspect', '1')
                    report['quick'] = dict(files=0, unchanged=0, changed=[], known_different=[],
                                           payload_bytes_read=0, catalog_deferred=True,
                                           message='All noncritical payload verdicts are unknown until the finish read')
                v.commit()
            with progress.phase(3, 'Checking newly installed mods', 'less than two seconds'):
                try:
                    mods = (scanner or modscan_bridge_v1.scan)(root, directory, session, host, progress)
                    if not isinstance(mods, dict) or mods.get('status') not in ('CLEAN','NOTICE','REPAIR_SUGGESTED','REPAIR_NEEDED'):
                        raise ValueError('Invalid mod scan response')
                except Cancelled:
                    raise
                except (Refused, OSError, ValueError, KeyError, TypeError) as e:
                    mods = dict(status='NOTICE', findings=['Mod scan could not finish; compatibility is unknown: '+str(e)], seconds=0)
                report['mods'] = mods
                progress.say('Mods: ' + mods.get('status', 'NOTICE') + '; ' + str(len(mods.get('findings', []))) +
                             ' finding(s). ' + str(mods.get('summary', 'Details recorded for this start.')))
                write_json(session / 'modscan_decision.json', dict(report=mods, blocks_start=False))
        with host.mapping_lease() if not plain else contextlib.nullcontext():
            if not plain:
                with progress.phase(4, 'Compiling your controls and checking module readiness', 'less than two seconds warm'):
                    host.games_closed()
                    home, args, report['modules'] = runtime.prepare(root, cfg, session, v, progress)
                with progress.phase(5, 'Starting hidden Jedi Academy', 'a few seconds; up to 90 seconds cold'):
                    heartbeat = host.heartbeat()
                    if heartbeat.sample() is not None:
                        raise Refused('A live Jedi Academy already owns the bridge. Close that session or start plain KOTOR II.')
                    since = heartbeat.now()
                    job = host.job()
                    child = job.spawn(args, target(root, runtime.ENGINE).parent)
                    report['ja_pid'] = child.pid
                    progress.say(f'START pid={child.pid} map={cfg["map"]} home={home.relative_to(root)}')
                    report['heartbeat'] = heartbeat.wait(child, since, progress, ja_timeout)
                    progress.say(f'READY pid={child.pid} frame={report["heartbeat"]["frame"]}')
            else:
                progress.say('Step 3 of 8: Starting plain KOTOR II without a Jedi Academy session. Existing mods remain installed.')
            with progress.phase(6, 'Starting KOTOR II and following Steam', 'seconds with Steam ready; cold Steam can take a minute'):
                host.patch_baseline = (stamp(root / 'patches/kja_bridge.log'), stamp(root / 'Basilisk-launch-error.txt'))
                launched_wall = time.time()
                loader = host.loader(root, plain=plain)
                report.update(watch(root, host, loader, progress, plain=plain, grace=grace,
                                    start_timeout=start_timeout, patch_timeout=patch_timeout, launched_wall=launched_wall,
                                    ja_child=child if not plain else None))
            with progress.phase(7, 'Closing hidden Jedi Academy', 'less than two seconds'):
                if job:
                    job.close()
                    job = None
            if v:
                with progress.phase(8, 'Checking files after the game has closed', 'seconds; daily full read takes minutes and can be cancelled'):
                    host.games_closed()
                    _catalog(root, rec, v)
                    report['finish_quick'] = v.scan(progress)
                    if v.due():
                        progress.say('Daily or changed-file full read is due now. Cancel leaves it due for next time.')
                        v.set('modules_qualified', '0')
                        v.commit()
                        report['finish_full'] = v.full(progress)
                        try:
                            runtime.validate_packages(root, progress)
                            if not report['finish_full']['different']:
                                v.set('modules_qualified', '1')
                                v.set('qualified_contract', v.checked.get(runtime.MODULES, ''))
                        except (Refused, OSError, ValueError, KeyError, zipfile.BadZipFile) as e:
                            report['module_validation_notice'] = str(e)
                        v.commit()
            report['status'] = 'CLOSED'
    except Cancelled as e:
        report.update(status='CANCELLED', message=str(e))
    except (Refused, OSError, ValueError, KeyError, TypeError, sqlite3.DatabaseError) as e:
        report.update(status='CHOICE_REQUIRED', message=str(e), choices=['repair', 'start-plain-kotor', 'cancel'])
        progress.say(str(e))
        progress.say('Choose Repair, Start plain KOTOR II, or Cancel. No automatic repair or retry occurred.')
    finally:
        try:
            if job:
                job.close()
            if v:
                v.close()
            if session:
                report['phase_seconds'] = progress.timings
                write_json(session / 'summary.json', report)
        finally:
            progress.emit = original_emit
            try:
                if session_log:
                    session_log.close()
            finally:
                guard.__exit__(None, None, None)
    return report
