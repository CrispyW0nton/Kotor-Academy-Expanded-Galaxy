"""Kotor Academy Setup (beta): window front-end and command line for the direct engine; v019: Download and install; v020: kja-dl 0.4 download window lines; v021: engine v014 (KOTOR II originals without .modsync). v022: pack index refreshed when the release changes. v023: "Upscaled cutscenes" tick box; a missing upscaled-cutscene archive no longer stops the install (engine v015). v024: Install / Repair and Finish only refuse pack files from another release with a plain message. v025: Setup updates itself from the release (signed KJA_SETUP_LATEST.json), refuses to install when older than the release's minimum, and takes changed mod download pages from KJA_MOD_SOURCES.json (kja-dl v010)."""
import argparse, base64, glob, hashlib, json, os, queue, re, shutil, subprocess, sys, threading, time

import kja_direct_setup_v015 as engine
import kja_direct_update_v010 as updater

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
    result['dest'] = last_install() or (best or 'C') + r':\KotorAcademy'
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
    return dest if dest and os.path.isfile(os.path.join(dest, '.kja-setup', 'installed.json')) else None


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


def dotnet_desktop9():
    for base in (os.environ.get('ProgramFiles') or r'C:\Program Files', os.environ.get('DOTNET_ROOT') or ''):
        folder = os.path.join(base, 'dotnet', 'shared', 'Microsoft.WindowsDesktop.App') if base else ''
        if folder and os.path.isdir(folder) and any(name.startswith('9.') for name in os.listdir(folder)):
            return True
    return False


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
OURS = re.compile(r'(KJA_PACK_[A-Z]\d{3}\.zip|KJA_PACK_INDEX\.json|KJA_live-[A-Za-z0-9._-]+\.json\.gz|KJA-own-archives\.zip|KJA-tools\.zip|SHA256SUMS_[A-Za-z0-9._-]+\.txt)')


SETUP_VERSION = 25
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


def fetch(url, binary=False):
    import urllib.request
    with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=60) as r:
        data = r.read()
    return data if binary else json.loads(data)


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
        elif kind == 'waiting-for-clicks':
            sink('%s  Automatic downloads are done. Waiting for you: %s file(s) need your click in the download window. '
                 'Setup continues by itself when they are in.\n' % (time.strftime('%H:%M:%S'), ev.get('missing') or '?'))
        elif kind == 'failed':
            sink('%s  NOT downloaded: %s (%s)\n' % (time.strftime('%H:%M:%S'), name, ev.get('reason') or ''))
        elif kind == 'progress' and time.time() - last > 20:
            last = time.time()
            got, size = ev.get('bytes') or 0, ev.get('total') or 0
            sink('%s  downloading %s  %.0f / %.0f MB\n' % (time.strftime('%H:%M:%S'), name, got / 1e6, size / 1e6))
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
            for n, a in sorted(assets.items()) if OURS.fullmatch(n) and n in sums and not n.startswith('SHA256SUMS_')]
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


def options(action, values, deep=False):
    return argparse.Namespace(action=action, manifest=values.get('manifest') or manifest_path(), dest=values['dest'],
                              packs=[pack_folder()], originals=original_folders(values['originals']),
                              k2=values['k2'], k1=values['k1'], ja=values['ja'], swtor=values['swtor'], retail=[],
                              tools=tools_folder(), report=None, deep=deep, ignore_space=False,
                              version=None, no_finish=False, no_shortcut=False, no_hd_movies=bool(values.get('no_hd_movies')))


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


def run_engine(action, values, sink, deep=False):
    """Returns (exit code, message)."""
    problem = check_dest(values['dest'])
    if problem:
        return 9, problem
    if action == 'update':
        if not os.path.isfile(os.path.join(values['dest'], '.kja-setup', 'installed.json')):
            return 9, 'Kotor Academy is not installed in that folder. Choose the folder you installed it to.'
    elif action != 'download' and not (values.get('manifest') or manifest_path()):
        return 9, 'The file list (manifest folder) is missing next to this program.'
    os.makedirs(values['dest'], exist_ok=True)
    log = open(os.path.join(values['dest'], 'KJA_SETUP_LOG.txt'), 'a', encoding='utf-8')
    old = sys.stdout, sys.stderr
    sys.stdout = sys.stderr = Writer(sink, log)
    try:
        print(time.strftime('%Y-%m-%d %H:%M:%S'), 'Kotor Academy Setup:', action)
        if action == 'download':
            missing = download_all(values, sys.stdout.write)
            if missing:
                print('Still missing %d mod archive(s): %s' % (len(missing), ', '.join(missing[:8])))
                print('Download those from their pages into the "Downloaded mod archives" folder, then press Install / Repair.')
                return 1, ''
            action = 'install'
            code = engine.Setup(options(action, values, deep)).run()
        elif action == 'update':
            code = updater.upgrade(['--game', os.path.join(values['dest'], 'game'), '--offer', update_folder()], allow_unsigned=True)
        else:
            stale = stale_packs() if action in ('install', 'finish') else []
            if stale:
                text = ('%s in the Setup folder %s from an earlier Kotor Academy release (or only partly downloaded). '
                        'Press Download and install: it replaces %s with the file from the current release and then installs.'
                        % (', '.join(stale), 'is' if len(stale) == 1 else 'are', 'it' if len(stale) == 1 else 'them'))
                print(text)
                return 9, text
            code = engine.Setup(options(action, values, deep)).run()
        if code in (0, 3):
            remember(values['dest'])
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
    tk.Checkbutton(root, variable=hd, bg=BG, fg=TEXT, selectcolor='#0c0d10', activebackground=BG, activeforeground=TEXT,
                   font=('Segoe UI', 10), anchor='w', justify='left',
                   text='Upscaled cutscenes (1080p HD remaster, about 22 GB more to download). Untick to keep the game\'s original '
                        'cutscenes.').pack(fill='x', padx=18, pady=(8, 0))
    note = tk.Label(root, fg=DIM, bg=BG, font=('Segoe UI', 9), justify='left', anchor='w',
                    text='Download and install fetches everything itself (about 60 GB of downloads, about 38 GB without the upscaled '
                         'cutscenes; a window opens for the few '
                         'files that need a click or a sign-in). Needs about 210 GB free while installing; the launcher then '
                         'optimises it to about 70 GB. Your own game folders are only read. Close KOTOR and Jedi Academy first.')
    note.pack(fill='x', padx=20, pady=(8, 4))
    if not dotnet_desktop9():
        tk.Label(root, fg='#e0a040', bg=BG, font=('Segoe UI', 9, 'bold'), justify='left', anchor='w',
                 text='The Kotor Academy launcher needs Microsoft .NET 9 Desktop Runtime (x64), which is not installed on this PC. '
                      'Get it from https://dotnet.microsoft.com/download/dotnet/9.0 before you press Play.').pack(fill='x', padx=20)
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
                    status.set({0: 'Done. Start the game with the "Kotor Academy" shortcut (Desktop or Start menu).',
                                1: 'Some files could not be placed. See the log; press Install / Repair to continue.',
                                2: 'Files are installed, but enrolling for the launcher failed. See the log.',
                                3: 'Installed. The launch check reported a problem. See the log.'}.get(code, message or 'Stopped.'))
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
        target = os.path.join(os.path.dirname(os.path.abspath(argv[argv.index('--game') + 1])), 'KJA_SETUP_LOG.txt')
    try:
        log = open(target, 'a', encoding='utf-8') if target else None
    except OSError:
        log = None
    old = sys.stdout, sys.stderr
    sys.stdout = sys.stderr = Writer(lambda text: None, log)
    try:
        print(time.strftime('%Y-%m-%d %H:%M:%S'), 'Kotor Academy Setup:', 'update run by the player' if allow_unsigned else 'launcher update')
        return updater.upgrade(argv, allow_unsigned=allow_unsigned)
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
        if sys.argv[1] == 'launcher-upgrade':
            return upgrade_logged(sys.argv[2:])
        if sys.argv[1] == 'setup-self-update':
            return finish_self_update(sys.argv[2:])
        if sys.stdout is None:
            sys.stdout = sys.stderr = open(os.devnull, 'w')
        return engine.main()
    window()
    return 0


if __name__ == '__main__':
    sys.exit(main())
