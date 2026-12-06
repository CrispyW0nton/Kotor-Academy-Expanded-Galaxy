"""Kotor Academy Setup (beta): window front-end and command line for the direct engine; v019: Download and install; v020: kja-dl 0.4 download window lines; v021: engine v014 (KOTOR II originals without .modsync). v022: pack index refreshed when the release changes. v023: "Upscaled cutscenes" tick box; a missing upscaled-cutscene archive no longer stops the install (engine v015). v024: Install / Repair and Finish only refuse pack files from another release with a plain message. v025: Setup updates itself from the release (signed KJA_SETUP_LATEST.json), refuses to install when older than the release's minimum, and takes changed mod download pages from KJA_MOD_SOURCES.json (kja-dl v010)."""
import argparse, base64, glob, gzip, hashlib, json, os, queue, re, shutil, subprocess, sys, threading, time

import kja_direct_setup_v020c as engine  # v029i Dec 6 2026: engine v020c = v020b + the shortcut step bounded (GitHub #20), nothing else. v029a: v029a Dec 5 2026: engine v020b = v020 (compression while installing + movies stored once, NTFS) + own record before the launch check + plain non-NTFS line. v027k: v027k Dec 5 2026: engine v019b = v019 + rename retry + allocation-unit space check. v027h: v027h Dec 4 2026: Defender time-stamp fix (engine v019) + .NET check fix. v027g Dec 4 2026: originals from KOTORModSync's backup (v027f: GOG variant version + hashed GOG rows)
import kja_direct_update_v010q as updater  # v029c: v010q on engine v015q (Setup's record before the launch check) + refusals that say what to do. v027h: its engine is kja_direct_setup_v015p (v015 + the time-stamp fix)
from pathlib import Path
import kja_usermods_v003 as usermods  # v027a Dec 4 2026: AUTOMERGE engine (lane cj_d8b0f59685d94a1b92f9) on BUILTINMODS v002
import kja_k1_choose_v002 as k1choose  # v027c Dec 4 2026: K1AUTO53 v002 list (k1_selection_v002 + resolver v002; v027b used v001)

FROZEN = getattr(sys, 'frozen', False)
HERE = os.path.dirname(os.path.abspath(sys.executable if FROZEN else __file__))
BG, PANEL, GOLD, TEXT, DIM = '#101216', '#1a1d23', '#d4af37', '#e6e1d3', '#8d8a80'
ROLES = (('k1', 'KOTOR I folder'), ('k2', 'KOTOR II folder'), ('ja', 'Jedi Academy folder'),
         ('swtor', 'Star Wars: The Old Republic folder'), ('originals', 'Downloaded mod archives'),
         ('dest', 'Install Kotor Academy to'))

if os.name == 'nt':
    class QuietPopen(subprocess.Popen):
        def __init__(self, *a, **k):
            k.setdefault('creationflags', 0x08000000)
            super().__init__(*a, **k)
    subprocess.Popen = QuietPopen


def steam_libraries():
    found = []
    try:
        import winreg
        for hive, key, value in ((winreg.HKEY_CURRENT_USER, r'Software\Valve\Steam', 'SteamPath'),
                                 (winreg.HKEY_LOCAL_MACHINE, r'SOFTWARE\WOW6432Node\Valve\Steam', 'InstallPath')):
            try:
                with winreg.OpenKey(hive, key) as k:
                    found.append(winreg.QueryValueEx(k, value)[0])
            except OSError:
                pass
    except ImportError:
        pass
    libs = []
    for root in found:
        libs.append(root)
        try:
            with open(os.path.join(root, 'steamapps', 'libraryfolders.vdf'), encoding='utf-8', errors='replace') as f:
                libs += [m.group(1).replace('\\\\', '\\') for m in re.finditer(r'"path"\s+"([^"]+)"', f.read())]
        except OSError:
            pass
    seen, out = set(), []
    for lib in libs:
        key = os.path.normcase(os.path.abspath(lib))
        if key not in seen:
            seen.add(key)
            out.append(os.path.abspath(lib))
    return out


WORKSHOP_APP = '208580'   # v029b: KOTOR II (KOTOR I has no Steam Workshop)
WORKSHOP_PAGE = 'https://steamcommunity.com/my/myworkshopfiles/?appid=208580&browsefilter=mysubscriptions'
WORKSHOP_REFUSE = True   # v029d: True = install buttons refuse while items are found (director 08:58); False = a notice only
WORKSHOP_BLOCKS = ('download', 'install', 'finish', 'update') if WORKSHOP_REFUSE else ()


def workshop_items():
    """v029b: downloaded KOTOR II Steam Workshop items (item folders that hold files) in every Steam library. Steam loads them
    into the KOTOR II game Kotor Academy runs through. Only folder names are read; nothing is changed or deleted."""
    items = []
    test = os.environ.get('KJA_SETUP_TEST_WORKSHOP_LIBS')   # rehearsal only: the click-through's fake Steam library
    for lib in (test.split(';') if test else steam_libraries()):
        base = os.path.join(lib, 'steamapps', 'workshop', 'content', WORKSHOP_APP)
        try:
            names = sorted(os.listdir(base))
        except OSError:
            continue
        for name in names:
            folder = os.path.join(base, name)
            try:
                if os.path.isdir(folder) and any(files for _, _, files in os.walk(folder)):
                    items.append(folder)
            except OSError:
                continue
    return items


def workshop_text(items):
    ids = ', '.join(os.path.basename(p) for p in items[:12]) + (' and %d more' % (len(items) - 12) if len(items) > 12 else '')
    return ('Steam Workshop mods for KOTOR II are installed (%d item%s: %s). Kotor Academy runs through Steam\'s KOTOR II, so '
            'Steam loads these mods into it, and they can break Kotor Academy. Unsubscribe from them in Steam (Open my '
            'subscriptions), start Steam once so it removes them, then press Check again. Setup does not change or delete your '
            'Workshop files.' % (len(items), '' if len(items) == 1 else 's', ids))


GOG_NAMES = (('k2', 'knights of the old republic ii'), ('k1', 'knights of the old republic'), ('ja', 'jedi academy'))


def gog_games():
    """v026: GOG installs from the registry: {role: folder}. KOTOR II is matched before KOTOR I (its name contains KOTOR I's)."""
    out = {}
    try:
        import winreg
    except ImportError:
        return out
    for base in (r'SOFTWARE\WOW6432Node\GOG.com\Games', r'SOFTWARE\GOG.com\Games'):
        try:
            parent = winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, base)
        except OSError:
            continue
        with parent:
            for number in range(min(winreg.QueryInfoKey(parent)[0], 2048)):
                try:
                    with winreg.OpenKey(parent, winreg.EnumKey(parent, number)) as entry:
                        name = str(winreg.QueryValueEx(entry, 'gameName')[0]).casefold()
                        path = str(winreg.QueryValueEx(entry, 'path')[0]).strip().strip('"')
                except OSError:
                    continue
                for role, words in GOG_NAMES:
                    if words in name:
                        out.setdefault(role, path)
                        break
    return out


def is_gog(folder):
    """v026: GOG game folders carry goggame-<id>.info files; Steam folders do not."""
    try:
        return bool(folder) and any(n.casefold().startswith('goggame-') and n.casefold().endswith('.info') for n in os.listdir(folder))
    except OSError:
        return False


def gog_variant():
    """v026: the release's GOG variant file, if this release has one (beside the manifest or the packs)."""
    for folder in (HERE, pack_folder() or HERE):
        p = os.path.join(folder, 'KJA_GOG_VARIANT.json')
        if os.path.isfile(p):
            return p
    return None


def swtor_registry():
    out = []
    try:
        import winreg
        for hive in (winreg.HKEY_LOCAL_MACHINE, winreg.HKEY_CURRENT_USER):
            for view in (winreg.KEY_WOW64_32KEY, winreg.KEY_WOW64_64KEY):
                try:
                    with winreg.OpenKey(hive, r'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall', 0,
                                        winreg.KEY_READ | view) as parent:
                        for number in range(min(winreg.QueryInfoKey(parent)[0], 4096)):
                            try:
                                with winreg.OpenKey(parent, winreg.EnumKey(parent, number)) as entry:
                                    title = winreg.QueryValueEx(entry, 'DisplayName')[0]
                                    if re.sub(r'[^a-z0-9]', '', str(title).casefold()) == 'starwarstheoldrepublic':
                                        out.append(str(winreg.QueryValueEx(entry, 'InstallLocation')[0]).strip().strip('"'))
                            except OSError:
                                continue
                except OSError:
                    continue
    except ImportError:
        pass
    return out


def detect():
    common = [os.path.join(lib, 'steamapps', 'common') for lib in steam_libraries()]
    want = {'k1': (('swkotor',), 'swkotor.exe'), 'k2': (('Knights of the Old Republic II',), 'swkotor2.exe'),
            'ja': (('Jedi Academy',), os.path.join('GameData', 'jasp.exe')),
            'swtor': (('Star Wars - The Old Republic',), os.path.join('swtor', 'retailclient', 'swtor.exe'))}
    result = {}
    for role, (names, marker) in want.items():
        places = [os.path.join(c, n) for c in common for n in names]
        if role == 'swtor':
            places += swtor_registry() + [r'C:\Program Files (x86)\Electronic Arts\BioWare\Star Wars - The Old Republic']
        places += [p for r, p in gog_games().items() if r == role]          # v026: GOG after Steam
        for place in places:
            if place and os.path.isfile(os.path.join(place, marker)):
                result[role] = place
                break
    best, room = None, 0
    for letter in 'CDEFGHIJKLMNOPQRSTUVWXYZ':
        try:
            free = shutil.disk_usage(letter + ':\\').free
        except OSError:
            continue
        if free > room:
            best, room = letter, free
    result['dest'] = last_install() or found_install() or (best or 'C') + r':\KotorAcademy'
    result['originals'] = os.path.join(HERE, 'originals')
    return result


def memory_file():
    return os.path.join(os.environ.get('LOCALAPPDATA') or os.path.expanduser('~'), 'KotorAcademy', 'setup.json')


def last_install():
    try:
        with open(memory_file(), encoding='utf-8') as f:
            dest = json.load(f).get('dest')
    except (OSError, ValueError):
        return None
    # v027k: a stopped install counts too (the folder is remembered when an install starts)
    # (a remembered folder is never the parent of an install: run_engine refuses that before it remembers anything)
    return dest if dest and (is_install(dest) or (os.path.isdir(dest) and not child_install(dest))) else None


def is_install(folder):
    # v027k: a finished install (.kja-setup/installed.json) or one that stopped part-way (.kja-setup-work), with its game folder
    return (os.path.isdir(os.path.join(folder, 'game')) and
            (os.path.isfile(os.path.join(folder, '.kja-setup', 'installed.json')) or os.path.isdir(os.path.join(folder, '.kja-setup-work'))))


def child_install(folder):
    # v027k: an install one folder below `folder` (for example F:\KotorAcademy\Install), when `folder` itself is not one
    if not folder or is_install(folder):
        return None
    try:
        children = sorted(e.path for e in os.scandir(folder) if e.is_dir() and not e.name.startswith('.'))
    except OSError:
        return None
    return next((os.path.normpath(c) for c in children if is_install(c)), None)


def found_install():
    # v027k: nothing remembered (Setup v32 and older remembered only finished installs): look beside Setup and in X:\KotorAcademy
    places = [HERE] + [letter + r':\KotorAcademy' for letter in 'CDEFGHIJKLMNOPQRSTUVWXYZ']
    for place in places:
        try:
            if not os.path.isdir(place):
                continue
        except OSError:
            continue
        if is_install(place):
            return place
        inner = child_install(place)
        if inner:
            return inner
    return None


def remember(dest):
    try:
        os.makedirs(os.path.dirname(memory_file()), exist_ok=True)
        with open(memory_file(), 'w', encoding='utf-8') as f:
            json.dump({'dest': os.path.abspath(dest)}, f)
    except OSError:
        pass


def update_folder():
    folder = os.path.join(HERE, 'update')
    return folder if os.path.isfile(os.path.join(folder, 'update-manifest-v2.json')) else None


def update_version():
    try:
        with open(os.path.join(update_folder(), 'update-manifest-v2.json'), encoding='utf-8') as f:
            return str(json.load(f).get('version') or '')
    except (OSError, ValueError, TypeError):
        return ''


def _desktop_folders(root):
    folder = os.path.join(root, 'shared', 'Microsoft.WindowsDesktop.App')
    try:
        return {n for n in os.listdir(folder) if os.path.isdir(os.path.join(folder, n)) and n[:1].isdigit()}
    except OSError:
        return set()


def dotnet_desktop_versions():
    """v027h: Microsoft.WindowsDesktop.App versions on this PC, {'x64': set, 'x86': set}. x64 is what the launcher needs; looks where
    its .NET host looks (DOTNET_ROOT_X64 / DOTNET_ROOT, the registered x64 InstallLocation, Program Files) + the installers' version list."""
    x64, x86 = set(), set()
    roots = [os.environ.get('DOTNET_ROOT_X64') or '', os.environ.get('DOTNET_ROOT') or '']
    try:
        import winreg
        for view in (winreg.KEY_WOW64_32KEY, winreg.KEY_WOW64_64KEY):
            try:
                with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r'SOFTWARE\dotnet\Setup\InstalledVersions\x64', 0,
                                    winreg.KEY_READ | view) as key:
                    roots.append(str(winreg.QueryValueEx(key, 'InstallLocation')[0]))
            except OSError:
                pass
            try:
                with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE,
                                    r'SOFTWARE\dotnet\Setup\InstalledVersions\x64\sharedfx\Microsoft.WindowsDesktop.App', 0,
                                    winreg.KEY_READ | view) as key:
                    i = 0
                    while True:
                        try:
                            name = winreg.EnumValue(key, i)[0]
                        except OSError:
                            break
                        if name[:1].isdigit():
                            x64.add(name)
                        i += 1
            except OSError:
                pass
    except ImportError:
        pass
    roots.append(os.path.join(os.environ.get('ProgramW6432') or os.environ.get('ProgramFiles') or r'C:\Program Files', 'dotnet'))
    for root in roots:
        if root:
            x64 |= _desktop_folders(root)
    x86 |= _desktop_folders(os.path.join(os.environ.get('ProgramFiles(x86)') or r'C:\Program Files (x86)', 'dotnet'))
    return {'x64': x64, 'x86': x86}


def _vkey(v):
    return [int(p) if p.isdigit() else 0 for p in re.split(r'[.-]', v)[:3]]


def dotnet_summary(found=None):
    found = found or dotnet_desktop_versions()
    return ' | '.join('%s: %s' % (arch, ', '.join(sorted(found[arch], key=_vkey)) or 'none') for arch in ('x64', 'x86'))


def dotnet_desktop9():
    return any(v.startswith('9.') for v in dotnet_desktop_versions()['x64'])


def dotnet_note():
    """None when the launcher's runtime (.NET 9 Desktop Runtime x64) is there, else the text Setup shows."""
    found = dotnet_desktop_versions()
    if any(v.startswith('9.') for v in found['x64']):
        return None
    have = []
    if found['x64']:
        have.append('.NET Desktop Runtime ' + ', '.join(sorted(found['x64'], key=_vkey)) + ' (x64)')
    if found['x86']:
        have.append(', '.join(sorted(found['x86'], key=_vkey)) + ' (x86 - the launcher needs x64)')
    return ('The Kotor Academy launcher needs Microsoft .NET 9 Desktop Runtime (x64). Found on this PC: %s. '
            'A newer .NET (10) does not replace .NET 9 - they install side by side. Get ".NET Desktop Runtime 9 (x64)" from '
            'https://dotnet.microsoft.com/download/dotnet/9.0 before you press Play.' % ('; '.join(have) or 'no .NET Desktop Runtime'))


def manifest_path():
    # Either the Setup folder layout (manifest/, packs/, tools/) or every release file in one flat folder.
    rows = sorted(glob.glob(os.path.join(HERE, 'manifest', '*.json.gz'))) or sorted(glob.glob(os.path.join(HERE, 'KJA_*.json.gz')))
    return rows[-1] if rows else None


def pack_folder():
    folder = os.path.join(HERE, 'packs')
    if os.path.isfile(os.path.join(folder, 'INDEX.json')):
        return folder
    flat = os.path.join(HERE, 'KJA_PACK_INDEX.json')
    if os.path.isfile(flat):
        try:
            index = os.path.join(HERE, 'INDEX.json')
            # v022: refresh the index when the release's pack index changed (a Setup folder from an earlier installer keeps
            # its old INDEX.json, which points at the old packs).
            if not os.path.isfile(index) or open(index, 'rb').read() != open(flat, 'rb').read():
                shutil.copyfile(flat, index)
            return HERE
        except OSError:
            pass
    return HERE if os.path.isfile(os.path.join(HERE, 'INDEX.json')) else folder


def stale_packs():
    """v024: KJA_PACK_*.zip files beside Setup whose size differs from this release's pack index (an earlier release's pack, or a
    partial copy). Install / Repair reads packs without downloading, so such a file used to stop the install with a KeyError."""
    try:
        folder = pack_folder()
        parts = json.load(open(os.path.join(folder, 'INDEX.json'), encoding='utf-8')).get('parts') or {}
    except (OSError, ValueError, TypeError, AttributeError):
        return []
    bad = []
    for name, part in sorted(parts.items()):
        path = os.path.join(folder, name)
        if os.path.isfile(path) and part.get('bytes') and os.path.getsize(path) != part['bytes']:
            bad.append(name)
    return bad


def tools_folder():
    folder = os.path.join(HERE, 'tools')
    packed = os.path.join(HERE, 'KJA-tools.zip')
    if not os.path.isfile(os.path.join(folder, '7z.exe')) and os.path.isfile(packed):
        try:
            import zipfile
            with zipfile.ZipFile(packed) as z:
                for name in z.namelist():
                    if re.fullmatch(r'tools/[A-Za-z0-9_.\- ]{1,60}', name):
                        z.extract(name, HERE)
        except (OSError, ValueError, zipfile.BadZipFile):
            pass
    return folder


def own_archives():
    # Our own archives (no download page) come as one bundle with the release; unpack it once beside Setup.
    folder = os.path.join(HERE, 'kja_archives')
    packed = os.path.join(HERE, 'KJA-own-archives.zip')
    if os.path.isfile(packed) and not os.path.isfile(os.path.join(folder, '.complete')):
        try:
            import zipfile
            os.makedirs(folder, exist_ok=True)
            with zipfile.ZipFile(packed) as z:
                for info in z.infolist():
                    name = info.filename
                    if info.is_dir() or '/' in name or chr(92) in name or name in ('', '.', '..') or ':' in name:
                        continue
                    with z.open(info) as source, open(os.path.join(folder, name), 'wb') as target:
                        shutil.copyfileobj(source, target, 1 << 20)
            open(os.path.join(folder, '.complete'), 'w').close()
        except (OSError, ValueError, zipfile.BadZipFile):
            pass
    return folder


def original_folders(chosen):
    rows, seen = [], set()
    for folder in (chosen, own_archives(), HERE):
        key = os.path.normcase(os.path.abspath(folder)) if folder else ''
        if key and key not in seen and os.path.isdir(folder):
            seen.add(key)
            rows.append(folder)
    return rows or [chosen]


REPO = 'CrispyW0nton/Kotor-Academy-Expanded-Galaxy'
UA = {'User-Agent': 'KotorAcademySetup/0.2', 'Accept': 'application/vnd.github+json'}
GOG_FILES = re.compile(r'KJA_GOG_VARIANT\.json|KJA_PACK_gog_[0-9a-f]{8}\.zip')   # v027f: downloaded only for a GOG KOTOR II
OURS = re.compile(r'(KJA_PACK_[A-Z]\d{3}\.zip|KJA_PACK_INDEX\.json|KJA_live-[A-Za-z0-9._-]+\.json\.gz|KJA-own-archives\.zip|KJA-tools\.zip|SHA256SUMS_[A-Za-z0-9._-]+\.txt)')


SETUP_VERSION = 37   # v029i (Dec 6 2026): = v029e + engine v020c (the shortcut step stops after 25 s and Setup carries on to READY TO PLAY, the kept Setup copy and the K1 choices; GitHub #20). v029e (Dec 5 2026): = v029d + Full / Lite preset (Lite unticks the upscaled cutscenes). v029d (Dec 5 2026): = v029c renumbered (the record repair alone is v35) + Workshop switch. v029c (Dec 5 2026): + repairs an install whose launcher update was closed during its launch check; the update helper writes Setup's record before the check. v029b (Dec 5 2026): + Steam Workshop check (refuses install while KOTOR II items are found). v029a (Dec 5 2026): = Setup v34 (v027p) + compression while installing (engine v020b). v027p (Dec 5 2026): = v027o + stops (changes nothing, names both) when the launcher's record is neither Setup's own list nor installed.json. v027o (Dec 5 2026): = v027n + when the launcher's record and installed.json disagree and the launcher's record names Setup's own list, Setup uses its own list (a stopped finish step). v027n (Dec 5 2026): = v027m + true wording for files only an update brought, those files named after an incomplete repair, a root copy <install>/KJA-Setup.exe refreshed too. v027m (Dec 5 2026): = v027l + Install / Repair and Finish on an updated install use the install's own file list (never put back older files) + the launcher's kept Setup copy refreshed when Setup is current. v027l (Dec 5 2026): = v027k (v33) with the v0.2.12 built-in mods list pinned at build time, nothing else. v027k (Dec 5 2026): install folder remembered from the first run, never the parent of an install, engine v019b; v027j = v32: Mods... on a folder without an install explains it and lets the player pick the install (was a raw WinError 2); v027i = v31: kja-dl 0.1.11
LATEST, SOURCES = 'KJA_SETUP_LATEST.json', 'KJA_MOD_SOURCES.json'
RELEASE_KEY_SPKI = 'MIIBojANBgkqhkiG9w0BAQEFAAOCAY8AMIIBigKCAYEAqoi2U60fd6KqXg+2ElCND8NCWmZeKQYO2EyjrIGMoAi8euqrgjHWuGaDcTJYHWzhse25j2JOo9EGYFoodxdKs4nztCoV3j7QlaPAVOs4hBJOrZ3nfJ/dhx6UWrYFZClAedIzW7btEXYxlfRcX9N138TyEkr6vF71H03ooip7YJF4TVvarfb4+Zjql/pEja/tKLNjQFE/ypv54yZ9x9vZBSnglmLNrx53866D230L1+ZKkokdWbeYr1z7q7XLHtCMyc06aGjKR9hqttbTKcCauGwLQiCKdFMDYa4LIiyFU57hjrzJ6d08uTeuQiwzPzBfTnQUIaN6G8E4fw+vOCmKadiQmnO6R1sg5+g1fNGdHMHTHOymyP9TlJDGHrGY/4iCC6//EnmtTh8FpSR5yLcerlrFG0RDCtEeujDka2vejmtLrO6PWMYEFdnRLtK1O/LBVkedE3/eLxwwIS9i2sLk3Ppsc3Ro9KBQfWn7y0ufgNLN0KpE77mN9SUNI8AwjX7bAgMBAAE='   # trust_v002/release_service_v001.json (fc239d1b...)
SETUP_INFO = {}
RELEASES_PAGE = 'https://github.com/%s/releases/latest' % REPO


def own_version():
    try:
        return int(os.environ.get('KJA_SETUP_TEST_VERSION') or SETUP_VERSION)
    except ValueError:
        return SETUP_VERSION


def clean_env():
    """the environment for a Setup this one starts: test switches are never passed on"""
    return {k: v for k, v in os.environ.items() if not k.startswith('KJA_SETUP_TEST_')}


TLS_PATH = []   # v027d: the certificate stores the last successful fetch used ('windows' or 'bundled roots')


def _tls_context(bundled):
    """Windows certificate store; with bundled=True also the Mozilla root list shipped inside Setup (certifi). Verification and host
    name checks stay on in every case. Test switch KJA_SETUP_TEST_EMPTY_STORE starts from a store with no roots at all, so a test
    proves the bundled list alone is enough."""
    import ssl
    if os.environ.get('KJA_SETUP_TEST_EMPTY_STORE'):
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    else:
        ctx = ssl.create_default_context()
    if bundled:
        import certifi
        ctx.load_verify_locations(certifi.where())
    return ctx


def _certificate_error(error):
    import ssl
    return isinstance(error, ssl.SSLCertVerificationError) or isinstance(getattr(error, 'reason', None), ssl.SSLCertVerificationError)


def fetch(url, binary=False):
    """v027d (Discord case-88c31782a8: CERTIFICATE_VERIFY_FAILED, 'unable to get local issuer certificate'): Windows adds most root
    certificates only when a browser first needs them, so a PC that never opened github.com in Edge / Chrome can lack the root that
    Python checks against. First try the Windows store; on a certificate failure (only that), try again with the Windows store plus
    the bundled Mozilla root list. Never without verification."""
    import urllib.request
    for bundled in (False, True):
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=60, context=_tls_context(bundled)) as r:
                data = r.read()
            break
        except Exception as error:
            if bundled or not _certificate_error(error):
                raise
            print('Secure connection: Windows could not confirm the certificate of %s; checking it with the root list in Setup.'
                  % url.split('/')[2])
    path = 'bundled roots' if bundled else 'windows'
    if TLS_PATH[-1:] != [path]:
        TLS_PATH.append(path)
        if bundled:
            print('Secure connection confirmed with the root list in Setup.')
    return data if binary else json.loads(data)


def net_check(argv):
    """v027d: 'KJA-Setup.exe net-check [out.txt]': reach the release and its signed Setup version file; writes the result and the
    certificate path used (default KJA_NET_CHECK.txt beside Setup). For support: a player can run it and send the file."""
    out = argv[0] if argv else os.path.join(HERE, 'KJA_NET_CHECK.txt')
    info, reason = setup_check()
    lines = [time.strftime('%Y-%m-%d %H:%M:%S') + ' Kotor Academy Setup v%d net-check' % SETUP_VERSION,
             ('release %s reached; Setup version file signed, setup_version %d' % (info['tag'], info['setup_version'])) if info
             else 'release NOT reached: ' + reason,
             'certificate path: ' + (' then '.join(TLS_PATH) or 'none'),
             '.NET Desktop Runtime ' + dotnet_summary()]
    with open(out, 'w', encoding='utf-8') as f:
        f.write(chr(10).join(lines) + chr(10))
    return 0 if info else 1


def full_release():
    """The newest published release that carries a full install set (KJA_PACK_INDEX.json)."""
    for rel in fetch(os.environ.get('KJA_SETUP_TEST_RELEASES') or 'https://api.github.com/repos/%s/releases?per_page=30' % REPO):
        if rel.get('draft') or rel.get('prerelease'):
            continue
        names = {a['name']: a for a in rel.get('assets', [])}
        if 'KJA_PACK_INDEX.json' in names:
            return rel['tag_name'], names
    raise SystemExit('No full install set found on the Kotor Academy releases page. Check your internet connection.')


def setup_check():
    """v025: (info, reason). info = the release's KJA_SETUP_LATEST.json after its signature checked out (plus 'tag' and 'assets'),
    or None and the reason it could not be checked."""
    try:
        tag, assets = full_release()
        if LATEST not in assets or LATEST + '.sig' not in assets:
            return None, 'the release has no Setup version file yet'
        data = fetch(assets[LATEST]['browser_download_url'], binary=True)
        sig = fetch(assets[LATEST + '.sig']['browser_download_url'], binary=True)
    except SystemExit as stop:
        return None, str(stop.code)
    except Exception as error:
        return None, 'no connection (%s)' % type(error).__name__
    n, e = updater.spki_numbers(base64.b64decode(RELEASE_KEY_SPKI))
    if not updater.rsa_verify(data, sig, n, e):
        return None, 'its version file is not signed with the Kotor Academy release key'
    try:
        info = json.loads(data.decode('utf-8'))
        info['setup_version'], info['min_setup_version'] = int(info['setup_version']), int(info['min_setup_version'])
        info['bytes'], info['sha256'] = int(info['bytes']), str(info['sha256']).lower()
    except (ValueError, KeyError, TypeError, UnicodeDecodeError):
        return None, 'its version file is unreadable'
    info['tag'], info['assets'] = tag, assets
    SETUP_INFO.clear()
    SETUP_INFO.update(info)
    return info, ''


def fetch_setup(info, sink):
    """v025: the release's Setup beside this one as KJA-Setup.new.exe, after its size and SHA-256 match the signed version file."""
    name = info.get('name') or 'KJA-Setup.exe'
    asset = info['assets'].get(name)
    if not asset:
        raise SystemExit('The release has no %s.' % name)
    sink('Downloading the current Setup (v%d, %.1f MB)\n' % (info['setup_version'], info['bytes'] / 1e6))
    data = fetch(asset['browser_download_url'], binary=True)
    if len(data) != info['bytes'] or hashlib.sha256(data).hexdigest() != info['sha256']:
        raise SystemExit('The downloaded Setup does not match the signed version file. Nothing was changed.')
    new = os.path.join(HERE, 'KJA-Setup.new.exe')
    with open(new, 'wb') as f:
        f.write(data)
    return new


def finish_self_update(argv):
    """v025: 'KJA-Setup.new.exe setup-self-update <old exe> <old pid>': wait for the old Setup to close, copy this file over it,
    start it. The started Setup removes KJA-Setup.new.exe (a byte-identical copy of itself)."""
    target, pid = argv[0], int(argv[1])
    if os.name == 'nt':
        import ctypes
        handle = ctypes.windll.kernel32.OpenProcess(0x00100000, False, pid)   # SYNCHRONIZE
        if handle:
            ctypes.windll.kernel32.WaitForSingleObject(handle, 60000)
            ctypes.windll.kernel32.CloseHandle(handle)
    for _ in range(60):
        try:
            shutil.copyfile(sys.executable, target + '.part')
            os.replace(target + '.part', target)
            break
        except OSError:
            time.sleep(1)
    else:
        return 9
    subprocess.Popen([target], cwd=os.path.dirname(target), env=clean_env())
    return 0


def drop_update_copy():
    """v025: after a self-update, KJA-Setup.new.exe beside this Setup is the same file as this one: remove it."""
    new = os.path.join(HERE, 'KJA-Setup.new.exe')
    if not FROZEN or os.path.normcase(sys.executable) == os.path.normcase(new) or not os.path.isfile(new):
        return
    try:
        if os.path.getsize(new) == os.path.getsize(sys.executable) and engine.sha_file(new) == engine.sha_file(sys.executable):
            os.remove(new)
    except OSError:
        pass


def mod_sources(assets, sink):
    """v025: mod download pages that changed after the build, from KJA_MOD_SOURCES.json on the release; used only when its SHA-256
    is the one in the signed Setup version file."""
    if not SETUP_INFO:
        setup_check()
    want = (SETUP_INFO.get('mod_sources_sha256') or '').lower()
    if not want or SOURCES not in assets:
        return {}
    try:
        data = fetch(assets[SOURCES]['browser_download_url'], binary=True)
    except Exception as error:
        sink('Mod source list not read (%s): the pages in the build are used.\n' % type(error).__name__)
        return {}
    if hashlib.sha256(data).hexdigest() != want:
        sink('Mod source list does not match the signed version file: the pages in the build are used.\n')
        return {}
    rows = json.loads(data.decode('utf-8')).get('sources') or {}
    sink('Mod source list: %d download page(s) changed since the build\n' % len(rows))
    return rows


def downloader():
    for folder in (getattr(sys, '_MEIPASS', ''), HERE, os.path.join(HERE, 'tools')):
        if folder and os.path.isfile(os.path.join(folder, 'kja-dl.exe')):
            return os.path.join(folder, 'kja-dl.exe')
    raise SystemExit('kja-dl.exe (the downloader) is missing next to Setup.')


def run_downloader(rows, dest, sink, label):
    """rows: [{name, sha256, bytes, page}]. Returns (verified, missing names)."""
    os.makedirs(dest, exist_ok=True)
    work = os.path.join(HERE, 'kja_download_work'); os.makedirs(work, exist_ok=True)
    listfile, report = os.path.join(work, label + '_list.json'), os.path.join(work, label + '_report.json')
    with open(listfile, 'w', encoding='utf-8') as f:
        json.dump(rows, f)
    proc = subprocess.Popen([downloader(), '--list', listfile, '--dest', os.path.abspath(dest), '--report', report, '--json'],
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding='utf-8', errors='replace')
    total, done, last = len([r for r in rows if str(r.get('page', '')).startswith('http')]), 0, 0
    for line in proc.stdout:
        try:
            ev = json.loads(line)
        except ValueError:
            continue
        kind, name = ev.get('event'), ev.get('name') or ''
        if kind == 'verified':
            done += 1
            sink('%s  [%d/%d] %s%s\n' % (time.strftime('%H:%M:%S'), done, total, name, ' (already here)' if ev.get('reason') == 'already present' else ''))
        elif kind == 'window-open':
            sink('%s  A download window has opened. Files that need your click wait there: sign in to Nexus Mods once (a free account '
                 'is fine), then press Slow download for each. Automatic downloads continue meanwhile.\n' % time.strftime('%H:%M:%S'))
        elif kind == 'needs-click':
            sink('%s  added to the download window (needs your click): %s\n' % (time.strftime('%H:%M:%S'), name))
            row = next((r for r in rows if r.get('name') == name), None)
            here = os.path.join(dest, name)
            try:   # v027k: a same-named file that is not the build's (another program wrote it, or a browser download did not finish)
                if row and os.path.isfile(here) and os.path.getsize(here) != row.get('bytes'):
                    sink('%s  Note: %s in the download folder is a different file (%s bytes; the right one is %s bytes). Setup never '
                         'keeps a file that does not match, so it asks for it again. This happens when a browser download into that '
                         'folder did not finish, or another program changed the file.\n'
                         % (time.strftime('%H:%M:%S'), name, format(os.path.getsize(here), ','), format(row.get('bytes'), ',')))
            except (OSError, TypeError, ValueError):
                pass
        elif kind == 'waiting-for-clicks':
            sink('%s  Automatic downloads are done. Waiting for you: %s file(s) need your click in the download window. '
                 'Setup continues by itself when they are in.\n' % (time.strftime('%H:%M:%S'), ev.get('missing') or '?'))
        elif kind == 'failed':
            sink('%s  NOT downloaded: %s (%s)\n' % (time.strftime('%H:%M:%S'), name, ev.get('reason') or ''))
        elif kind == 'progress' and time.time() - last > 20:
            last = time.time()
            got, size = ev.get('bytes') or 0, ev.get('total') or 0
            sink('%s  downloading %s  %.0f / %.0f MB\n' % (time.strftime('%H:%M:%S'), name, got / 1048576, size / 1048576))   # v027k: Windows' MB
    proc.wait()
    try:
        missing = [r['name'] for r in json.load(open(report, encoding='utf-8')).get('missing', [])]
    except (OSError, ValueError):
        missing = [] if proc.returncode == 0 else ['(no report)']
    return done, missing


def download_all(values, sink):
    """Our release files beside Setup, then every mod archive into the chosen folder."""
    tag, assets = full_release()
    sink('%s Kotor Academy release %s\n' % (time.strftime('%Y-%m-%d %H:%M:%S'), tag))
    sums_name = [n for n in assets if n.startswith('SHA256SUMS_')]
    if not sums_name:
        raise SystemExit('The release has no checksum list.')
    sums = {}
    for line in fetch(assets[sums_name[0]]['browser_download_url'], binary=True).decode('utf-8', 'replace').splitlines():
        part = line.split('  ', 1)
        if len(part) == 2:
            sums[part[1].strip()] = part[0].strip()
    ours = [{'name': n, 'sha256': sums[n], 'bytes': a['size'], 'page': a['browser_download_url']}
            for n, a in sorted(assets.items()) if (OURS.fullmatch(n) or (GOG_FILES.fullmatch(n) and is_gog(values.get('k2'))))
            and n in sums and not n.startswith('SHA256SUMS_')]
    sink('Downloading the Kotor Academy files (%d, %.1f GB)\n' % (len(ours), sum(r['bytes'] for r in ours) / 1e9))
    _, missing = run_downloader(ours, HERE, sink, 'kja')
    if missing:
        raise SystemExit('Could not download: ' + ', '.join(missing[:5]) + '. Press Download and install again to continue.')
    import gzip
    with gzip.open(manifest_path()) as f:
        catalog = json.load(f)['originals']
    optional = {catalog[k]['name'] for k in engine.OPTIONAL_ORIGINALS if k in catalog}
    mods = [{'name': v['name'], 'sha256': k, 'bytes': v['bytes'], 'page': v.get('page') or ''} for k, v in sorted(catalog.items())
            if not (values.get('no_hd_movies') and k in engine.OPTIONAL_ORIGINALS)]
    changed = mod_sources(assets, sink)
    for row in mods:
        if (changed.get(row['sha256']) or {}).get('page'):
            row['page'] = changed[row['sha256']]['page']
    if values.get('no_hd_movies'):
        sink('Upscaled cutscenes not ticked: %s is not downloaded; the game\'s original cutscenes are used.\n' % ', '.join(sorted(optional)))
    sink('Downloading the mod archives from their authors\' pages (%d)\n' % sum(1 for r in mods if r['page'].startswith('http')))
    _, missing = run_downloader(mods, values['originals'], sink, 'mods')
    late = [n for n in missing if n in optional]
    if late:
        sink('The upscaled cutscenes (%s) did not download. Setup installs with the game\'s original cutscenes. To add the upscaled '
             'ones later, put that file in the "Downloaded mod archives" folder and press Install / Repair.\n' % ', '.join(late))
    return [n for n in missing if n not in optional]


def check_dest(dest):
    if not re.fullmatch(r'[A-Za-z]:[\\/][A-Za-z0-9_\-\\/.]{1,38}', dest or ''):
        return 'Choose a short install folder with only letters, digits, - and _ (no spaces), for example D:\\KotorAcademy'
    return None


def release_number(version):
    """v027m: 'v0.2.12' -> (0, 2, 12)."""
    return tuple(int(n) for n in re.findall(r'\d+', str(version or '')))


KEPT_LIST = {}   # v027n: set when Install / Repair uses the install's own list (release it records)


def launcher_record(dest, field='release_index_sha256'):
    """v027o: the release index the launcher's own record names (game/.kja/current.json -> its receipt), or ''."""
    try:
        base = os.path.join(dest or '', 'game', '.kja')
        with open(os.path.join(base, 'current.json'), encoding='utf-8') as f:
            receipt = json.load(f).get('receipt') or ''
        if not receipt or '..' in receipt or os.path.isabs(receipt):
            return ''
        with open(os.path.join(base, receipt), encoding='utf-8') as f:
            return json.load(f).get(field) or ''
    except (OSError, ValueError, AttributeError):
        return ''


def update_list(dest, launcher, have):
    """v029c: (path, version) of the file list of a launcher update that stopped after Enroll and before Setup's own record:
    .kja-setup-work/update_*/manifest.json.gz whose release_index is the launcher's record and whose parent is Setup's record.
    ('', '') when there is none."""
    if not launcher or not have:
        return '', ''
    found = ('', '')
    for path in sorted(glob.glob(os.path.join(dest or '', '.kja-setup-work', 'update_*', 'manifest.json.gz'))):
        try:
            with gzip.open(path, 'rt', encoding='utf-8') as f:
                m = json.load(f)
        except (OSError, ValueError, EOFError):
            continue
        if isinstance(m, dict) and m.get('release_index') == launcher and m.get('parent') == have:
            found = (path, str(m.get('version') or ''))
    return found


def records_stop(dest, manifest):
    """v027p: the launcher's record names a release that is neither Setup's own list nor the one installed.json records.
    Setup cannot tell which files are right, so it does not guess: it changes nothing and says so."""
    try:
        with open(os.path.join(dest or '', '.kja-setup', 'installed.json'), encoding='utf-8') as f:
            record = json.load(f)
        with gzip.open(manifest, 'rt', encoding='utf-8') as f:
            own = json.load(f).get('release_index') or ''
    except (OSError, ValueError, AttributeError, EOFError, TypeError):
        return ''
    launcher, have = launcher_record(dest), record.get('index_sha256') or ''
    if not launcher or not have or launcher == have or launcher == own:
        return ''
    if update_list(dest, launcher, have)[0]:   # v029c: a launcher update stopped during its launch check
        return ''
    return ('This install\'s two records name different releases: the launcher records %s (%s), Setup\'s own record says %s (%s), '
            'and neither is this Setup\'s %s file list. Setup cannot tell which files are right, so it changed nothing. Open a '
            'ticket on our Discord and send KJA_SETUP_LOG.txt and .kja-setup\\installed.json from your install folder.'
            % (launcher_record(dest, 'public_version') or 'a release', launcher[:12], record.get('version') or '?', have[:12],
               (json.load(gzip.open(manifest, 'rt', encoding='utf-8')).get('version') or 'own')))


def install_manifest(dest, manifest):
    """v027m (Dec 5 2026): an install the launcher has updated keeps the updated file list in .kja-setup (manifest.json.gz; the
    release it is at is in installed.json). Install / Repair and Finish repair with that list, never with an older list next to
    Setup: the older list would put back older files (launcher, tables, scripts) and record the older release."""
    state = os.path.join(dest or '', '.kja-setup')
    kept = os.path.join(state, 'manifest.json.gz')
    try:
        with open(os.path.join(state, 'installed.json'), encoding='utf-8') as f:
            record = json.load(f)
        have, have_index = record.get('version') or '', record.get('index_sha256') or ''
        if not manifest or not have or not os.path.isfile(kept) or os.path.abspath(kept) == os.path.abspath(manifest):
            return manifest
        with gzip.open(manifest, 'rt', encoding='utf-8') as f:
            own = json.load(f)
        ours, own_index = own.get('version') or '', own.get('release_index') or ''
    except (OSError, ValueError, AttributeError, EOFError):
        return manifest
    launcher = launcher_record(dest)
    if launcher and own_index and launcher == own_index and launcher != have_index:
        # v027o: a finish step stopped after Enroll and before Setup's own record: the files are the release the launcher records
        print('This install\'s two records disagree: the launcher records %s, Setup\'s own record still says %s, because an earlier '
              'Setup run stopped before it finished. The launcher\'s record is written after the files are placed, so Setup uses '
              'its %s file list and records %s in both places. The launcher can then install its updates again.'
              % (ours or 'this release', have, ours or 'own', ours or 'this release'))
        return manifest
    update, version = update_list(dest, launcher, have_index)
    if update:
        # v029c: a launcher update placed its files and enrolled, then stopped before Setup's own record
        print('This install\'s two records disagree: the launcher records %s, Setup\'s own record still says %s, because a launcher '
              'update was closed during its launch check. That update\'s own file list is still in the install, so Setup uses it '
              'and records %s in both places. The launcher can then install its next update.' % (version, have, version))
        KEPT_LIST['version'] = version
        return update
    if release_number(have) > release_number(ours):
        print('This install was updated to %s. Setup repairs it with its own %s file list (in .kja-setup), not the %s list next '
              'to Setup, so no older files are put back. Setup can put back every file that comes from your games, your mod '
              'downloads or Setup\'s own downloads; if a file that only a Kotor Academy update brought is missing, Setup names it '
              'and places nothing older in its place.' % (have, have, ours or 'older'))
        KEPT_LIST['version'] = have
        return kept
    return manifest


def options(action, values, deep=False):
    args = argparse.Namespace(action=action, manifest=install_manifest(values['dest'], values.get('manifest') or manifest_path()),
                              dest=values['dest'],
                              packs=[pack_folder()], originals=original_folders(values['originals']),
                              k2=values['k2'], k1=values['k1'], ja=values['ja'], swtor=values['swtor'], retail=[],
                              tools=tools_folder(), report=None, deep=deep, ignore_space=False,
                              version=None, no_finish=False, no_shortcut=False, no_hd_movies=bool(values.get('no_hd_movies')),
                              variant=None)
    if action != 'update' and is_gog(values.get('k2')) and gog_variant():
        # v026: a GOG KOTOR II installs the release's GOG track (own game program patched, GOG patch files, no steam_api.dll)
        args.variant = gog_variant()
        args.packs.append(os.path.dirname(args.variant))
        args.manifest = engine.apply_variant(args.manifest, args.variant, args.dest)
    return args


class Writer:
    def __init__(self, sink, log=None):
        self.sink, self.log = sink, log

    def write(self, text):
        if text:
            self.sink(text)
            if self.log:
                try:
                    self.log.write(text)
                    self.log.flush()
                except OSError:
                    pass
        return len(text)

    def flush(self):
        pass


def _mods_install_root():
    configured = os.environ.get('KJA_INSTALL_ROOT')
    if configured:
        return Path(configured)
    here = Path(HERE)
    for candidate in (Path.cwd(), here, here.parent):
        if (candidate / usermods.RECEIPT).is_file():
            return candidate
    remembered = last_install()
    return Path(remembered) if remembered else Path.cwd()


def _mods_console_stream(handle_id):
    # Windowed PyInstaller builds can set sys.std* to None even with inherited pipes.
    if os.name == 'nt':
        import ctypes
        import msvcrt
        from ctypes import wintypes
        api = ctypes.WinDLL('kernel32', use_last_error=True)
        api.GetStdHandle.argtypes = (wintypes.DWORD,)
        api.GetStdHandle.restype = wintypes.HANDLE
        handle = api.GetStdHandle(handle_id & 0xffffffff)
        if handle not in (None, ctypes.c_void_p(-1).value):
            fd = msvcrt.open_osfhandle(handle, os.O_WRONLY | os.O_BINARY)
            return os.fdopen(fd, 'w', encoding='utf-8', errors='replace', closefd=True)
    return open(os.devnull, 'w', encoding='utf-8')


def dispatch_mods(argv):
    if sys.stdout is None:
        sys.stdout = _mods_console_stream(-11)
    if sys.stderr is None:
        sys.stderr = _mods_console_stream(-12)
    return usermods.cli(argv, default_root=_mods_install_root())


SETUP_LEFTOVER = re.compile(r'\.kjatmp$|\.old-\d{14}$', re.I)   # v027k: a stopped run's temp file / the in-use fallback's old copy
_foreign = usermods.Manager.foreign


def _foreign_without_setup_leftovers(self, extra_names=()):
    return [row for row in _foreign(self, extra_names) if not SETUP_LEFTOVER.search(row['path'])]


usermods.Manager.foreign = _foreign_without_setup_leftovers


def _quarantine_setup_files(manager, work, extra_names=()):
    result = manager.quarantine(work, extra_names=extra_names)
    messages = ['Player files scan: %d foreign file(s).' % len(result['files'])]
    if result['files']:
        messages.append('Moved to ' + result['aside'])
        messages.extend('  ' + row['path'] for row in result['files'])
    for message in messages:
        print(message)
    if not isinstance(sys.stdout, Writer):
        with manager.path('KJA_SETUP_LOG.txt').open('a', encoding='utf-8') as setup_log:
            setup_log.write(chr(10).join(messages) + chr(10))


def _plan_error(plan):
    if plan['blocked']:
        raise usermods.Blocked(' '.join(row['reason'] for row in plan['blocked']))


class SetupWithPlayerMods(engine.Setup):
    def run(self):
        if self.args.action not in ('install', 'finish'):
            return super().run()
        # The existing Setup preflight protects the player's retail source folders.
        self.preflight()
        dest = usermods.install_location(Path(self.dest),
                                         (self.args.k1, self.args.k2, self.jka_root(), self.swtor_root()))
        if not str(dest).isascii() and not (dest / usermods.RECEIPT).is_file():
            raise usermods.Blocked('Choose an install folder whose path uses plain English letters, numbers and signs.')
        dest.mkdir(parents=True, exist_ok=True)
        manager = usermods.Manager(dest)
        target = usermods.Release.from_manifest(Path(self.args.manifest))
        initial = None if (dest / usermods.RECEIPT).is_file() else target
        with manager.locked(initial_release=initial):
            manager.stopped()
            manager.update_idle()
            previous_index = manager.release.index_sha256
            applied = bool(manager.ledger['paths'])
            if applied:
                with manager.workspace() as work:
                    _plan_error(manager.build(work, apply=True, unapply=True))
                print('Player mods suspended for Setup.')
            with manager.workspace() as work:
                _quarantine_setup_files(manager, work, target.files)
            code = super().run()
            if code not in (0, 3) or getattr(self.args, 'no_finish', False):
                if applied:
                    print('Player mods are suspended. Finish Repair before reapplying them.')
                return code
            if (dest / usermods.RECEIPT).is_file():
                manager.release = usermods.Release.load(dest)
                manager.initial_release = False
                # Files from a release which Setup replaced can now be classified against the new receipt.
                if manager.release.index_sha256 != previous_index or initial is not None:
                    with manager.workspace() as work:
                        _quarantine_setup_files(manager, work)
                if applied:
                    with manager.workspace() as work:
                        plan = manager.build(work, apply=True)
                    if plan['blocked']:
                        reasons = ' '.join(row['reason'] for row in plan['blocked'])
                        print('Repair completed. Player mods remain suspended. ' + reasons)
                        return 9
                    print('Player mods reapplied.')
            return code


def _legacy_setup_cli():
    original = engine.Setup
    engine.Setup = SetupWithPlayerMods
    try:
        return engine.main()
    except usermods.Blocked as error:
        print(str(error), file=sys.stderr)
        return 9
    finally:
        engine.Setup = original


def _upgrade_with_player_mods(argv, allow_unsigned=False):
    game = None
    for i, value in enumerate(argv):
        if value == '--game' and i + 1 < len(argv):
            game = argv[i + 1]
        elif value.startswith('--game='):
            game = value.partition('=')[2]
    if not game or '--help' in argv or '-h' in argv:
        return updater.upgrade(argv, allow_unsigned=allow_unsigned)
    game = Path(game).absolute()
    if game.name.casefold() != 'game':
        raise usermods.Blocked('Choose the game folder inside your KJA portable install.')
    manager = usermods.Manager(game.parent)
    with manager.locked():
        manager.stopped()
        manager.update_idle()
        if manager.ledger['paths']:
            raise usermods.Blocked('Player mods are applied. Unapply all mods before updating Kotor Academy.')
        return updater.upgrade(argv, allow_unsigned=allow_unsigned)


def open_player_mods(root, dest):
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk

    if not dest:
        messagebox.showerror('Mods', 'Choose the Kotor Academy install folder first.', parent=root)
        return
    # v027j (Dec 5 2026, director: "i get a win error when i press mods on the new installer"): Mods manages an INSTALLED Kotor
    # Academy. A folder without one (the default install folder before installing) raised a raw "[WinError 2]"; now say so and let
    # the player pick the folder Kotor Academy is installed in.
    if not (Path(dest) / usermods.RECEIPT).is_file():
        if not messagebox.askyesno('Mods', 'There is no Kotor Academy install in:\n%s\n\nMods changes the mods of an installed Kotor Academy. '
                                   'Choose the folder Kotor Academy is installed in?' % dest, parent=root):
            return
        picked = filedialog.askdirectory(parent=root, title='Choose the folder Kotor Academy is installed in')
        if not picked:
            return
        if not (Path(picked) / usermods.RECEIPT).is_file():
            messagebox.showinfo('Mods', 'There is no Kotor Academy install in:\n%s\n\nInstall Kotor Academy first (Download and install), '
                                'then open Mods.' % picked, parent=root)
            return
        dest = picked
    try:
        manager = usermods.Manager(Path(dest))
    except Exception as error:
        messagebox.showerror('Mods', 'The Mods window could not open the install in %s:\n%s' % (dest, error), parent=root)
        return
    box = tk.Toplevel(root)
    box.title('Kotor Academy Mods')
    box.transient(root)
    box.geometry('800x540')
    box.minsize(680, 450)
    dark_title(box)
    frame = ttk.Frame(box, padding=12)
    frame.pack(fill='both', expand=True)
    notebook = ttk.Notebook(frame)
    notebook.pack(fill='both', expand=True)
    player = ttk.Frame(notebook)
    notebook.add(player, text='Player mods')
    top = ttk.Frame(player)
    top.pack(fill='x', pady=(0, 8))
    campaign = tk.StringVar(value='KOTOR II')
    ttk.Label(top, text='Add to').pack(side='left')
    campaign_control = ttk.Combobox(top, textvariable=campaign, state='readonly',
                                    values=('KOTOR II', 'KOTOR I'), width=12)
    campaign_control.pack(side='left', padx=6)
    tree_box = ttk.Frame(player)
    tree_box.pack(fill='both', expand=True)
    tree = ttk.Treeview(tree_box, columns=('campaign', 'type', 'enabled', 'bytes'), selectmode='browse', height=8)
    for key, text, width in (('#0', 'Mod', 260), ('campaign', 'Campaign', 65), ('type', 'Type', 95),
                             ('enabled', 'Enabled', 70), ('bytes', 'Archive', 95)):
        tree.heading(key, text=text)
        tree.column(key, width=width, stretch=key == '#0')
    scroll = ttk.Scrollbar(tree_box, orient='vertical', command=tree.yview)
    scroll.pack(side='right', fill='y')
    tree.configure(yscrollcommand=scroll.set)
    tree.pack(side='left', fill='both', expand=True)

    controls = ttk.Frame(player)
    controls.pack(fill='x', pady=8)
    builtins = ttk.Frame(notebook)
    notebook.add(builtins, text='Built-in mods')
    listing_status = tk.StringVar()
    ttk.Label(builtins, textvariable=listing_status, wraplength=730).pack(anchor='w', padx=4)
    builtin_table = ttk.Frame(builtins)
    builtin_table.pack(fill='both', expand=True)
    builtin_tree = ttk.Treeview(builtin_table, columns=('state', 'verdict', 'reason'),
                                selectmode='browse', height=8)
    for key, label, width in (('#0', 'Archive', 260), ('state', 'Enabled', 66),
                              ('verdict', 'Verdict', 90), ('reason', 'Reason', 340)):
        builtin_tree.heading(key, text=label)
        builtin_tree.column(key, width=width, stretch=key in ('#0', 'reason'))
    builtin_tree.tag_configure('held', foreground='#747474')
    builtin_scroll = ttk.Scrollbar(builtin_table, orient='vertical', command=builtin_tree.yview)
    builtin_tree.configure(yscrollcommand=builtin_scroll.set)
    builtin_scroll.pack(side='right', fill='y')
    builtin_tree.pack(side='left', fill='both', expand=True)
    builtin_enabled = tk.BooleanVar()
    builtin_reason = tk.StringVar()

    def selected_builtin():
        selection = builtin_tree.selection()
        return state['builtins'].get(selection[0]) if selection else None

    def choose_builtin(event=None):
        row = selected_builtin()
        builtin_enabled.set(bool(row and row['enabled']))
        builtin_check.configure(state='normal' if row and row['verdict'] == 'TOGGLEABLE'
                                and not state['busy'] else 'disabled')
        if row:
            suffix = '   ·   Release files freed on disable  ' + count(row['bytes_freed'])
            builtin_reason.set(row['reason'] + (suffix if row['verdict'] == 'TOGGLEABLE' else ''))
        else:
            builtin_reason.set('')

    def set_builtin_enabled():
        if row := selected_builtin():
            if not state['busy'] and row['verdict'] == 'TOGGLEABLE':
                run('builtin-enable' if builtin_enabled.get() else 'builtin-disable', row['id'])

    def toggle_builtin_cell(event):
        if builtin_tree.identify_column(event.x) == '#1':
            row = state['builtins'].get(builtin_tree.identify_row(event.y))
            if row and row['verdict'] == 'TOGGLEABLE' and not state['busy']:
                builtin_tree.selection_set(row['id'])
                builtin_enabled.set(not row['enabled'])
                set_builtin_enabled()
                return 'break'
        return None

    def render_builtins(listing):
        previous = builtin_tree.selection()
        yview = builtin_tree.yview()[0]
        state['builtins'] = {row['id']: row for row in listing['mods']}
        builtin_tree.delete(*builtin_tree.get_children())
        for row in listing['mods']:
            toggleable = row['verdict'] == 'TOGGLEABLE'
            value = ('☑' if row['enabled'] else '☐') if toggleable else 'Yes'
            builtin_tree.insert('', 'end', iid=row['id'], text=row['name'],
                                values=(value, row['verdict'], row['reason']),
                                tags=() if toggleable else ('held',))
        if previous and builtin_tree.exists(previous[0]):
            builtin_tree.selection_set(previous[0])
            builtin_tree.yview_moveto(yview)
        unavailable = listing.get('unavailable_disabled', [])
        listing_status.set(listing.get('reason', '') or
                           ('Use Apply to commit changes.' if listing['mods'] else ''))
        if unavailable:
            listing_status.set(listing_status.get() + ' Clear saved selections for unavailable archives '
                               'with mods builtin-enable <archive SHA>.')
        choose_builtin()

    builtin_check = ttk.Checkbutton(builtins, text='Enabled', variable=builtin_enabled,
                                    command=set_builtin_enabled, state='disabled')
    builtin_check.pack(side='left', anchor='n', padx=4, pady=4)
    ttk.Label(builtins, textvariable=builtin_reason, wraplength=620).pack(
        side='left', anchor='n', padx=4, pady=4)
    builtin_tree.bind('<<TreeviewSelect>>', choose_builtin)
    builtin_tree.bind('<Button-1>', toggle_builtin_cell)
    footer = ttk.Frame(frame)
    footer.pack(fill='x', pady=(8, 0))
    enabled = tk.BooleanVar()
    chosen_option = tk.StringVar()
    sizes = tk.StringVar()
    status = tk.StringVar()
    ttk.Label(frame, textvariable=sizes).pack(fill='x')
    details = tk.Text(frame, height=9, wrap='word', state='disabled')
    details.pack(fill='both', expand=True, pady=(6, 4))
    ttk.Label(frame, textvariable=status).pack(fill='x')
    state = {'rows': [], 'builtins': {}, 'busy': False, 'plan': None}
    events = queue.Queue()

    def selected():
        selection = tree.selection()
        return next((row for row in state['rows'] if selection and row['id'] == selection[0]), None)

    def choose(event=None):
        row = selected()
        active = not state['busy']
        options = row['options'] if row else []
        picker.configure(values=tuple('%d. %s' % (i, option) for i, option in enumerate(options, 1)),
                         state='readonly' if options and active else 'disabled')
        if options:
            picker.current(row['option'] - 1)
        else:
            chosen_option.set('')
        enabled.set(bool(row and row['enabled']))
        check.configure(state='normal' if active and row and row['kind'] != 'unknown' else 'disabled')
        for control in (up, down, remove):
            control.configure(state='normal' if active and row else 'disabled')
        add.configure(state='normal' if active else 'disabled')
        campaign_control.configure(state='readonly' if active else 'disabled')
        plan = state['plan']
        apply.configure(state='normal' if active and plan and not plan['blocked'] else 'disabled')
        choose_builtin()

    def count(value):
        return 'Unavailable' if value is None else format(value, ',') + ' B'

    def render(result, rows, builtins_listing, plan):
        selected_id = selected()
        previous = result.get('mod', {}).get('id') or (selected_id or {}).get('id')
        state.update(rows=rows, plan=plan)
        tree.delete(*tree.get_children())
        for row in rows:
            tree.insert('', 'end', iid=row['id'], text=row['name'],
                        values=(row['campaign'].upper(), row['kind'], 'Yes' if row['enabled'] else 'No',
                                count(row.get('archive_bytes'))))
        if previous and tree.exists(previous):
            tree.selection_set(previous)
        sizes.set('Enabled archives  %s     Installed change  %s     Free space  %s' %
                  (count(plan['archive_bytes']), count(plan['installed_delta_bytes']), count(plan['free_bytes'])))
        messages = [row['name'] + ': ' + row['reason'] for row in rows if row.get('reason')]
        messages.extend((row.get('name', '') + ': ' if row.get('name') else '') + row['reason']
                        for row in plan['blocked'])
        messages.extend(row['path'] + ': ' + row['previous'] + ' then ' + row['later'] + ' (' +
                        row['resolution'] + ')' for row in plan['conflicts'])
        render_builtins(builtins_listing)
        removals = plan['builtin_removals']
        if removals:
            messages.append('Built-in removals planned  %d' % len(removals))
            for removal in removals[:12]:
                operation = 'Restore retail' if removal['action'] == 'restore' else 'Delete'
                messages.append(operation + '  ' + removal['path'])
            if len(removals) > 12:
                messages.append('See mods plan --json for the full list.')
        details.configure(state='normal')
        details.delete('1.0', 'end')
        details.insert('end', chr(10).join(messages))
        details.configure(state='disabled')
        return 'Applied.' if result.get('applied') else ('Review the messages above.' if messages else 'Ready.')

    def pump():
        try:
            result, rows, builtin_rows, plan, error = events.get_nowait()
        except queue.Empty:
            box.after(80, pump)
            return
        state['busy'] = False
        if error:
            status.set(error)
        else:
            status.set(render(result, rows, builtin_rows, plan))
        box.protocol('WM_DELETE_WINDOW', box.destroy)
        choose()

    def run(command='list', *operands, **kwargs):
        state['busy'] = True
        status.set('Checking mod files…' if command != 'apply' else 'Applying mods…')
        box.protocol('WM_DELETE_WINDOW', lambda: None)
        choose()

        def work():
            try:
                result = manager.run(command, *operands, **kwargs)
                listing = result if command == 'list' else manager.run('list')
                plan = result if command == 'apply' else manager.run('plan')
                builtins_listing = manager.run('builtin-list')
                events.put((result, listing['mods'], builtins_listing, plan, ''))
            except Exception as error:
                events.put(({}, [], {}, None, str(error)))
        threading.Thread(target=work, daemon=True).start()
        box.after(80, pump)

    def add_archive():
        path = filedialog.askopenfilename(parent=box, title='Add mod archive',
                                          filetypes=[('Mod archives', '*.zip *.7z *.rar'), ('All files', '*.*')])
        if path:
            run('add', path, campaign='k1' if campaign.get() == 'KOTOR I' else 'k2')

    def move(offset):
        row = selected()
        position = state['rows'].index(row) + 1 + offset
        if 1 <= position <= len(state['rows']):
            run('move', row['id'], position)

    def set_enabled():
        if row := selected():
            run('enable' if enabled.get() else 'disable', row['id'])

    def set_option(event):
        if row := selected():
            run('option', row['id'], picker.current() + 1)

    add = ttk.Button(top, text='Add archive…', command=add_archive)
    add.pack(side='left')
    check = ttk.Checkbutton(controls, text='Enabled', variable=enabled, command=set_enabled)
    check.pack(side='left', padx=(0, 6))
    up = ttk.Button(controls, text='Up', command=lambda: move(-1), width=5)
    down = ttk.Button(controls, text='Down', command=lambda: move(1), width=6)
    up.pack(side='left')
    down.pack(side='left', padx=(3, 8))
    ttk.Label(controls, text='Option').pack(side='left')
    picker = ttk.Combobox(controls, textvariable=chosen_option, width=23)
    picker.pack(side='left', padx=5)
    picker.bind('<<ComboboxSelected>>', set_option)
    remove = ttk.Button(controls, text='Remove', command=lambda: run('remove', selected()['id']))
    remove.pack(side='left', padx=4)
    apply = ttk.Button(footer, text='Apply', command=lambda: run('apply'))
    apply.pack(side='right')
    tree.bind('<<TreeviewSelect>>', choose)
    box.grab_set()
    run()


def keep_setup_copy(dest, say=print):
    """v026: the launcher's Mods page runs `<install>/.kja-setup/KJA-Setup.exe mods ...`: keep this Setup there (frozen only)."""
    if not getattr(sys, 'frozen', False):
        return
    try:
        target = os.path.join(dest, '.kja-setup', 'KJA-Setup.exe')
        if (os.path.isfile(target) and os.path.getsize(target) == os.path.getsize(sys.executable)
                and engine.sha_file(target) == engine.sha_file(sys.executable)):
            return
        os.makedirs(os.path.dirname(target), exist_ok=True)
        shutil.copyfile(sys.executable, target + '.part')
        os.replace(target + '.part', target)
        say('Kept a copy of Setup for the launcher Mods page:', target)
    except OSError as error:
        say('Could not keep a Setup copy for the launcher Mods page:', error)
    try:   # v026c: 7-Zip for .7z / .rar mods, so players need not install it
        source = tools_folder(); keep = os.path.join(dest, '.kja-setup', 'tools')
        for name in ('7z.exe', '7z.dll', 'License.txt'):
            src = os.path.join(source, name); dst = os.path.join(keep, name)
            if not os.path.isfile(src) or (os.path.isfile(dst) and engine.sha_file(dst) == engine.sha_file(src)):
                continue
            os.makedirs(keep, exist_ok=True); shutil.copyfile(src, dst + '.part'); os.replace(dst + '.part', dst)
    except OSError as error:
        say('Could not keep 7-Zip for the launcher Mods page:', error)


def refresh_kept_copy(dest, put):
    """v027m (Dec 5 2026): the launcher's Mods page runs the Setup copy kept in the install (.kja-setup/KJA-Setup.exe). Once this
    Setup has confirmed it is the current Setup, it brings that copy (and 7-Zip) up to date, so the Mods page shows the current
    release's built-in list with no Install / Repair. Only an existing copy in a finished install is replaced."""
    try:
        if not (FROZEN and dest and os.path.isfile(os.path.join(dest, '.kja-setup', 'installed.json'))
                and os.path.isfile(os.path.join(dest, '.kja-setup', 'KJA-Setup.exe'))):
            return
        keep_setup_copy(dest, lambda *parts: put(' '.join(str(p) for p in parts) + '\n'))
        # v027n: the launcher runs <install>/KJA-Setup.exe first when there is one; refresh that copy too (unless it is this Setup)
        root = os.path.join(dest, 'KJA-Setup.exe')
        if os.path.isfile(root) and not os.path.samefile(root, sys.executable) and not (
                os.path.getsize(root) == os.path.getsize(sys.executable) and engine.sha_file(root) == engine.sha_file(sys.executable)):
            shutil.copyfile(sys.executable, root + '.part')
            os.replace(root + '.part', root)
            put('Refreshed the Setup copy in the install folder for the launcher Mods page: %s\n' % root)
    except Exception as error:  # never stops Setup
        put('Could not refresh the launcher\'s Setup copy: %s\n' % error)


GAME_NAMES = (('game/', 'KOTOR II', 'k2', 'STAR WARS Knights of the Old Republic II'), ('k1game/', 'KOTOR I', 'k1', 'STAR WARS Knights of the Old Republic'),
              ('ja', 'Jedi Academy', 'ja', 'STAR WARS Jedi Knight: Jedi Academy'))


def explain_incomplete(values):
    """v027c Dec 4 2026 (player report: install stopped at 392 failed objects, Repair repeated it): after an INCOMPLETE install, say
    which game's own files did not match and how to put them back. Returns a short status line ('' when retail is not the cause)."""
    reports = sorted((Path(values['dest']) / '.kja-setup-work').glob('REPORT_install_*.json'), key=lambda p: p.stat().st_mtime)
    try:
        failed = json.loads(reports[-1].read_text(encoding='utf-8')).get('failed') or {} if reports else {}
    except (OSError, ValueError):
        return ''
    counts = {}
    update_only = sorted(str(item.get('first', '')) for item in failed.values()
                         if KEPT_LIST and str(item.get('why', '')).startswith('content pack part missing'))
    if update_only:   # v027n: an updated install repaired with its own list; these files exist only in Kotor Academy updates
        print()
        print('%d file(s) that a Kotor Academy update brought are missing, and Setup\'s downloads do not have the %s version of them:'
              % (len(update_only), KEPT_LIST['version']))
        for first in update_only[:12]:
            print('   ' + first)
        if len(update_only) > 12:
            print('   ... and %d more (full list: .kja-setup-work/REPORT_install_*.json in your install folder)' % (len(update_only) - 12))
        print('Setup placed nothing older in their place. Check for Updates in the launcher does not bring them back on an install '
              'that is already up to date: ask on our Discord and send KJA_SETUP_LOG.txt from your install folder.')
    for item in failed.values():
        why = str(item.get('why', ''))
        if not (why.startswith('not found in your game folders') or why.startswith('retail container')):
            continue
        first = str(item.get('first', '')).replace(chr(92), '/').lower()
        game = next((g for g in GAME_NAMES if first.startswith(g[0])), GAME_NAMES[0])
        counts[game] = counts.get(game, 0) + 1
    if not counts:
        return ('%d file(s) that only a Kotor Academy update brought are missing: ask on our Discord (send KJA_SETUP_LOG.txt).'
                % len(update_only)) if update_only else ''
    print()
    for (prefix, name, role, steam_name), n in sorted(counts.items(), key=lambda kv: -kv[1]):
        folder = values.get(role) or ''
        modded = bool(folder) and os.path.isdir(os.path.join(folder, '.modsync'))
        print('%d of the original %s game files Kotor Academy copies from your own game are not in %s.' % (n, name, folder or 'its folder'))
        if modded:
            print('  That folder has mods installed (a KOTORModSync ".modsync" folder is there), and they changed those files.')
            print("  Kotor Academy also looked in KOTORModSync's own backup of the game (.modsync" + chr(92) + "last_good_backup.zip); "
                  "these files are not there either.")
        print('  Kotor Academy needs the unmodified files. Steam: right-click %s > Properties > Installed Files > '
              'Verify integrity of game files. GOG Galaxy: the game > Manage installation > Verify / Repair.' % steam_name)
        print('  Steam / GOG put back only the game\'s own files. To keep a modded copy exactly as it is, copy its folder somewhere else first.')
    print('Then press Install / Repair: everything already placed is kept and only the missing files are added.')
    names = ' and '.join(g[1] for g in counts)
    return ('Your %s game files are modified. Verify the game files in Steam / GOG (see the log), then press Install / Repair.' % names)


def run_engine(action, values, sink, deep=False):
    """Returns (exit code, message)."""
    problem = check_dest(values['dest'])
    if problem:
        return 9, problem
    if action in ('download', 'install', 'finish'):
        inner = child_install(values['dest'])
        if inner:   # v027k: never install into the parent of an install (that starts a second, full install beside it)
            return 9, ('%s already holds a Kotor Academy install: %s. Choose that folder as the install folder. Setup continues '
                       'where it stopped and uses the files you already downloaded.' % (values['dest'], inner))
    if action != 'update' and is_gog(values.get('k2')) and not gog_variant():
        return 9, ('Your KOTOR II folder is the GOG version. This release supports the Steam version of KOTOR II; GOG support is '
                   'being finished and comes in a coming release (Setup updates itself and will tell you). If you also own '
                   'KOTOR II on Steam, choose that folder instead.')
    if action == 'update':
        if not os.path.isfile(os.path.join(values['dest'], '.kja-setup', 'installed.json')):
            return 9, 'Kotor Academy is not installed in that folder. Choose the folder you installed it to.'
    elif action != 'download' and not (values.get('manifest') or manifest_path()):
        return 9, 'The file list (manifest folder) is missing next to this program.'
    try:
        dest = usermods.install_location(Path(values['dest']), (values.get(role) for role in ('k1', 'k2', 'ja', 'swtor')))
        if (dest / usermods.SELECTION).is_file():
            usermods.Manager(dest)
        log_path = usermods.inside(dest, 'KJA_SETUP_LOG.txt')
    except (usermods.Blocked, OSError, ValueError) as error:
        return 9, str(error)
    dest.mkdir(parents=True, exist_ok=True)
    if action in ('download', 'install', 'finish'):
        remember(values['dest'])   # v027k: from the first run on, so a stopped install opens in the same folder next time
    log = log_path.open('a', encoding='utf-8')
    old = sys.stdout, sys.stderr
    sys.stdout = sys.stderr = Writer(sink, log)
    try:
        print(time.strftime('%Y-%m-%d %H:%M:%S'), 'Kotor Academy Setup:', action)
        print('Setup v%d | .NET Desktop Runtime %s' % (SETUP_VERSION, dotnet_summary()))
        workshop = workshop_items()   # v029b
        print('WORKSHOP items=%d%s' % (len(workshop), (' (' + ', '.join(os.path.basename(p) for p in workshop) + ')') if workshop else ''))
        if workshop and action in WORKSHOP_BLOCKS:
            print(workshop_text(workshop))
            return 9, workshop_text(workshop)
        if action in ('install', 'finish', 'verify'):
            stop = records_stop(values['dest'], values.get('manifest') or manifest_path())
            if stop:   # v027p
                print(stop)
                return 9, stop
        if action == 'download':
            missing = download_all(values, sys.stdout.write)
            if missing:
                print('Still missing %d mod archive(s): %s' % (len(missing), ', '.join(missing[:8])))
                print('Download those from their pages into the "Downloaded mod archives" folder, then press Install / Repair.')
                return 1, ''
            action = 'install'
            code = SetupWithPlayerMods(options(action, values, deep)).run()
        elif action == 'update':
            code = _upgrade_with_player_mods(['--game', os.path.join(values['dest'], 'game'), '--offer', update_folder()], allow_unsigned=True)
        else:
            stale = stale_packs() if action in ('install', 'finish') else []
            if stale:
                text = ('%s in the Setup folder %s from an earlier Kotor Academy release (or only partly downloaded). '
                        'Press Download and install: it replaces %s with the file from the current release and then installs.'
                        % (', '.join(stale), 'is' if len(stale) == 1 else 'are', 'it' if len(stale) == 1 else 'them'))
                print(text)
                return 9, text
            code = SetupWithPlayerMods(options(action, values, deep)).run()
        if code == 1 and action in ('install', 'finish'):
            return code, explain_incomplete(values)
        if code in (0, 3):
            remember(values['dest'])
            keep_setup_copy(values['dest'])
            try:
                if k1choose.store(values['dest']):
                    print('KOTOR I mod choices kept with the install (.kja/k1_mod_choices_v1.json).')
            except (OSError, ValueError) as error:
                print('KOTOR I mod choices not copied: %s' % error)
        return code, ''
    except SystemExit as stop:
        return (stop.code if isinstance(stop.code, int) else 9), ('' if isinstance(stop.code, int) else str(stop.code))
    except Exception as error:  # the log keeps the detail for the report
        import traceback
        traceback.print_exc()
        return 9, type(error).__name__ + ': ' + str(error)
    finally:
        sys.stdout, sys.stderr = old
        log.close()


def dark_title(win):
    """Dark title bar where Windows supports it."""
    try:
        import ctypes
        win.update_idletasks()
        handle = ctypes.windll.user32.GetAncestor(win.winfo_id(), 2)
        ctypes.windll.dwmapi.DwmSetWindowAttribute(handle, 20, ctypes.byref(ctypes.c_int(1)), 4)
    except (OSError, AttributeError):
        pass


def ask(root, title, text, yes, no):
    """A question in the Setup look. True when the player chose yes."""
    import tkinter as tk
    box, answer = tk.Toplevel(root), []
    box.withdraw()
    box.title(title)
    box.configure(bg=BG, highlightbackground=GOLD, highlightcolor=GOLD, highlightthickness=1)
    box.resizable(False, False)
    box.transient(root)
    if getattr(root, 'lockup', None):
        tk.Label(box, image=root.lockup, bg=BG, bd=0).pack(padx=28, pady=(12, 6))
    tk.Frame(box, bg='#7a1612', height=2).pack(fill='x', padx=24)
    tk.Label(box, text=text, fg=TEXT, bg=BG, font=('Segoe UI', 11), wraplength=440, justify='center').pack(padx=28, pady=16)
    row = tk.Frame(box, bg=BG)
    row.pack(pady=(0, 18))

    def close(value):
        answer.append(value)
        box.destroy()
    tk.Button(row, text=yes, bg='#2a2e37', fg=TEXT, relief='flat', padx=18, pady=6, font=('Segoe UI', 10, 'bold'),
              command=lambda: close(True)).pack(side='left', padx=5)
    first = tk.Button(row, text=no, bg=GOLD, fg='#101216', relief='flat', padx=18, pady=6, font=('Segoe UI', 10, 'bold'),
                      command=lambda: close(False))
    first.pack(side='left', padx=5)
    box.bind('<Escape>', lambda e: close(False))
    box.protocol('WM_DELETE_WINDOW', lambda: close(False))
    box.update_idletasks()
    box.geometry('+%d+%d' % (root.winfo_rootx() + (root.winfo_width() - box.winfo_reqwidth()) // 2,
                             root.winfo_rooty() + max(20, (root.winfo_height() - box.winfo_reqheight()) // 3)))
    dark_title(box)
    box.deiconify()
    box.grab_set()
    first.focus_set()
    root.wait_window(box)
    return bool(answer and answer[0])


def workshop_box(root, items):
    """v029b: True once no KOTOR II Workshop items are left (Check again), False on Cancel. No Continue (director 08:58)."""
    import tkinter as tk
    import webbrowser
    box, answer = tk.Toplevel(root), []
    box.withdraw()
    box.title('Steam Workshop mods found')
    box.configure(bg=BG, highlightbackground=GOLD, highlightcolor=GOLD, highlightthickness=1)
    box.resizable(False, False)
    box.transient(root)
    if getattr(root, 'lockup', None):
        tk.Label(box, image=root.lockup, bg=BG, bd=0).pack(padx=28, pady=(12, 6))
    tk.Frame(box, bg='#7a1612', height=2).pack(fill='x', padx=24)
    text = tk.StringVar(value=workshop_text(items))
    tk.Label(box, textvariable=text, fg=TEXT, bg=BG, font=('Segoe UI', 11), wraplength=460, justify='center').pack(padx=28, pady=16)
    row = tk.Frame(box, bg=BG)
    row.pack(pady=(0, 18))

    def close(value):
        answer.append(value)
        box.destroy()

    def again():
        left = workshop_items()
        if not left:
            close(True)
        else:
            text.set(workshop_text(left) + chr(10) + chr(10) + 'Still installed (checked %s).' % time.strftime('%H:%M:%S'))
    tk.Button(row, text='Open my subscriptions', bg=GOLD, fg='#101216', relief='flat', padx=18, pady=6,
              font=('Segoe UI', 10, 'bold'), command=lambda: webbrowser.open(WORKSHOP_PAGE)).pack(side='left', padx=5)
    first = tk.Button(row, text='Check again', bg='#2a2e37', fg=TEXT, relief='flat', padx=18, pady=6, font=('Segoe UI', 10, 'bold'),
                      command=again)
    first.pack(side='left', padx=5)
    tk.Button(row, text='Cancel', bg='#2a2e37', fg=TEXT, relief='flat', padx=18, pady=6, font=('Segoe UI', 10, 'bold'),
              command=lambda: close(False)).pack(side='left', padx=5)
    box.bind('<Escape>', lambda e: close(False))
    box.protocol('WM_DELETE_WINDOW', lambda: close(False))
    box.update_idletasks()
    box.geometry('+%d+%d' % (root.winfo_rootx() + (root.winfo_width() - box.winfo_reqwidth()) // 2,
                             root.winfo_rooty() + max(20, (root.winfo_height() - box.winfo_reqheight()) // 3)))
    dark_title(box)
    box.deiconify()
    box.grab_set()
    first.focus_set()
    root.wait_window(box)
    return bool(answer and answer[0])


def window():
    import tkinter as tk
    from tkinter import filedialog, font

    root = tk.Tk()
    root.title('Kotor Academy Setup')
    root.configure(bg=BG)
    root.geometry('900x680')
    root.minsize(820, 600)
    dark_title(root)
    selftest = bool(os.environ.get('KJA_SETUP_SELFTEST'))
    if selftest:
        root.withdraw()
    icon = os.path.join(getattr(sys, '_MEIPASS', HERE), 'GoldIcon_v004.ico')
    if os.path.isfile(icon):
        try:
            root.iconbitmap(icon)
        except tk.TclError:
            pass
    title = font.Font(family='Georgia', size=26, weight='bold')
    try:
        root.lockup = tk.PhotoImage(file=os.path.join(getattr(sys, '_MEIPASS', HERE), 'setup_lockup_440.png'))
        tk.Label(root, image=root.lockup, bg=BG, bd=0).pack(pady=(10, 0))
        tk.Label(root, text='Setup (beta)', fg=DIM, bg=BG, font=('Segoe UI', 11)).pack(pady=(0, 10))
    except tk.TclError:
        tk.Label(root, text='KOTOR ACADEMY', font=title, fg=GOLD, bg=BG).pack(pady=(18, 0))
        tk.Label(root, text='Expanded Galaxy  \u00b7  Setup (beta)', fg=DIM, bg=BG, font=('Segoe UI', 11)).pack(pady=(0, 12))
    panel = tk.Frame(root, bg=PANEL, padx=16, pady=12)
    panel.pack(fill='x', padx=18)
    found, fields = detect(), {}
    for row, (role, label) in enumerate(ROLES):
        tk.Label(panel, text=label, fg=TEXT, bg=PANEL, font=('Segoe UI', 10), anchor='w', width=32).grid(row=row, column=0, sticky='w', pady=3)
        var = tk.StringVar(value=found.get(role, ''))
        tk.Entry(panel, textvariable=var, bg='#0c0d10', fg=TEXT, insertbackground=TEXT, relief='flat',
                 font=('Segoe UI', 10)).grid(row=row, column=1, sticky='ew', padx=8, ipady=3)
        tk.Button(panel, text='Browse', bg='#2a2e37', fg=TEXT, relief='flat', activebackground='#3a3f4b',
                  command=lambda v=var: v.set(filedialog.askdirectory(initialdir=v.get() or HERE) or v.get())
                  ).grid(row=row, column=2, padx=2)
        fields[role] = var
    panel.columnconfigure(1, weight=1)
    hd = tk.BooleanVar(value=True)
    preset = tk.StringVar(value='full')   # v029e: Full / Lite preset; Lite = the upscaled cutscenes left out
    prow = tk.Frame(root, bg=BG)
    prow.pack(fill='x', padx=18, pady=(8, 0))
    tk.Label(prow, text='Install:', fg=TEXT, bg=BG, font=('Segoe UI', 10, 'bold')).pack(side='left')
    for value, label in (('full', 'Full'), ('lite', 'Lite: leaves out the HD cutscenes')):
        tk.Radiobutton(prow, text=label, value=value, variable=preset, bg=BG, fg=TEXT, selectcolor='#0c0d10', activebackground=BG,
                       activeforeground=TEXT, font=('Segoe UI', 10),
                       command=lambda: hd.set(preset.get() == 'full')).pack(side='left', padx=(12, 0))
    hd.trace_add('write', lambda *_: preset.set('full' if hd.get() else 'lite'))
    tk.Checkbutton(root, variable=hd, bg=BG, fg=TEXT, selectcolor='#0c0d10', activebackground=BG, activeforeground=TEXT,
                   font=('Segoe UI', 10), anchor='w', justify='left',
                   text='Upscaled cutscenes (1080p HD remaster, about 22 GB more to download). Untick to keep the game\'s original '
                        'cutscenes.').pack(fill='x', padx=18, pady=(2, 0))
    k1row = tk.Frame(root, bg=BG)
    k1row.pack(fill='x', padx=18, pady=(6, 0))
    k1line = tk.StringVar()

    def k1_refresh():
        try:
            k1line.set(k1choose.summary())
        except (OSError, ValueError) as error:
            k1line.set('KOTOR I community mod list unavailable: %s' % error)

    def k1_open():
        try:
            k1choose.dialog(root, (BG, PANEL, GOLD, TEXT, DIM))
        except (OSError, ValueError) as error:
            status.set('KOTOR I mod list: %s' % error)
        k1_refresh()
    tk.Button(k1row, text='KOTOR I mods...', bg='#2a2e37', fg=TEXT, relief='flat', padx=12, pady=3, activebackground='#3a3f4b',
              command=lambda: k1_open()).pack(side='left')
    tk.Label(k1row, textvariable=k1line, fg=DIM, bg=BG, font=('Segoe UI', 9), anchor='w').pack(side='left', padx=10)
    k1_refresh()
    note = tk.Label(root, fg=DIM, bg=BG, font=('Segoe UI', 9), justify='left', anchor='w',
                    text='Download and install fetches everything itself (about 60 GB of downloads, about 38 GB without the upscaled '
                         'cutscenes; a window opens for the few '
                         'files that need a click or a sign-in). On an NTFS drive files are compressed while they are installed, '
                         'so the install needs little more room than its final size (Setup checks the space). Your own game folders '
                         'are only read. Close KOTOR and Jedi Academy first.')
    note.pack(fill='x', padx=20, pady=(8, 4))
    dotnet_text = dotnet_note()
    if dotnet_text:
        tk.Label(root, fg='#e0a040', bg=BG, font=('Segoe UI', 9, 'bold'), justify='left', anchor='w', wraplength=760,
                 text=dotnet_text).pack(fill='x', padx=20)
    bar = tk.Frame(root, bg=BG)
    bar.pack(fill='x', padx=18, pady=4)
    status = tk.StringVar(value='Ready.')
    log = tk.Text(root, bg='#0c0d10', fg=TEXT, relief='flat', font=('Consolas', 9), height=16, state='disabled', wrap='none')
    lines = queue.Queue()
    buttons = []

    def start(action, deep=False):
        values = {role: var.get().strip().strip('"') for role, var in fields.items()}
        values['no_hd_movies'] = not hd.get()
        missing = [label for role, label in ROLES if not values[role] and (action != 'update' or role == 'dest')]
        if missing:
            status.set('Fill in: ' + ', '.join(missing))
            return
        if action in WORKSHOP_BLOCKS:   # v029b: refuse until the KOTOR II Workshop items are gone
            items = workshop_items()
            if items and not workshop_box(root, items):
                status.set('Unsubscribe from the KOTOR II Steam Workshop mods first.')
                return
        if action == 'update' and not os.path.isfile(os.path.join(update_folder(), 'update-manifest-v2.sig')):
            if not ask(root, 'Unsigned update', 'This update package is NOT signed.' + chr(10) + chr(10) +
                                          'Setup will check that its files are complete and that it fits your installed build, '
                                          'but it cannot prove who made it. Continue only if you got this folder from the '
                                          'Kotor Academy team.', 'Continue', 'Cancel'):
                status.set('Update cancelled.')
                return
        for b in buttons:
            b.configure(state='disabled')
        status.set('Working\u2026 keep this window open.')

        def work():
            code, message = run_engine(action, values, lines.put, deep)
            lines.put(('done', code, message))
        threading.Thread(target=work, daemon=True).start()

    rows = [('Download and install', 'download', False, GOLD), ('Install / Repair', 'install', False, '#2a2e37'),
            ('Verify files', 'verify', True, '#2a2e37'), ('Finish only', 'finish', False, '#2a2e37')]
    if update_folder():
        rows = [('Update to ' + (update_version() or 'the new build'), 'update', False, GOLD)]
        if manifest_path():
            rows += [('Install / Repair', 'install', False, '#2a2e37'), ('Verify files', 'verify', True, '#2a2e37')]
        signed = os.path.isfile(os.path.join(update_folder(), 'update-manifest-v2.sig'))
        note.configure(text='Update: check the "Install Kotor Academy to" folder is where the game is installed, close the game, '
                            'then press Update. Saves and your settings are kept.' +
                            ('' if signed else '  THIS UPDATE PACKAGE IS UNSIGNED.'))
    for text, action, deep, colour in rows:
        b = tk.Button(bar, text=text, bg=colour, fg='#101216' if colour == GOLD else TEXT, relief='flat', padx=18, pady=6,
                      font=('Segoe UI', 10, 'bold'), command=lambda a=action, d=deep: start(a, d))
        b.pack(side='left', padx=(0, 8))
        buttons.append(b)
    mods_button = tk.Button(bar, text='Mods...', bg='#2a2e37', fg=TEXT, relief='flat', padx=14, pady=6,
                            command=lambda: open_player_mods(root, fields['dest'].get().strip().strip(chr(34))))
    mods_button.pack(side='left', padx=(0, 8))
    buttons.append(mods_button)
    tk.Label(bar, textvariable=status, fg=GOLD, bg=BG, font=('Segoe UI', 10), anchor='w').pack(side='left', padx=10)
    setup_line = tk.StringVar(value='Setup v%d: checking for a newer Setup\u2026' % own_version())
    tk.Label(root, textvariable=setup_line, fg=DIM, bg=BG, font=('Segoe UI', 9), anchor='w').pack(fill='x', padx=20)
    log.pack(fill='both', expand=True, padx=18, pady=(6, 16))
    gate = {'old': False}

    def hold(on):
        for b in buttons:
            b.configure(state='disabled' if on else 'normal')

    def self_update(info):
        try:
            new = fetch_setup(info, lines.put)
            subprocess.Popen([new, 'setup-self-update', sys.executable, str(os.getpid())], cwd=HERE, env=clean_env())
            lines.put(('setup-restart',))
        except (SystemExit, Exception) as error:
            lines.put(('setup-failed', getattr(error, 'code', None) or str(error)))

    def setup_checked(info, reason):
        if info is None:
            setup_line.set('Setup v%d. Could not check for a newer Setup: %s.' % (own_version(), reason))
            status.set('Ready.')
            hold(False)
            return
        gate['old'] = own_version() < info['min_setup_version']
        if info['setup_version'] > own_version() and FROZEN and not os.environ.get('KJA_SETUP_NO_SELF_UPDATE'):
            setup_line.set('Setup v%d: updating to the current Setup (v%d)\u2026' % (own_version(), info['setup_version']))
            status.set('Updating Setup\u2026')
            threading.Thread(target=self_update, args=(info,), daemon=True).start()
            return
        if info['setup_version'] > own_version():
            setup_line.set('Setup v%d: a newer Setup (v%d) is on %s' % (own_version(), info['setup_version'], RELEASES_PAGE))
        else:
            setup_line.set('Setup v%d is the current Setup (release %s).' % (own_version(), info['tag']))
            threading.Thread(target=refresh_kept_copy, args=(fields['dest'].get().strip().strip(chr(34)), lines.put),
                             daemon=True).start()
        status.set('Ready.')
        hold(False)
        if gate['old']:
            too_old()

    def too_old():
        hold(True)
        status.set('This Setup is too old for the current release.')
        lines.put('This Setup (v%d) is older than the current release needs (v%d). Download the current KJA-Setup.exe from %s, '
                  'put it in this folder and start it.\n' % (own_version(), SETUP_INFO.get('min_setup_version', 0), RELEASES_PAGE))

    if not selftest:
        drop_update_copy()
        hold(True)
        status.set('Checking for a newer Setup\u2026')
        threading.Thread(target=lambda: lines.put(('setup',) + setup_check()), daemon=True).start()

    def pump():
        try:
            while True:
                item = lines.get_nowait()
                if isinstance(item, tuple) and item[0] == 'setup':
                    setup_checked(item[1], item[2])
                elif isinstance(item, tuple) and item[0] == 'setup-restart':
                    root.destroy()
                    return
                elif isinstance(item, tuple) and item[0] == 'setup-failed':
                    setup_line.set('Setup v%d: the update could not be completed: %s' % (own_version(), item[1]))
                    status.set('Ready.')
                    hold(False)
                    if gate['old']:
                        too_old()
                elif isinstance(item, tuple):
                    _, code, message = item
                    status.set({0: 'Done. Start the game with the "Kotor Academy" shortcut (Desktop or Start menu).' if engine.LAST_SHORTCUT is not False
                                else 'Done. The shortcut could not be made: start the game with %s' % engine.LAST_LAUNCHER,
                                1: 'Some files could not be placed. See the log; press Install / Repair to continue.',
                                2: 'Files are installed, but enrolling for the launcher failed. See the log.',
                                3: 'Installed. The launch check reported a problem. See the log.'}.get(code, message or 'Stopped.') if not (code == 1 and message) else message)
                    hold(gate['old'])
                else:
                    log.configure(state='normal')
                    log.insert('end', item)
                    log.see('end')
                    log.configure(state='disabled')
        except queue.Empty:
            pass
        root.after(150, pump)
    pump()
    if selftest:
        root.update()
        root.destroy()
        return
    root.mainloop()


def upgrade_logged(argv, allow_unsigned=False):
    """The launcher starts this without a window; keep a log beside the installation."""
    target = None
    if '--game' in argv[:-1]:
        try:
            game = Path(argv[argv.index('--game') + 1]).absolute()
            manager = usermods.Manager(game.parent)
            if (manager.root / usermods.RECEIPT).is_file():
                target = manager.path('KJA_SETUP_LOG.txt')
        except (usermods.Blocked, OSError, ValueError):
            return 9
    try:
        log = open(target, 'a', encoding='utf-8') if target else None
    except OSError:
        log = None
    old = sys.stdout, sys.stderr
    sys.stdout = sys.stderr = Writer(lambda text: None, log)
    try:
        print(time.strftime('%Y-%m-%d %H:%M:%S'), 'Kotor Academy Setup:', 'update run by the player' if allow_unsigned else 'launcher update')
        return _upgrade_with_player_mods(argv, allow_unsigned=allow_unsigned)
    except usermods.Blocked as error:
        print('UPDATE REFUSED:', error)
        return 9
    except SystemExit as stop:
        if not isinstance(stop.code, int):
            print('UPDATE REFUSED:', stop.code)
            return 9
        return stop.code
    except Exception:
        import traceback
        traceback.print_exc()
        return 9
    finally:
        sys.stdout, sys.stderr = old
        if log:
            log.close()


def main():
    if len(sys.argv) > 1:
        if sys.argv[1] == 'mods':
            return dispatch_mods(sys.argv[2:])
        if sys.argv[1] == 'launcher-upgrade':
            return upgrade_logged(sys.argv[2:])
        if sys.argv[1] == 'setup-self-update':
            return finish_self_update(sys.argv[2:])
        if sys.argv[1] == 'net-check':
            return net_check(sys.argv[2:])
        if sys.stdout is None:
            sys.stdout = sys.stderr = open(os.devnull, 'w')
        return _legacy_setup_cli()
    window()
    return 0


if __name__ == '__main__':
    sys.exit(main())
