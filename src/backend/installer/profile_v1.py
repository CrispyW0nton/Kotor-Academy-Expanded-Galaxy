"""Read-only Steam discovery, exact image admission and mod-state refusal."""
import os
from pathlib import Path
import re
import struct

from installer.common_v1 import Refused, contained, digest, no_links, relative, state

SUPPORTED_EXE = '306f3cf9c45b8d9a086afe10964a3512fc202477d7f8398511b297550990ae51'
SUPPORTED_EXE_BYTES = 6588416
TSLRCM_URL = 'https://deadlystream.com/files/file/578-tsl-restored-content-mod/'


def parse_vdf(text):
    tokens = re.findall(r'"(?:\\.|[^"\\])*"|[{}]|[^\s{}"]+', re.sub(r'//[^\r\n]*', '', text))
    cursor = 0
    def word(token):
        if token[:1] == '"':
            return re.sub(r'\\([\\"])', r'\1', token[1:-1])
        return token
    def group(nested=False):
        nonlocal cursor
        result = {}
        while cursor < len(tokens):
            key = tokens[cursor]
            cursor += 1
            if key == '}':
                if not nested:
                    raise Refused('Unexpected VDF closing brace')
                return result
            if key == '{' or cursor == len(tokens):
                raise Refused('Malformed VDF')
            value = tokens[cursor]
            cursor += 1
            key = word(key)
            if key in result:
                raise Refused('Duplicate VDF key')
            if value == '{':
                result[key] = group(True)
            elif value == '}':
                raise Refused('Missing VDF value')
            else:
                result[key] = word(value)
        if nested:
            raise Refused('Unclosed VDF group')
        return result
    return group()


def default_steam_roots():
    roots = []
    if os.name == 'nt':
        import winreg
        for hive, key, value in ((winreg.HKEY_CURRENT_USER, r'Software\Valve\Steam', 'SteamPath'),
                                  (winreg.HKEY_LOCAL_MACHINE, r'SOFTWARE\WOW6432Node\Valve\Steam', 'InstallPath')):
            try:
                with winreg.OpenKey(hive, key) as handle:
                    roots.append(Path(winreg.QueryValueEx(handle, value)[0]))
            except OSError:
                pass
    return roots


def discover(steam_roots=None, *, appids=('208580', '6020', '1286830')):
    libraries = set()
    for root in steam_roots if steam_roots is not None else default_steam_roots():
        root = no_links(root).resolve()
        libraries.add(root)
        for vdf in (root / 'steamapps/libraryfolders.vdf', root / 'config/libraryfolders.vdf'):
            if vdf.is_file():
                if vdf.stat().st_size > 2 * 1024 * 1024:
                    raise Refused('Steam library metadata exceeds budget')
                rows = parse_vdf(vdf.read_text(encoding='utf-8-sig'))
                rows = rows.get('libraryfolders', rows.get('LibraryFolders', {}))
                for key, value in rows.items():
                    if key.isdecimal():
                        path = value.get('path') if isinstance(value, dict) else value
                        if path:
                            libraries.add(no_links(path).resolve())
    result = []
    for library in sorted(libraries):
        for appid in appids:
            manifest = library / f'steamapps/appmanifest_{appid}.acf'
            if not manifest.is_file():
                continue
            if manifest.stat().st_size > 2 * 1024 * 1024:
                raise Refused('Steam app metadata exceeds budget')
            data = parse_vdf(manifest.read_text(encoding='utf-8-sig')).get('AppState', {})
            if data.get('appid') != appid:
                raise Refused('Steam app manifest identity mismatch')
            folder = data.get('installdir', '')
            if len(relative(folder)) != 1:
                raise Refused('Unsafe Steam install directory')
            game = no_links(library / 'steamapps/common' / folder).resolve()
            if game.is_dir():
                result.append({'appid': appid, 'path': str(game), 'steam_library': str(library),
                               'hint_only': True})
    return result


def pe_machine(path):
    with Path(path).open('rb') as stream:
        if stream.read(2) != b'MZ':
            raise Refused('Not a PE executable')
        stream.seek(0x3c)
        value = stream.read(4)
        if len(value) != 4:
            raise Refused('Truncated PE header')
        offset = struct.unpack('<I', value)[0]
        if offset > 1024 * 1024:
            raise Refused('PE header offset exceeds budget')
        stream.seek(offset)
        header = stream.read(6)
        if len(header) != 6 or header[:4] != b'PE\0\0':
            raise Refused('Invalid PE signature')
        return struct.unpack('<H', header[4:])[0]


def inspect(game):
    game = no_links(game).resolve()
    exe = game / 'swkotor2.exe'
    image = state(exe)
    try:
        machine = pe_machine(exe)
    except (OSError, Refused):
        machine = None
    supported = (image == SUPPORTED_EXE and machine == 0x14c and exe.stat().st_size == SUPPORTED_EXE_BYTES)
    mods = []
    # Evidence is deliberately not labelled a detected version or compatibility.
    for label, path in (('TSLRCM/installer artifact (version unverified)', game / 'unins000.dat'),
                        ('modsync install history', game / '.modsync/install_session.json'),
                        ('Override content', game / 'Override'), ('native patch directory', game / 'patches')):
        if path.exists() and (path.is_file() or any(path.iterdir())):
            mods.append(label)
    workshop = game.parent.parent / 'workshop/content/208580'
    if workshop.exists() and any(workshop.iterdir()):
        mods.append('Steam Workshop content; version/options unverified')
    proxies = {p.name: digest(p) for p in game.glob('*.dll') if p.name.casefold() in
               ('dinput8.dll', 'opengl32.dll', 'dxgi.dll', 'd3d9.dll', 'kotorpatcher.dll')}
    from installer import tslrcm_v1
    try:
        tslrcm = tslrcm_v1.require_installation(game)
    except Refused as e:
        tslrcm = {'status': 'MISSING_OR_UNSUPPORTED', 'bundled': False, 'message': str(e)}
    return {'path': str(game), 'image_supported': supported, 'exe_sha256': image, 'machine': machine,
            'core_data_present': all((game / n).is_file() for n in ('chitin.key', 'dialog.tlk')),
            'mod_evidence': mods, 'proxy_dlls': proxies,
            'tslrcm': tslrcm,
            'prerequisites': [{'name': 'TSLRCM', 'url': TSLRCM_URL, 'bundled': False,
                               'required': True, 'detection': 'readme.rtf title and two exact script hashes'}],
            'message': 'Image recognized; complete base/DLL/mod profile still required' if supported else
                       'Unsupported swkotor2.exe. Only the exact qualified Steam PE32 image is supported; no game EXE is supplied.'}


def require_profile(game, jka, profile, *, installed_files=()):
    game = no_links(game).resolve()
    report = inspect(game)
    if not report['image_supported']:
        raise Refused(report['message'])
    if profile.get('id') != 'steam-k2-ja-en-v1' or profile.get('exe_sha256') != SUPPORTED_EXE:
        raise Refused('Unsupported release profile')
    if not profile.get('complete'):
        raise Refused('The clean Steam baseline/DLL/mod profile is not frozen. No install is allowed.')
    overlay = {r['target'][5:].casefold(): r['sha256'] for r in installed_files if r['target'].startswith('GAME/')}
    for row in profile['base_files']:
        if state(contained(game, row['path'])) != overlay.get(row['path'].casefold(), row['sha256']):
            raise Refused('Unsupported baseline/prerequisite: ' + row['path'])
    allowed = {r['path'].casefold() for r in profile['base_files']}
    allowed.update(r['target'][5:].casefold() for r in installed_files if r['target'].startswith('GAME/'))
    for folder in profile['closed_directories']:
        relative(folder)
        directory = no_links(Path(game) / folder)
        if directory.exists():
            for parent, dirs, files in os.walk(directory, followlinks=False):
                no_links(parent)
                for name in dirs:
                    no_links(Path(parent) / name)
                for name in files:
                    p = no_links(Path(parent) / name)
                    if p.relative_to(game).as_posix().casefold() not in allowed:
                        raise Refused('Unsupported extra mod file: ' + p.relative_to(game).as_posix())
    for name, expected in profile['dlls'].items():
        p = contained(game, name)
        expected = overlay.get(name.casefold(), expected)
        if state(p) != expected or (expected != 'absent' and pe_machine(p) != 0x14c):
            raise Refused('Unsupported loader/DLL: ' + name)
    if (game / '.modsync/install_session.json').exists():
        raise Refused('This tester profile does not support an inherited modsync pack; no third-party mods are bundled')
    workshop = game.parent.parent / 'workshop/content/208580'
    if workshop.exists() and any(workshop.iterdir()):
        raise Refused('Steam Workshop KOTOR II content is unsupported by this tester profile')
    base = no_links(jka).resolve() / 'GameData/base'
    archives = {r['path']: r for r in profile['jka_archives']}
    for p in base.glob('*.pk3'):
        if p.name not in archives:
            raise Refused('Extra Jedi Academy mod PK3 is unsupported: ' + p.name)
    for name, row in archives.items():
        p = contained(base, name)
        if state(p) != row['sha256'] or p.stat().st_size != row['bytes']:
            raise Refused('Unsupported/missing owned Jedi Academy archive: ' + name)
    return report


def require_games_closed():
    if os.name != 'nt':
        raise Refused('The tester profile requires Windows')
    import ctypes
    from ctypes import wintypes as w
    class Entry(ctypes.Structure):
        _fields_ = [('size', w.DWORD), ('usage', w.DWORD), ('pid', w.DWORD), ('heap', ctypes.c_size_t),
                    ('module', w.DWORD), ('threads', w.DWORD), ('parent', w.DWORD), ('priority', w.LONG),
                    ('flags', w.DWORD), ('name', w.WCHAR * 260)]
    k = ctypes.WinDLL('kernel32', use_last_error=True)
    k.CreateToolhelp32Snapshot.argtypes = [w.DWORD, w.DWORD]
    k.CreateToolhelp32Snapshot.restype = w.HANDLE
    k.Process32FirstW.argtypes = [w.HANDLE, ctypes.POINTER(Entry)]
    k.Process32NextW.argtypes = [w.HANDLE, ctypes.POINTER(Entry)]
    k.CloseHandle.argtypes = [w.HANDLE]
    handle = k.CreateToolhelp32Snapshot(2, 0)
    if handle == w.HANDLE(-1).value:
        raise Refused('Cannot inspect running games')
    try:
        entry = Entry()
        entry.size = ctypes.sizeof(entry)
        ok = k.Process32FirstW(handle, ctypes.byref(entry))
        if not ok:
            raise Refused('Cannot enumerate running games')
        while ok:
            name = entry.name.casefold()
            if name in ('swkotor2.exe', 'swkotor.exe', 'jasp.exe', 'jamp.exe', 'openjk_sp.x86.exe',
                        'openjk_sp.x86_64.exe', 'basilisk.exe', 'basilisklauncher.exe'):
                raise Refused('Close the running game/runtime before proceeding: ' + name)
            ok = k.Process32NextW(handle, ctypes.byref(entry))
    finally:
        k.CloseHandle(handle)
