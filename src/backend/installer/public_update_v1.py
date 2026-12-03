"""Public transport adapter. Admission, install, receipts and recovery remain installer-owned."""
import os
from pathlib import Path

from installer import launcher_v1, profile_v1, transaction_v1 as tx
from installer.common_v1 import Refused, hash_value, no_links
from installer.lease_v1 import lease


def require_idle(root):
    profile_v1.require_games_closed()
    if os.path.lexists(no_links(Path(root) / 'patches/k2_session_lock.json')):
        raise Refused('A keeper reservation is active. Wait for session cleanup.')


def reusable_parts(root, rec, spec, args):
    require_idle(root)
    if (not rec or rec.get('release_index_sha256') != hash_value(args.base_index_sha256)
            or not spec.get('public_version')):
        raise Refused('Public update needs the exact installed predecessor index and a public version')
    names = set(args.reuse_part)
    parts = {part['name']: part for part in spec['assets']}
    if not names <= parts.keys() or len(names) != len(args.reuse_part):
        raise Refused('Invalid reused part list')
    tx.verify_rows(root, rec['files'])
    objects = {}
    for row in rec['files']:
        if row['target'].startswith(('GAME/', 'RUNTIME/')):
            objects.setdefault(row['sha256'], tx.destination(root, row))
    return {name: {sha: objects[sha] for sha in parts[name]['objects'] if sha in objects}
            for name in names}


def apply(root, operation):
    """Run under the installer lease. A verification failure precedes publication."""
    root = no_links(root).resolve()
    with lease(root):
        tx.no_update(root)
        require_idle(root)
        verification = None

        def verify(receipt, admission):
            nonlocal verification
            require_idle(root)
            for row in receipt['files']:
                tx.original(root, row)
            verification = launcher_v1.seed(root, candidate=(receipt, admission))
            if verification['different']:
                raise Refused('Post-update stat verification reported different files')
            require_idle(root)

        try:
            result = operation(verify)
        except Exception as error:
            if not (root / '.kja/update.json').exists():
                raise
            try:
                require_idle(root)
                recovery = tx.recover(root)
            except Exception as recovery_error:
                raise Refused('Update recovery is pending. Keep backups and run Recover when idle: '
                              + str(recovery_error)) from error
            if recovery['status'] == 'COMMIT_FINISHED':
                return {'status': 'VERIFIED_COMMIT_RECOVERED', 'verified_state': verification}
            raise Refused('Update failed. The previous install was restored: ' + str(error)) from error
        return {'status': 'VERIFIED', 'build': result['build'], 'verified_state': verification}


def rollback(root):
    return apply(root, lambda verify: tx.rollback_update(root, verify_candidate=verify))
