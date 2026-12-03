"""Installer-owned v2 apply and first-launch probation."""
import contextlib
import ctypes
from ctypes import wintypes as win
from pathlib import Path
import re
import tempfile

from installer import delta_release_v001 as delta, launcher_v1, profile_v1, public_update_v1 as public
from installer import release_v1, swtor_v1, transaction_v1 as tx, tslrcm_v1
from installer.common_v1 import Refused, contained, no_links, object_digest, read_json, write_json
from installer.lease_v1 import lease


def game_args(args):
    game = no_links(args.game).resolve()
    jka = no_links(args.jka).resolve()
    swtor = swtor_v1.require_installation(args.swtor, args.steam_root)
    swtor_root = no_links(swtor['path']).resolve()
    tslrcm_v1.require_installation(game)
    folder = no_links(args.offer).resolve()
    roots = [game, jka, swtor_root]
    if any(folder.is_relative_to(root) or root.is_relative_to(folder) for root in roots):
        raise Refused('Keep the update cache outside the game installations')
    return game, jka, swtor_root, folder


def apply(args, *, trust=None, checkpoint=None, expected_index=None):
    from installer.portable_profile_v001 import selected_update_roots
    args.jka, args.swtor = selected_update_roots(args.game, args.jka, args.swtor)
    game, jka, swtor_root, folder = game_args(args)
    config = trust or Path(__file__).parent / 'data/update_trust_v001.json'
    offer = delta.read_offer(folder, config)
    if expected_index is not None and offer['index']['sha256'] != expected_index:
        raise Refused('The signed candidate changed between Setup admission and apply')
    index = delta.checked_asset(folder, offer['index'])
    spec = release_v1.load(index, offer['index']['sha256'])
    if (spec['assets'] != [] or spec['build'] != offer['candidate']
            or spec.get('public_version') != offer['version']
            or spec.get('base_manifest_sha256') != offer['baseManifestSha256']):
        raise Refused('Signed release and installer index disagree')
    recipe = read_json(delta.checked_asset(folder, offer['recipe']))
    with lease(game, recovery=True):
        public.require_idle(game)
        recovery = recover_interrupted(game)
        current = tx.current(game)
        if recovery:
            return {'status': 'UPDATE_APPLY_RECOVERED', 'build': current['build'] if current else None}
        if (not current or current['status'] != 'COMMITTED'
                or current.get('release_index_sha256') != offer['baseIndexSha256']
                or current['manifest_sha256'] != offer['baseManifestSha256']):
            raise Refused('The update expects a different installed predecessor')
        if current.get('public_version') and delta.version(offer['version']) <= delta.version(current['public_version']):
            raise Refused('The update does not advance the installed version')
        if current['profile'] != spec['profile']:
            raise Refused('The update requires another installer profile')
        if trial_pending(game, current):
            raise Refused('Launch the current update successfully before applying the next one')
        if rejected_offer(game, offer['index']['sha256']):
            raise Refused('This release failed its first launch previously. Use the restored release.')
        profile_v1.require_profile(game, jka, spec['profile'], installed_files=current['files'])

        old, kept = [], []
        for row in current['files']:
            if row.get('optional_component') or row['target'].startswith(('DESKTOP/', 'STARTMENU/')):
                kept.append(row)
            else:
                old.append(row)
        old_by_target, new_by_target = delta.by_target({'files': old}), delta.by_target(spec)
        if {row['target'].casefold() for row in kept} & new_by_target.keys():
            raise Refused('The release overlaps an installed optional component or shortcut')
        for key, row in new_by_target.items():
            expected = old_by_target.get(key, {}).get('sha256', 'absent')
            if row['before_sha256'] != expected:
                raise Refused('Signed target preimage does not match installer ownership')
        changes = delta.changed_rows(dict(spec, files=old), spec)
        installed_sources = {row['sha256']: tx.destination(game, row) for row in current['files']}
        with tempfile.TemporaryDirectory(prefix='reconstruct-', dir=folder) as staging:
            sources = delta.reconstruct(folder, offer, recipe, changes, lambda row: tx.destination(game, row),
                                        Path(staging) / 'objects')
            sources = installed_sources | sources
            candidate = dict(spec,
                             files=spec['files'] + [dict(row, before_sha256=row['sha256']) for row in kept],
                             owned_shortcuts=current['shortcuts'], update_kind='apply', delta_trial=True,
                             release_index_sha256=offer['index']['sha256'],
                             release_manifest_sha256=object_digest(spec))
            public.require_idle(game)
            profile_v1.require_profile(game, jka, spec['profile'], installed_files=current['files'])
            swtor_v1.require_installation(swtor_root)
            tslrcm_v1.require_installation(game)
            return public.apply(game, lambda verify: tx.install(
                game, Path(staging) / 'objects', candidate, update=True, verify_candidate=verify,
                object_sources=sources, checkpoint=checkpoint))


def recover_interrupted(root):
    marker = root / '.kja/update.json'
    path = no_links(marker)
    if path.exists() and read_json(path, 8192).get('delta_recovery'):
        public.require_idle(root)
        result = tx.recover(root)
        current = tx.current(root)
        if current and current['status'] == 'COMMITTED':
            launcher_v1.seed(root)
        return result
    tx.no_update(root)
    return None


def trial_state(root, receipt):
    transaction = receipt['transaction']
    if not re.fullmatch(r'[0-9a-f]{32}', transaction):
        raise Refused('Invalid first-launch transaction identity')
    return contained(root / '.kja/transactions' / transaction, 'first-launch-v2.json', writable=True)


def rejection_state(root, sha):
    return contained(root / '.kja', 'update-rejected-' + delta.hash_value(sha) + '.json', writable=True)


def rejected_offer(root, sha):
    return rejection_state(root, sha).exists()


def trial_pending(root, receipt):
    if not receipt or not receipt.get('delta_trial'):
        return False
    path = trial_state(root, receipt)
    return not path.exists() or read_json(path, 8192).get('phase') != 'accepted'


def reject(root, receipt, reason):
    public.require_idle(root)
    # Preserve the failure across launcher restarts and prevent a retry loop.
    mark = rejection_state(root, receipt['release_index_sha256'])
    if not mark.exists():
        write_json(mark, {'index': receipt['release_index_sha256'], 'reason': reason})
    public.rollback(root)
    return {'status': 'UPDATE_ROLLED_BACK', 'message': reason + ' The previous release was restored. Press Play again.'}


def guarded_launch(root, progress, start, *, preview=False, plain=False, observer_factory=None):
    root = no_links(root).resolve()
    with lease(root, recovery=True):
        if not preview:
            public.require_idle(root)
            recover_interrupted(root)
        # Admission metadata is the bounded warm-read path. Read the full receipt
        # only during probation, when an actual rollback may need its ownership.
        admission = tx.admission_record(root)
        if not trial_pending(root, admission):
            return start()
        if preview or plain:
            return start()
        receipt = tx.current(root)
        path = trial_state(root, receipt)
        if path.exists():
            return reject(root, receipt, 'The first launch was interrupted.')
        write_json(path, {'phase': 'running', 'index': receipt['release_index_sha256']})
        try:
            with (observer_factory or TrialObserver)() as observer:
                progress.update_trial = observer
                result = start()
                healthy = (result.get('status') == 'CLOSED' and result.get('kotor_processes')
                           and not result.get('unpatched_start_detected')
                           and not result.get('hidden_ja_stopped_during_play')
                           and result.get('updated_bridge_seen') and observer.clean())
        except (Refused, OSError, ValueError) as error:
            return reject(root, receipt, f'First launch failed. {error}')
        finally:
            progress.update_trial = None
        if result.get('status') == 'CANCELLED':
            # Explicit user cancellation permits another attempt when idle.
            public.require_idle(root)
            path.unlink()
            return result
        if not healthy:
            return reject(root, receipt, 'The updated game did not open and exit cleanly.')
        write_json(path, {'phase': 'accepted', 'index': receipt['release_index_sha256']}, replace=True)
        return result


class TrialObserver(contextlib.AbstractContextManager):
    """Bind exit results to opened Windows process handles during one trial."""
    def __init__(self):
        self.processes = {}
        self.k = ctypes.WinDLL('kernel32', use_last_error=True)
        self.k.OpenProcess.argtypes = [win.DWORD, win.BOOL, win.DWORD]
        self.k.OpenProcess.restype = win.HANDLE
        self.k.WaitForSingleObject.argtypes = [win.HANDLE, win.DWORD]
        self.k.WaitForSingleObject.restype = win.DWORD
        self.k.GetExitCodeProcess.argtypes = [win.HANDLE, ctypes.POINTER(win.DWORD)]
        self.k.GetExitCodeProcess.restype = win.BOOL
        self.k.CloseHandle.argtypes = [win.HANDLE]
        self.u = ctypes.WinDLL('user32', use_last_error=True)
        self.callback = ctypes.WINFUNCTYPE(win.BOOL, win.HWND, win.LPARAM)
        self.u.EnumWindows.argtypes = [self.callback, win.LPARAM]
        self.u.EnumWindows.restype = win.BOOL
        self.u.GetWindowThreadProcessId.argtypes = [win.HWND, ctypes.POINTER(win.DWORD)]
        self.u.IsWindowVisible.argtypes = [win.HWND]

    def observe(self, games):
        active = {}
        for game in games:
            key = (game['pid'], game['create_time'])
            if key not in self.processes:
                handle = self.k.OpenProcess(0x00101000, False, key[0])
                if not handle:
                    continue
                self.processes[key] = [handle, False]
            active[key[0]] = self.processes[key]
        if not active or all(record[1] for record in active.values()):
            return

        @self.callback
        def visible(hwnd, _):
            pid = win.DWORD()
            self.u.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
            if pid.value in active and self.u.IsWindowVisible(hwnd):
                active[pid.value][1] = True
            return True

        self.u.EnumWindows(visible, 0)

    def clean(self):
        window_seen = False
        for handle, seen in self.processes.values():
            code = win.DWORD()
            if (self.k.WaitForSingleObject(handle, 0) != 0
                    or not self.k.GetExitCodeProcess(handle, ctypes.byref(code)) or code.value != 0):
                return False
            window_seen |= seen
        return window_seen

    def __exit__(self, *_):
        for handle, _ in self.processes.values():
            self.k.CloseHandle(handle)
