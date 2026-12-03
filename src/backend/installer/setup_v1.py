"""Kotor Academy offline Windows setup. No downloads, telemetry or game EXEs."""
import argparse
import json
import os
from pathlib import Path
import shutil
import sys
import zipfile

from installer.common_v1 import Refused, contained, digest, no_links, object_digest, read_json, state, target
from installer import intake_v1, launcher_v1, profile_v1, release_v1, shortcuts_v1, swtor_v1, tslrcm_v1, transaction_v1 as tx
from installer.lease_v1 import lease
from installer import public_update_v1 as public, delta_update_v002 as delta


def preview(game, spec):
    game = no_links(game).resolve()
    report = profile_v1.inspect(game)
    rec = tx.current(game)
    conflicts, changes = [], []
    needed = tx.MARGIN
    for row in spec['files']:
        dst = target(game, row['target'])
        before = state(dst)
        changes.append({'target': row['target'], 'current_sha256': before,
                        'desired_sha256': row['sha256'], 'bytes': row['bytes'],
                        'original_backup': 'retained under .kja/transactions'})
        needed += row['bytes'] + (dst.stat().st_size if dst.exists() else 0)
        if before != row['before_sha256']:
            conflicts.append('Preimage: ' + row['target'])
    blockers = []
    try:
        release_v1.validate(spec)
    except Refused as e:
        blockers.append(str(e))
    if not report['image_supported']:
        blockers.append(report['message'])
    if (game / '.kja/update.json').exists():
        blockers.append('Incomplete update: run Recover first')
    return {'status': 'PREVIEW_ONLY', 'build': spec['build'], 'game': str(game),
            'profile': report, 'current_build': rec['build'] if rec else None,
            'changes': changes, 'conflicts': conflicts, 'blockers': blockers,
            'minimum_transaction_bytes': needed, 'free_game_volume_bytes': shutil.disk_usage(game)[2],
            'note': 'Owned-game staging and release part storage also need their own free-space budget. No files written.'}


def install(args, *, prepare_local=None, suppress_shell_links=False, package_dir=None):
    swtor = swtor_v1.require_installation(args.swtor, args.steam_root)
    tslrcm_v1.require_installation(args.game)
    spec = release_v1.load(args.index, args.index_sha256)
    game = no_links(args.game).resolve()
    jka = no_links(args.jka).resolve()
    scratch = no_links(args.scratch).resolve()
    for protected in (game, jka, Path(swtor['path'])):
        if scratch.is_relative_to(protected) or protected.is_relative_to(scratch):
            raise Refused('Choose a new staging directory outside the KOTOR II, Jedi Academy and SWTOR installations')
    with lease(game):
        tx.no_update(game)
        profile_v1.require_games_closed()
        rec = tx.current(game)
        installed = rec['files'] if rec and rec['status'] == 'COMMITTED' else []
        profile_v1.require_profile(game, jka, spec['profile'], installed_files=installed)
        if args.command == 'update' and (not rec or rec['manifest_sha256'] != spec.get('base_manifest_sha256')):
            raise Refused('Update needs the exact predecessor release manifest digest')
        plan = preview(game, spec)
        if plan['conflicts'] or plan['blockers']:
            raise Refused('; '.join(plan['blockers'] + plan['conflicts'][:10]))
        # Verify the full archive set before changing game files. Staging is new,
        # task-owned and retained for diagnosis after any failure.
        is_public = bool(getattr(args, 'public_update', False))
        reused = public.reusable_parts(game, rec, spec, args) if is_public else None
        release_v1.extract(spec, package_dir or args.index.parent, scratch / 'objects', reused=reused)
        recipes = spec['intake']['recipes']
        local = intake_v1.build(recipes, {'K2': game, 'JKA': jka}, scratch / 'owned')
        for row in local['outputs']:
            src = scratch / 'owned/objects' / row['sha256']
            dst = scratch / 'objects' / row['sha256']
            if not dst.exists():
                with src.open('rb') as source, dst.open('xb') as destination:
                    shutil.copyfileobj(source, destination, 4 * 1024 * 1024)
            if digest(dst) != row['sha256']:
                raise Refused('Intake/payload object collision')
        profile_v1.require_games_closed()
        profile_v1.require_profile(game, jka, spec['profile'], installed_files=installed)
        swtor_v1.require_installation(Path(swtor['path']))
        tslrcm_v1.require_installation(game)
        manifest_sha = object_digest(spec)
        if prepare_local is not None:
            if args.command != 'install':
                raise Refused('Add-on staging is supported only on a new profile')
            spec['files'].extend(prepare_local(game, scratch / 'objects', spec))
        if suppress_shell_links:
            spec['shortcuts'] = {'enabled': False}
        spec = shortcuts_v1.prepare(game, spec, scratch / 'objects', scratch / 'shortcuts', swtor=swtor['path'])
        spec['release_manifest_sha256'] = manifest_sha
        spec['release_index_sha256'] = args.index_sha256
        if is_public:
            spec['update_kind'] = 'apply'
            return public.apply(game, lambda verify: tx.install(
                game, scratch / 'objects', spec, update=True, verify_candidate=verify))
        result = tx.install(game, scratch / 'objects', spec, update=args.command == 'update')
        # The commit still publishes last in the original transaction. Prime only
        # from byte reads after that commit, with games closed and the same lease.
        result['verified_state'] = launcher_v1.seed(game)
        return result


def main(argv=None):
    import sys
    argv = list(sys.argv[1:] if argv is None else argv)
    if argv and argv[0] == 'delta-update':
        import kja_direct_setup_v012 as engine
        import kja_direct_update_v009 as updater
        engine.say = lambda *parts: print('@progress ' + ' '.join(str(part) for part in parts), flush=True)
        try:
            return updater.upgrade(argv[1:])
        except SystemExit as stop:
            if isinstance(stop.code, int) or stop.code is None:
                return stop.code or 0
            print('Kotor Academy refused: ' + str(stop.code), file=sys.stderr, flush=True)
            return 3
    if argv and argv[0] in ('portable-enroll', 'portable-modules'):
        from installer.direct_enroll_v001 import main as enroll
        return enroll(argv)
    if argv and argv[0] in ('portable-probe', 'portable-readback', 'portable-play', 'portable-verify'):
        from installer.portable_play_v001 import main as portable
        return portable(argv)
    if argv and argv[0] == 'launch' and getattr(sys, 'frozen', False) and '--help' not in argv:
        print('Open the Setup-owned Kotor Academy player launcher.', file=sys.stderr)
        return 3
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='command', required=True)
    find = sub.add_parser('discover', help='Read Steam libraries; no account access')
    find.add_argument('--steam-root', action='append', type=Path)
    inspect = sub.add_parser('inspect', help='Read exact EXE and mod evidence')
    inspect.add_argument('--game', required=True, type=Path)
    for name in ('plan', 'install', 'update'):
        p = sub.add_parser(name)
        p.add_argument('--game', required=True, type=Path)
        p.add_argument('--index', required=True, type=Path)
        p.add_argument('--index-sha256', required=True, help='Digest from a trusted release channel')
        if name != 'plan':
            p.add_argument('--jka', required=True, type=Path)
            p.add_argument('--scratch', required=True, type=Path)
            p.add_argument('--swtor', type=Path, help='SWTOR install root (Steam or standalone); read-only check')
            p.add_argument('--steam-root', action='append', type=Path, help='Steam client/library roots for SWTOR discovery')
        if name == 'update':
            p.add_argument('--public-update', action='store_true')
            p.add_argument('--base-index-sha256')
            p.add_argument('--reuse-part', action='append', default=[])
    for name in ('verify-files', 'repair', 'uninstall', 'recover', 'launch', 'rollback-update', 'update-status'):
        p = sub.add_parser(name)
        p.add_argument('--game', required=True, type=Path)
        if name == 'launch':
            p.add_argument('--preview', action='store_true', help='Bounded admission only; starts no process')
            p.add_argument('--plain', action='store_true', help='Start KOTOR II without starting Jedi Academy; preserve all existing mods')
            p.add_argument('--cancel-file', type=Path, help='UI-owned cancellation token under .kja/state; no game input')
        if name in ('verify-files', 'repair'):
            p.add_argument('--swtor', type=Path, help='SWTOR install root; required when automatic discovery cannot find it')
            p.add_argument('--steam-root', action='append', type=Path)
    patch = sub.add_parser('delta-update', help='Apply a verified UPDATE01 release')
    for name in ('game', 'offer', 'jka'):
        patch.add_argument('--' + name, required=True, type=Path)
    patch.add_argument('--swtor', type=Path)
    patch.add_argument('--steam-root', action='append', type=Path)
    intake = sub.add_parser('intake', help='Local-only staging; never installs into a game')
    intake.add_argument('--recipes', required=True, type=Path)
    intake.add_argument('--k2', required=True, type=Path)
    intake.add_argument('--jka', required=True, type=Path)
    intake.add_argument('--out', required=True, type=Path)
    director = sub.add_parser('director-quick')
    director.add_argument('--receipt', required=True, type=Path)
    worker = sub.add_parser('_modscan-worker', help=argparse.SUPPRESS)
    worker.add_argument('--game', required=True, type=Path)
    worker.add_argument('--state', required=True, type=Path)
    worker.add_argument('--output', required=True, type=Path)
    args = parser.parse_args(argv)
    try:
        if args.command == 'discover':
            result = profile_v1.discover(args.steam_root)
        elif args.command == 'inspect':
            result = profile_v1.inspect(args.game)
        elif args.command == 'plan':
            spec = release_v1.load(args.index, args.index_sha256, allow_dry_run=True)
            result = preview(args.game, spec)
        elif args.command in ('install', 'update'):
            result = install(args)
        elif args.command == 'delta-update':
            result = delta.apply(args)
        elif args.command == 'update-status':
            with lease(args.game):
                public.require_idle(args.game)
                tx.no_update(args.game)
                result = {'status': 'UPDATE_READY'}
        elif args.command == 'rollback-update':
            result = public.rollback(args.game)
        elif args.command in ('verify-files', 'repair', 'uninstall', 'recover'):
            if args.command in ('verify-files', 'repair'):
                swtor_v1.require_installation(args.swtor, args.steam_root)
                tslrcm_v1.require_installation(args.game)
            with lease(args.game, recovery=args.command == 'recover'):
                profile_v1.require_games_closed()
                fn = {'verify-files': launcher_v1.verify_files, 'repair': launcher_v1.repair_check,
                      'uninstall': tx.uninstall, 'recover': tx.recover}[args.command]
                result = fn(args.game)
                if args.command == 'recover':
                    restored = tx.admission_record(args.game)
                    if restored and restored.get('status') == 'COMMITTED':
                        result['verified_state'] = launcher_v1.seed(args.game)
        elif args.command == 'launch':
            from installer.launch_protocol_v1 import Progress
            if args.cancel_file:
                cancel = no_links(args.cancel_file).resolve()
                if not cancel.is_relative_to(no_links(args.game).resolve() / '.kja/state'):
                    raise Refused('Cancel token must stay under this installation .kja/state')
            progress = Progress(lambda line: print(line, flush=True),
                                cancelled=lambda: bool(args.cancel_file and args.cancel_file.exists()))
            start = lambda: launcher_v1.admission(args.game, preview=args.preview, plain=args.plain, progress=progress)
            trust = Path(delta.__file__).parent / 'data/update_trust_v001.json'
            result = (delta.guarded_launch(args.game, progress, start, preview=args.preview, plain=args.plain)
                      if trust.is_file() else start())
            print('@result ' + json.dumps({k: result[k] for k in ('status','message','choices','session') if k in result}), flush=True)
            print(json.dumps(result, indent=2), flush=True)
            return {'CHOICE_REQUIRED': 4, 'CANCELLED': 5, 'UPDATE_ROLLED_BACK': 24}.get(result['status'], 0)
        elif args.command == '_modscan-worker':
            from installer.modscan_bridge_v1 import worker
            import psutil
            game = no_links(args.game).resolve()
            state_path = no_links(args.state).resolve()
            output = no_links(args.output).resolve()
            if (state_path != game / '.kja/state' or
                    not output.parent.is_relative_to(state_path / 'sessions') or
                    output.name != 'modscan.json'):
                raise Refused('Internal mod scan output must stay in its owned session')
            started = read_json(output.parent / 'start.json', 8192)
            parent = psutil.Process(os.getppid())
            if (started.get('backend_pid') != parent.pid or
                    abs(started.get('backend_created', 0) - parent.create_time()) > .01):
                raise Refused('Internal mod scan has no live owning launcher')
            tx.no_update(game)
            profile_v1.require_games_closed()
            worker(game, state_path, output)
            return 0
        elif args.command == 'intake':
            data = read_json(args.recipes)
            if data.get('blocked_recipes'):
                raise Refused('Candidate derivative recipes are incomplete; stock-copy recipes are not a complete KJA intake')
            result = intake_v1.build(data['recipes'], {'K2': args.k2, 'JKA': args.jka}, args.out)
        else:
            result = launcher_v1.director_quick(args.receipt)
        print(json.dumps(result, indent=2))
        return 0
    except (Refused, OSError, ValueError, KeyError, TypeError, zipfile.BadZipFile) as e:
        print('Kotor Academy refused: ' + str(e), file=sys.stderr)
        return 3


if __name__ == '__main__':
    raise SystemExit(main())
