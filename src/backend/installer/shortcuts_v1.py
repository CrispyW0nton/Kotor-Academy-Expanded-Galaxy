"""Generate shell links, then let the normal transaction own their lifecycle."""
import copy
import json
import os
from pathlib import Path
import shutil
import subprocess

from installer.common_v1 import Refused, digest, no_links, state, target

NAMES = ('Kotor Academy.lnk', 'Kotor Academy - Verify Files.lnk')
LAUNCHER = 'RUNTIME/setup/KotorAcademy.exe'


def known_folder(scope):
    if os.name != 'nt' or scope not in ('DESKTOP', 'STARTMENU'):
        raise Refused('Windows Desktop/Start-menu folder unavailable')
    import ctypes
    buffer = ctypes.create_unicode_buffer(32768)
    # CSIDL_DESKTOPDIRECTORY and CSIDL_PROGRAMS: current user, no folder creation.
    api = ctypes.WinDLL('shell32').SHGetFolderPathW
    api.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_wchar_p]
    api.restype = ctypes.c_long
    if api(None, 0x10 if scope == 'DESKTOP' else 0x2, None, 0, buffer) != 0:
        raise Refused('Cannot resolve the current user shell folder')
    path = no_links(buffer.value).resolve()
    return path if scope == 'DESKTOP' else path / 'Kotor Academy'


def destination(value):
    scope, name = value.split('/', 1)
    if scope not in ('DESKTOP', 'STARTMENU') or name not in NAMES:
        raise Refused('Unsupported owned shortcut destination')
    return no_links(known_folder(scope) / name, writable=True)


def prepare(game, spec, store, work, *, swtor=None):
    """No shell-folder writes. Build .lnk objects in NEW staging for tx.install."""
    if not spec.get('shortcuts', {}).get('enabled'):
        return spec
    from installer import transaction_v1 as tx
    launcher_row = next((r for r in spec['files'] if r['target'] == LAUNCHER), None)
    if not launcher_row:
        raise Refused('Shortcuts require the installed launcher in the release payload: ' + LAUNCHER)
    store = no_links(store).resolve()
    launcher_source = store / launcher_row['sha256']
    if state(launcher_source) != launcher_row['sha256']:
        raise Refused('Installed launcher payload object missing or changed')
    game = no_links(game).resolve()
    launcher = target(game, LAUNCHER)
    rec = tx.current(game)
    previous = {r['target']: r for r in rec['files']} if rec and rec['status'] == 'COMMITTED' else {}
    planned = []
    scopes = ('STARTMENU', 'DESKTOP') if spec['shortcuts'].get('desktop', True) else ('STARTMENU',)
    for scope in scopes:
        for name, command in zip(NAMES, ('launch', 'verify-files')):
            value = scope + '/' + name
            dst = destination(value)
            before = state(dst)
            old = previous.get(value)
            if before != 'absent' and (not old or old.get('shortcut_path') != str(dst) or before != old['sha256']):
                raise Refused('An unowned or changed shortcut exists; preserved: ' + str(dst))
            if old and old.get('shortcut_path') != str(dst):
                raise Refused('Owned shell folder changed; preserve the old shortcut and investigate')
            args = [command, '--game', str(game)]
            if command == 'verify-files' and swtor:
                args.extend(['--swtor', str(swtor)])
            planned.append(dict(target=value, shortcut_path=str(dst), before_sha256=before,
                                shortcut_command=command, arguments=subprocess.list2cmdline(args)))
    work = no_links(work).resolve()
    work.mkdir(parents=True, exist_ok=False)
    requests = [dict(path=str(work / f'{i}.lnk'), target=str(launcher), arguments=r['arguments'],
                     cwd=str(launcher.parent)) for i, r in enumerate(planned)]
    # All variable values cross stdin as JSON data; none become PowerShell code.
    script = "$items=[Console]::In.ReadToEnd()|ConvertFrom-Json; $w=New-Object -ComObject WScript.Shell; foreach($i in $items){$s=$w.CreateShortcut($i.path);$s.TargetPath=$i.target;$s.Arguments=$i.arguments;$s.WorkingDirectory=$i.cwd;$s.Description='Kotor Academy';$s.IconLocation=$i.target+',0';$s.Save()}"
    shell = Path(os.environ.get('SystemRoot', 'C:/Windows')) / 'System32/WindowsPowerShell/v1.0/powershell.exe'
    result = subprocess.run([str(shell), '-NoProfile', '-NonInteractive', '-WindowStyle', 'Hidden', '-Command',
                             "$ErrorActionPreference='Stop';" + script], input=json.dumps(requests),
                            text=True, capture_output=True, creationflags=subprocess.CREATE_NO_WINDOW, timeout=30)
    if result.returncode:
        raise Refused('Windows shell-link generation failed: ' + result.stderr[-1000:])
    output = copy.deepcopy(spec)
    output['owned_shortcuts'] = []
    planned_names = {r['target'] for r in planned}
    retired_links = [r['target'] for r in previous.values() if r.get('shortcut_path') and r['target'] not in planned_names]
    output['retirements'] = list(output.get('retirements', [])) + retired_links
    for row, request in zip(planned, requests):
        src = Path(request['path'])
        sha = digest(src)
        dst = store / sha
        if not dst.exists():
            with src.open('rb') as inp, dst.open('xb') as out:
                shutil.copyfileobj(inp, out)
        if digest(dst) != sha:
            raise Refused('Shortcut object changed after generation')
        entry = {k: v for k, v in row.items() if k != 'arguments'} | dict(sha256=sha, bytes=src.stat().st_size)
        output['files'].append(entry)
        output['owned_shortcuts'].append(entry)
    return output
