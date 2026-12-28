"""Kotor Academy direct Setup (engine v020b Dec 5 2026: Setup's own record is written before the launch check; a plain line when the drive is not NTFS; engine v020 Dec 5 2026: Windows file compression (XPRESS8K) while installing on NTFS + identical movies of the two campaigns stored once (hard link), so the install peaks near its final size; engine v017 Dec 4 2026: a GOG variant may set version / candidate; files a variant replaces are always hashed. v016: GOG variant (X = patched own retail file); v015: optional upscaled cutscenes; v013: + C containers rebuilt from skeleton + parts, A/I slices).

Brings an install folder to the exact reference state described by a manifest. Every file comes from one of:
  R  the player's own retail game folders (found by content hash)
  M  a resource inside one of the player's retail game containers
  A  a member of an original mod archive the player downloaded        (7-Zip / zip)
  I  a member of an original Inno Setup installer the player downloaded (innoextract)
  P  the Kotor Academy content pack
  X  one of the player's own retail files with a variant's byte patches applied (GOG game program)
  C  a container rebuilt from its skeleton (ours) + resources taken from any of the above
Every written file is checked against its SHA-256. Re-running continues an interrupted install and repairs changed files.

  plan     report what is present / missing, write nothing
  install  place every missing or wrong file (also: repair)
  verify   hash every installed file against the manifest
"""
import argparse, ctypes, gzip, hashlib, json, os, queue, re, shutil, subprocess, sys, tempfile, threading, time, zipfile

import kja_language_v001 as languages

BLOCK = 8 << 20
# v015: optional original archives -> the retail folder (inside the KOTOR II folder) that holds a same-name fallback.
OPTIONAL_ORIGINALS = {'663f66ea05de510ab84c9afb66b00f5cee320d5f01a0436b8f24d9273d617cbe': 'Movies'}   # k2rs_30fps_1920x1080.7z
import kja_profile_v003 as profiles

JUNK = ('.ds_store',)
# v020: compression while installing, with the launcher storage job's rules (StorageMaintenance.cs SkipDirs / SkipExt).
COMPRESS_SKIP_DIRS = {'movies', 'saves', 'ja_home', '.kja-setup', '.kja-setup-work', 'gameinprogress', 'logs', 'log'}
COMPRESS_SKIP_EXT = {'.ini', '.log', '.cfg', '.txt', '.json', '.bik', '.tmp', '.kjatmp', '.part', '.pk3', '.wav', '.mp3', '.kjalink'}
COMPRESSED = 0.6         # on-disk share assumed for a compressible file in the space check (measured Dec 4: 0.45-0.6)
BACKLOG = 4 << 30        # placed but not yet compressed: at most this much
LOW_SPACE = 3 << 30      # below this much free space, placing waits for the compressor


STORAGE_DISABLED = 'storage_disabled_v3.flag'
STORAGE_PLACEMENTS = 'storage_placements_v3.json'


def write_storage_record(state, name, data):
    os.makedirs(lp(state), exist_ok=True)
    fd, temp = tempfile.mkstemp(prefix='.kja-storage-', suffix='.tmp', dir=lp(state))
    try:
        with os.fdopen(fd, 'wb') as stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temp, lp(os.path.join(state, name)))
    finally:
        if os.path.lexists(temp):
            os.unlink(temp)


def storage_opted_out(state, requested):
    if requested:
        write_storage_record(state, STORAGE_DISABLED, b'compression disabled\n')
    return os.path.lexists(lp(os.path.join(state, STORAGE_DISABLED)))


def setup_wof_query():
    try:
        query = ctypes.WinDLL('WofUtil.dll', winmode=0x800).WofIsExternalFile
    except (AttributeError, OSError):
        return lambda path: False

    def backed(path):
        external, provider, length = ctypes.c_int(), ctypes.c_uint(), ctypes.c_uint(8)
        info = (ctypes.c_uint * 2)()
        result = query(ctypes.c_wchar_p(lp(path)), ctypes.byref(external), ctypes.byref(provider), info, ctypes.byref(length))
        return result == 0 and external.value != 0 and provider.value == 2 and info[0] == 2

    return backed


def is_movie(path):
    p = path.replace('\\', '/').lower()
    return p.endswith('.bik') and '/movies/' in p


def compressible(rel):
    parts = rel.replace('\\', '/').lower().split('/')
    return not (set(parts[:-1]) & COMPRESS_SKIP_DIRS) and os.path.splitext(parts[-1])[1] not in COMPRESS_SKIP_EXT


def is_wine():
    """True under Wine / Proton (Linux, SteamOS). Wine reports every Linux drive as NTFS, but there is no NTFS
    compression there, so Setup treats the drive as plain: full-size install, files copied (LINUX64-P1)."""
    if os.name != 'nt':
        return False
    if os.environ.get('STEAM_COMPAT_DATA_PATH'):
        return True
    try:
        return hasattr(ctypes.WinDLL('ntdll.dll'), 'wine_get_version')
    except (AttributeError, OSError):
        return False


UI_FONT = 'Arial' if is_wine() else 'Segoe UI'   # LINUX85-P7: Proton has no Segoe UI


def readable_font_under_wine():
    """LINUX85-P7: Wine's own font table: Arial stands in for Segoe UI in the launcher and the mod windows."""
    if is_wine():
        import winreg
        try:
            with winreg.CreateKey(winreg.HKEY_CURRENT_USER, r'Software\Wine\Fonts\Replacements') as key:
                winreg.SetValueEx(key, 'Segoe UI', 0, winreg.REG_SZ, 'Arial')
        except OSError:
            pass


def can_link(folder):
    """LINUX85-P4: True when two names in this folder can share one file (ext4, btrfs; not exFAT)."""
    first, second = (os.path.join(folder, '.kja-linktest-%d-%d' % (os.getpid(), n)) for n in (1, 2))
    try:
        with open(lp(first), 'wb') as stream:
            stream.write(b'kja')
        os.link(lp(first), lp(second))
        return os.stat(lp(second)).st_nlink == 2
    except OSError:
        return False
    finally:
        for name in (second, first):
            try:
                os.remove(lp(name))
            except OSError:
                pass


def is_ntfs(path):
    if os.name != 'nt' or is_wine():
        return False
    root = os.path.splitdrive(os.path.abspath(path))[0] + '\\'
    name = ctypes.create_unicode_buffer(64)
    try:
        ok = ctypes.windll.kernel32.GetVolumeInformationW(ctypes.c_wchar_p(root), None, 0, None, None, None, name, 64)
    except (AttributeError, OSError):
        return False
    return bool(ok) and name.value.upper() == 'NTFS'


def cluster_size(path):
    """v020: bytes per allocation unit of the drive. exFAT drives can use 1 MB units, so 169,000 small files take far more room
    than their bytes."""
    if os.name != 'nt':
        return 4096
    root = os.path.splitdrive(os.path.abspath(path))[0] + '\\'
    spc, bps, free_c, total_c = (ctypes.c_ulong() for _ in range(4))
    try:
        ok = ctypes.windll.kernel32.GetDiskFreeSpaceW(ctypes.c_wchar_p(root), ctypes.byref(spc), ctypes.byref(bps),
                                                      ctypes.byref(free_c), ctypes.byref(total_c))
    except (AttributeError, OSError):
        return 4096
    return spc.value * bps.value if ok and spc.value * bps.value > 0 else 4096


class Compressor:
    """v020: compresses placed files on a worker thread (compact.exe, 40 files per call). Best effort: a file compact cannot compress
    stays as it is (the launcher's storage job tries again later). Placing waits while the backlog is over BACKLOG, or while free space
    is under LOW_SPACE and the backlog is not empty."""
    def __init__(self, dest):
        self.dest = dest.rstrip('/') + '/'
        self.q = queue.Queue()
        self.cv = threading.Condition()
        self.backlog = 0
        self.done = 0
        self.failed = 0
        self.pending = set()
        self.backed = setup_wof_query()
        self.thread = threading.Thread(target=self.work, daemon=True)
        self.thread.start()

    def low(self):
        try:
            return shutil.disk_usage(self.dest).free < LOW_SPACE
        except OSError:
            return False

    def add(self, path, feedback=None):
        rel = path[len(self.dest):] if path.startswith(self.dest) else path
        if not compressible(rel):
            return
        try:
            size = os.path.getsize(lp(path))
        except OSError:
            with self.cv:
                self.pending.add(rel)
            return
        if size < 8192:
            return
        with self.cv:
            while self.backlog > BACKLOG or (self.backlog and self.low()):
                if feedback:
                    feedback('backlog')
                self.cv.wait(5)
                if feedback:
                    feedback('resume-placement')
            self.backlog += size
        self.q.put((path, size))

    def work(self):
        stop = False
        while not stop:
            item = self.q.get()
            if item is None:
                break
            batch = [item]
            while len(batch) < 40:
                try:
                    more = self.q.get(timeout=0.5)
                except queue.Empty:
                    break
                if more is None:
                    stop = True
                    break
                batch.append(more)
            paths = [p.replace('/', '\\') for p, _ in batch if os.path.isfile(lp(p))]
            if paths:
                try:
                    subprocess.run(['compact.exe', '/c', '/exe:xpress8k', '/i', '/q'] + paths, stdout=subprocess.DEVNULL,
                                   stderr=subprocess.DEVNULL, creationflags=0x08000000, timeout=3600)
                except (OSError, subprocess.SubprocessError):
                    pass
            unresolved = [p[len(self.dest):] for p, _ in batch if not self.backed(p)]
            with self.cv:
                self.done += len(batch) - len(unresolved)
                self.failed += len(unresolved)
                self.pending.update(unresolved)
                self.backlog -= sum(size for _, size in batch)
                self.cv.notify_all()

    def close(self):
        self.q.put(None)
        self.thread.join()


def lp(path):
    path = os.path.abspath(path)
    if os.name == 'nt' and not path.startswith('\\\\?\\'):
        return '\\\\?\\' + path
    return path


def shown(original):
    """v018: a retail path as the player knows it (the build PC recorded some under its KOTORModSync copy, .modsync/checkpoints/)."""
    rel = original.replace(chr(92), '/')
    return rel[len('.modsync/checkpoints/'):] if rel.lower().startswith('.modsync/checkpoints/') else rel


def say(*parts):
    print(time.strftime('%H:%M:%S'), *parts, flush=True)


# v048 (Dec 23 2026, COORD): Microsoft's Visual C++ 2015-2022 runtime. The game add-ons (x86, loaded into the game) and the JKA mode program
# (x64) need it. Setup installs it only when it is missing or older than 14.40, from the Microsoft installers inside Setup (checksums pinned
# here), with one plain sentence before. A failure never stops the install; Setup says what to do.
VC_RUNTIME_MIN = (14, 40)
VC_REDIST = {'x86': ('VC_redist.x86.exe', '067b997e8e2d444eda6f5adce816fcab23154192c4c04f8eebb24b01a757f4bf'),
             'x64': ('VC_redist.x64.exe', '7aca0477c32519e54d888102ecf02495c8c05f83d61858a73bf75958ddc29835')}


def vc_runtime_missing():
    import winreg
    need = []
    for arch, view in (('x86', winreg.KEY_WOW64_32KEY), ('x64', winreg.KEY_WOW64_64KEY)):
        installed, version = 0, (0, 0)
        try:
            with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, 'SOFTWARE\\Microsoft\\VisualStudio\\14.0\\VC\\Runtimes\\' + arch, 0,
                                winreg.KEY_READ | view) as key:
                installed = winreg.QueryValueEx(key, 'Installed')[0]
                version = (int(winreg.QueryValueEx(key, 'Major')[0]), int(winreg.QueryValueEx(key, 'Minor')[0]))
        except (OSError, ValueError):
            pass
        if not installed or version < VC_RUNTIME_MIN:
            need.append(arch)
    return need


def vc_redist_path(name):
    for folder in (getattr(sys, '_MEIPASS', ''), os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.abspath(__file__)), 'vcredist')):
        if folder and os.path.isfile(os.path.join(folder, name)):
            return os.path.join(folder, name)
    return ''


def ensure_vc_runtime(feedback=None):
    if is_wine():   # LINUX88-P13: Proton brings its own Visual C++ runtime; Microsoft's installer would only hold Setup up there
        say('Visual C++ runtime: Linux / SteamOS (Proton) brings its own.')
        return 'proton'
    try:
        need = vc_runtime_missing()
    except Exception as error:   # never stop an install over this check
        say('Visual C++ runtime: could not be checked (%s); Setup goes on.' % type(error).__name__)
        return 'unknown'
    if not need:
        say('Visual C++ runtime: Microsoft Visual C++ 14.40 or newer is already installed.')
        return 'present'
    line = ("Setup now installs Microsoft's Visual C++ runtime (%s), which the game's add-ons need; Windows may ask you to allow it."
            % ' and '.join(need))
    say(line)
    if feedback:
        feedback('phase', 'Installing the Visual C++ runtime', line)
    result = 'installed'
    for arch in need:
        name, want = VC_REDIST[arch]
        path = vc_redist_path(name)
        if not path or sha_file(path) != want:
            say('Visual C++ runtime (%s): the installer inside Setup is missing or damaged. Install "Microsoft Visual C++ Redistributable '
                '2015-2022 (%s)" from microsoft.com, then play.' % (arch, arch))
            result = 'failed'
            continue
        try:
            code = subprocess.run([path, '/install', '/quiet', '/norestart'], timeout=900).returncode
        except (OSError, subprocess.TimeoutExpired) as error:
            code = type(error).__name__
        if code in (0, 1638):
            say('Visual C++ runtime (%s): installed.' % arch if code == 0 else 'Visual C++ runtime (%s): a newer one is already there.' % arch)
        elif code == 3010:
            say('Visual C++ runtime (%s): installed. Restart Windows once before you play.' % arch)
            result = 'restart'
        else:
            say('Visual C++ runtime (%s): not installed (%s; for example the Windows question was answered No). Install "Microsoft Visual C++ '
                'Redistributable 2015-2022 (%s)" from microsoft.com, or run Setup again, before you play.' % (arch, code, arch))
            result = 'failed'
    return result


def sha_file(path):
    h = hashlib.sha256()
    if is_wine():   # LINUX85-P12: open() asks Wine ten questions per file, and every new 8 MB block costs 4 ms there
        f = os.open(lp(path), os.O_RDONLY | os.O_BINARY | os.O_NOINHERIT)
        try:
            while block := os.read(f, 1 << 16):
                h.update(block)
        finally:
            os.close(f)
        return h.hexdigest()
    with open(lp(path), 'rb') as f:
        for block in iter(lambda: f.read(BLOCK), b''):
            h.update(block)
    return h.hexdigest()


def walk(top):
    stack = [top]
    while stack:
        here = stack.pop()
        try:
            it = os.scandir(lp(here))
        except OSError:
            continue
        with it:
            for entry in it:
                full = here + '/' + entry.name
                if entry.is_dir(follow_symlinks=False):
                    stack.append(full)
                elif entry.is_file(follow_symlinks=False):
                    yield full, entry.stat().st_size, entry.stat().st_mtime


BS = chr(92)
TAIL = b'(?![A-Za-z0-9_-])'


class Relocator:
    """Rewrites the reference machine's folders to the install folders inside flagged text files."""

    def __init__(self, reference, dest, mapping=None):
        ref_base = reference.replace(BS, '/').rstrip('/')
        new_base = os.path.abspath(dest).replace(BS, '/').rstrip('/')
        rows = [(ref_base + '/' + a.strip('/'), new_base + '/' + b.strip('/')) for a, b in (mapping or [])]
        rows.sort(key=lambda r: -len(r[0]))
        rows.append((ref_base, new_base))
        self.fwd, self.back = [], []
        for ref, new in rows:
            for sep in (BS + BS, BS, '/'):
                a, b = ref.replace('/', sep).encode(), new.replace('/', sep).encode()
                self.fwd.append((re.compile(re.escape(a) + TAIL, re.I), b))
        for ref, new in sorted(rows, key=lambda r: -len(r[1])):
            for sep in (BS + BS, BS, '/'):
                a, b = ref.replace('/', sep).encode(), new.replace('/', sep).encode()
                self.back.append((re.compile(re.escape(b) + TAIL, re.I), a))

    def forward(self, data):
        for pattern, b in self.fwd:
            data = pattern.sub(lambda m, b=b: b, data)
        return data

    def backward(self, data):
        for pattern, a in self.back:
            data = pattern.sub(lambda m, a=a: a, data)
        return data



# v020c (Dec 6 2026): the shortcut step's time limit and outcome (read by the Setup window for its last line)
SHORTCUT_SECONDS = 25
LAST_SHORTCUT = None
LAST_LAUNCHER = None

# LINK93 (Dec 24 2026, a player's new install: "A destination has multiple hard links: ...KotorAcademy.exe"): the start program refuses a
# file of ours that has a second name on the drive. Setup never links these files; another program on that PC did. Setup now gives
# such a file its own copy before the start program looks (also for a release whose start program still refuses).
OWN_FILES = ('game/.kja/runtime/setup/KotorAcademy.exe', 'game/.kja/runtime/setup/_internal/installer/data/update_trust_v001.json',
             'game/.kja/runtime/launcher/paired-launch-roots-v001.json', 'game/.kja/current.json',
             'game/.kja/state/portable-selection-v001.json', 'ja/base/kja_modules_install_MODRT01_v001.json',
             'ja_k1/base/kja_modules_install_MODRT01_v001.json', 'game/swkotor2.ini', 'k1game/swkotor2.ini', 'k1game/steam_appid.txt')
OWN_PINS = 'game/.kja/runtime/setup/_internal/installer/data/direct_pins_v001.json'


def own_copy(path):
    """This name gets its own file with the same bytes and time; any other name keeps the old file untouched."""
    temp = path + '.kjatmp'
    if shutil.disk_usage(os.path.dirname(path)).free < os.path.getsize(lp(path)) + (32 << 20):
        raise OSError('the drive is full')
    try:
        shutil.copy2(lp(path), lp(temp))
        if sha_file(temp) != sha_file(path):
            raise OSError('the copy differs')
        for wait in (0.25, 0.5, 1, 2, 0):
            try:
                os.replace(lp(temp), lp(path))
                break
            except PermissionError:
                if not wait:
                    raise OSError('another program is using it') from None
                time.sleep(wait)
    finally:
        if os.path.lexists(lp(temp)):
            os.remove(lp(temp))


def other_places(path):
    """Only the top folder of the other names: enough to recognise the program, and no private folder names in a posted log."""
    try:
        done = subprocess.run(['fsutil.exe', 'hardlink', 'list', os.path.abspath(path)], capture_output=True, text=True, errors='replace',
                              stdin=subprocess.DEVNULL, creationflags=0x08000000, timeout=20)
        own = os.path.splitdrive(os.path.abspath(path))[1].casefold()
        tops = {n.split(os.sep)[1] for n in map(str.strip, done.stdout.splitlines()) if n.startswith(os.sep) and n.casefold() != own}
    except (OSError, ValueError, IndexError, subprocess.SubprocessError):
        tops = set()
    return ', '.join(sorted(tops)) or 'unknown'


def own_names(dest, tell=None):
    """Every file the start program insists on having to itself, and the saves. Never stops Setup: what cannot be repaired is named."""
    tell = tell or say
    rels = list(OWN_FILES)
    try:
        with open(lp(dest + '/' + OWN_PINS), encoding='utf-8') as f:
            rels += [leaf for host in json.load(f)['host_files'].values() for leaf in host]
    except (OSError, ValueError, KeyError, AttributeError, TypeError):
        pass
    for top in ('game/saves', 'game/cloudsaves', 'k1game/saves', 'k1game/cloudsaves'):
        for here, _, names in os.walk(dest + '/' + top):
            rels += [os.path.relpath(os.path.join(here, n), dest) for n in names]
    inside = os.path.normcase(os.path.realpath(dest)) + os.sep
    for rel in rels:
        path = os.path.join(os.path.abspath(dest), os.path.normpath(rel))
        try:
            if os.lstat(lp(path)).st_nlink < 2 or not os.path.normcase(os.path.realpath(path)).startswith(inside):
                continue   # one name, or a folder link that leaves the installation (the start program refuses that)
            places = other_places(path)
            own_copy(path)
            tell('Own copy made:', rel.replace(os.sep, '/'), '| it had a second name on this drive, in the top folder:', places)
        except FileNotFoundError:
            continue
        except OSError as error:
            tell('Own copy NOT made:', rel.replace(os.sep, '/'), '(%s). Close other programs, keep some space free, then press Finish only.' % error)


def enroll_own(command, cwd, dest, tell):
    """LINK93b (Dec 25 2026, a player's log: the refusal came back after every fresh copy): when the start program refuses a file
    of ours because it has a second name, give that file (and every guarded file) its own copy again and ask again, 3 times.
    The last refusal is explained in one plain line with the top folder of the other name (never a full path)."""
    done = subprocess.run(command, capture_output=True, text=True, cwd=cwd)
    inside = os.path.normcase(os.path.realpath(dest)) + os.sep
    for attempt in (1, 2, 3):
        text = (done.stdout or '') + (done.stderr or '')
        if done.returncode == 0 or 'multiple hard links' not in text:
            return done
        tell('Enroll refused a file that has a second name on this drive; Setup gives it its own copy again (try %d of 3).' % attempt)
        time.sleep(2 * attempt)
        found = re.search(r'multiple hard links: ([^\r\n]+)', text)
        path = found.group(1).strip() if found else ''
        try:
            if path and os.path.normcase(os.path.realpath(path)).startswith(inside) and os.lstat(lp(path)).st_nlink > 1:
                own_copy(path)
        except OSError as error:
            tell('Own copy NOT made (%s). Close other programs, keep some space free, then press Finish only.' % error)
        own_names(dest, tell)
        done = subprocess.run(command, capture_output=True, text=True, cwd=cwd)
    text = (done.stdout or '') + (done.stderr or '')
    if done.returncode != 0 and 'multiple hard links' in text:
        found = re.search(r'multiple hard links: ([^\r\n]+)', text)
        path = found.group(1).strip() if found else ''
        where = other_places(path) if path and os.path.exists(path) else 'unknown'
        tell('Another program on this PC keeps giving a Kotor Academy file a second name (top folder of the other name: %s). '
             'Backup, sync and file-deduplication programs do this. Pause that program, then press Finish only in Setup, '
             'and tell us its name.' % where)
    return done


class Setup:
    def __init__(self, args):
        self.args = args
        with gzip.open(args.manifest) as f:
            self.m = json.load(f)
        if self.m['schema'] != 'kja.direct.manifest.v1':
            raise SystemExit('Unknown manifest')
        if (self.m.get('variant') or self.m.get('exe_patches')) and getattr(args, 'gog_objects', None) is None:
            raise SystemExit('This manifest needs authenticated GOG Setup media.')
        self.dest = os.path.abspath(args.dest).replace('\\', '/')
        self.work = self.dest + '/.kja-setup-work'
        self.reloc = Relocator(self.m['reference'], self.dest, self.m.get('relocate_map'))
        self.relocate = set(self.m.get('relocate', []))
        self.soft = set(self.m.get('soft', []))
        self.force = set()
        # v020d (Setup v40, Dec 16 2026): with no readable record of what this folder holds (an earlier install that never
        # finished, or a folder from another tool) a same-size file proves nothing: every file already present is hashed
        # before it is kept (relocated rows compared in release form). A fresh empty folder costs nothing extra.
        self.unrecorded = False
        # Files whose content changed since the build recorded in this install are re-checked by hash,
        # so a same-size replacement is never mistaken for an up-to-date file.
        try:
            with gzip.open(self.dest + '/.kja-setup/manifest.json.gz') as f:
                before = {row[0].casefold(): row[2] for row in json.load(f)['files']}
            self.force = {rel for rel, size, sha in self.m['files']
                          if rel not in self.soft and before.get(rel.casefold(), sha) != sha}
        except (OSError, ValueError, KeyError):
            self.unrecorded = True
        self.reserve = (30 << 30) if self.unrecorded else (5 << 30)   # v048: 5 GB over a recorded install (GOG)
        self.index_override = None
        self.skip_optional = bool(getattr(args, 'no_hd_movies', False))
        self.skipped = []
        self.keep_original = {}
        try:
            with open(lp(self.dest + '/.kja-setup/original_cutscenes.json'), encoding='utf-8') as f:
                self.keep_original = dict(json.load(f))
        except (OSError, ValueError, TypeError):
            pass
        profiles.configure(self, sha_file)
        self.size = {}
        self.places = {}
        for rel, size, sha in self.m['files']:
            self.size[sha] = size
            self.places.setdefault(sha, []).append(rel)
        self.parts = self.m.get('parts', {})
        for sha, size in self.parts.items():
            self.size.setdefault(sha, size)
        self.store = self.work + '/parts'
        self.failed = {}
        self.placed = 0
        self.bytes_placed = 0
        self.reported_placements = 0
        self.fresh = []      # v020: placed by the step that is still running
        self.storage_placed = set()
        self.comp = None
        self.ntfs = self.links = False   # LINUX85-P4: links = identical files may share storage (Windows: same as ntfs)
        self.unfilled = set()   # LINUX85-P8: names Linux created as empty files, not placed yet
        self.linked = self.shared_links = 0

    # ---------- state ----------
    lists = None       # LINUX85-P11: folder listings while missing() or stamp() runs under Wine

    def listed(self, rel):
        '''LINUX85-P11: what one listing of the folder says about a file. False = not there, None = has to be asked itself.'''
        folder, _, name = rel.rpartition('/')
        if folder not in self.lists:
            try:
                with os.scandir(lp(self.dest + '/' + folder)) as found:
                    self.lists[folder] = {e.name.lower(): e.stat(follow_symlinks=False) for e in found}
            except FileNotFoundError:
                self.lists[folder] = {}
            except OSError:
                self.lists[folder] = None
        known = self.lists[folder]
        st = None if known is None else known.get(name.lower(), False)
        return None if st and st.st_file_attributes & 0x410 else st   # a link or a folder

    def good(self, rel, sha, deep):
        path = self.dest + '/' + rel
        st = None if self.lists is None else self.listed(rel)
        if st is False:
            return False
        try:
            st = st or os.stat(lp(path))
        except OSError:
            return False
        if rel in self.force:
            deep = True
        elif rel in self.soft:
            return True
        elif self.skip_optional and rel in self.keep_original:
            return True
        if rel in self.relocate:
            if not deep:
                return True
            with open(lp(path), 'rb') as f:
                data = f.read()
            # v023 (Dec 15 2026): release bytes put back unrelocated also map back to the release sha; require the
            # installed copy to be relocated already, so Verify/Repair rewrites it (K1 JKA 'module-held', L24).
            return self.reloc.forward(data) == data and hashlib.sha256(self.reloc.backward(data)).hexdigest() == sha
        if st.st_size != self.size[sha]:
            return False
        return (not deep) or sha_file(path) == sha

    def missing(self, deep=False):
        feedback = getattr(self.args, 'setup_feedback', None)
        if feedback:
            feedback('phase', 'Verifying installed files', f'{len(self.m["files"]):,} release files to check')
        need = {}
        # v017: files a GOG variant replaces are always hashed (a converted GOG DLL has the Steam build's size, so a size check
        # would keep a Steam build on a GOG game program)
        hashed = {rel.casefold() for rel in (self.m.get('variant') or {}).get('rows', [])}
        self.lists = {} if is_wine() else None   # LINUX85-P11
        for index, (rel, size, sha) in enumerate(self.m['files'], 1):
            if not self.good(rel, sha, deep or rel.casefold() in hashed):
                need.setdefault(sha, []).append(rel)
            if deep and index % 10000 == 0:
                say('verified', index, 'of', len(self.m['files']), 'files;', sum(map(len, need.values())), 'wrong or missing')
            if feedback and (index % 1000 == 0 or index == len(self.m['files'])):
                feedback('checked', index, len(self.m['files']))
        self.lists = None
        return need

    # ---------- placing ----------
    def linux_names(self, need):
        '''LINUX85-P8: when Wine does not find a name exactly as written, it reads the whole folder (18 ms in Override). One call to Linux
        creates the missing names of the big folders as empty files, so every later step finds them at once.'''
        listed, done = self.work + '/names', self.work + '/names.done'
        if os.path.isfile(lp(self.dest + '/.kja-setup/installed.json')):
            return   # playable already: an interrupted repair must not leave empty names in it
        if os.path.isfile(lp(listed)):   # an interrupted run left empty names behind: this run fills or removes them
            with open(lp(listed), 'rb') as f:
                self.unfilled.update(f.read().decode('utf-8', 'replace').split('\0')[:-1])
        folders, names = {}, []
        for rels in need.values():
            for rel in rels:
                folders.setdefault(os.path.dirname(rel), []).append(rel)
        for folder, rels in folders.items():
            if len(rels) > 2000:
                os.makedirs(lp(self.dest + '/' + folder), exist_ok=True)
                there = {name.casefold() for name in os.listdir(lp(self.dest + '/' + folder))}
                names += [rel for rel in rels if os.path.basename(rel).casefold() not in there]
        self.unfilled.update(names)
        self.unfilled.difference_update(*[rels for sha, rels in self.places.items() if not self.size[sha]])   # empty on purpose
        if not names:
            return
        try:
            unix = ctypes.CDLL('kernel32').wine_get_unix_file_name   # Wine's own; Windows does not have it
            unix.argtypes, unix.restype = [ctypes.c_wchar_p], ctypes.c_char_p
            home = unix(os.path.abspath(self.dest)).decode()
            with open(lp(listed), 'wb') as f:
                f.write(b''.join(rel.encode() + b'\0' for rel in self.unfilled.union(names)))
            if os.path.lexists(lp(done)):
                os.remove(lp(done))
            ctypes.windll.kernel32.WinExec(subprocess.list2cmdline([
                'Z:\\bin\\sh', '-c', 'cd "$1" && xargs -0 touch -a -- < .kja-setup-work/names && echo ok > .kja-setup-work/names.done', 'sh', home]).encode(), 0)
            # a Linux program has no Windows handle to wait for (Popen stumbles over that): the file names.done says when it is finished
            for _ in range(600):
                if os.path.exists(lp(done)):
                    say('Linux / SteamOS (Proton): prepared %d file names in the large folders' % len(names))
                    return
                time.sleep(0.1)
        except (AttributeError, OSError, UnicodeError) as error:
            say('Linux / SteamOS (Proton): file names not prepared (%s)' % error)
        say('Linux / SteamOS (Proton): placing files takes longer on this drive')

    def write_temp(self, rel):
        final = self.dest + '/' + rel
        os.makedirs(lp(os.path.dirname(final)), exist_ok=True)
        if is_wine():   # LINUX85-P8: never search a folder with 50,000 files for a temporary name (files are placed one after the other)
            self.unfilled.discard(rel)
            return final, self.work + '/place.kjatmp'
        return final, final + '.kjatmp'

    def swap(self, source, final):
        # v020: a file an antivirus scan or indexer holds open for a moment (WinError 32) is retried for about 30 s.
        for attempt in range(16):
            try:
                try:
                    os.replace(lp(source), lp(final))
                except PermissionError:
                    if not os.path.exists(lp(final)):
                        raise
                    # A program in use (the launcher that started an update) can be renamed aside, then replaced.
                    aside = final + '.old-' + time.strftime('%Y%m%d%H%M%S')
                    os.replace(lp(final), lp(aside))
                    os.replace(lp(source), lp(final))
                break
            except PermissionError:
                if attempt == 15:
                    raise
                time.sleep(min(0.25 * (attempt + 1), 3))
        self.fresh.append(final)

    def settle(self):
        """v020: files the finished step placed go to the compressor (never while that step may still read them)."""
        if self.comp is not None:
            for path in self.fresh:
                self.comp.add(path, getattr(self.args, 'setup_feedback', None))
                rel = path[len(self.dest) + 1:]
        for path in self.fresh:
            rel = path[len(self.dest) + 1:]
            if rel not in self.soft and rel not in self.relocate and compressible(rel):
                self.storage_placed.add(rel)
        self.fresh = []
        feedback = getattr(self.args, 'setup_feedback', None)
        if feedback and self.placed - self.reported_placements >= 1000:
            self.reported_placements = self.placed
            feedback('placed', self.placed, self.bytes_placed)

    def copies(self, final, sha, rels):
        shared = self.links and profiles.share(self, self.size[sha], rels)
        for i, rel in enumerate(rels[1:], 1):
            if shared and i % profiles.BATCH == 0:
                self.dup(final, rel, copy_only=True)
                final = self.dest + '/' + rel
            else:
                self.dup(final, rel, shared)

    def dup(self, final, rel, shared=False, copy_only=False):
        """Link only to a verified first placement. A failed link falls back to an independent copy."""
        other, temp = self.write_temp(rel)
        if os.path.lexists(lp(temp)):
            os.remove(lp(temp))
        # LINK93: one list decides what may ever share storage: fixed game data, never a program, settings, record or save
        if not copy_only and profiles.STATIC.fullmatch(rel) and (shared or (self.links and is_movie(final) and is_movie(other))):
            try:
                os.link(lp(final), lp(temp))
            except OSError:
                pass
            else:
                self.swap(temp, other)
                if shared:
                    self.fresh.pop()  # the first name already queues this file for compression
                    self.shared_links += 1
                else:
                    self.linked += 1
                return
        shutil.copyfile(lp(final), lp(temp))
        self.swap(temp, other)

    def stored(self, sha):
        try:
            return os.path.getsize(lp(self.store + '/' + sha)) == self.size[sha]
        except OSError:
            return False

    def sliced(self, sha, data):
        opts = self.m['sources'][sha][3] if len(self.m['sources'][sha]) > 3 and isinstance(self.m['sources'][sha][3], dict) else {}
        if 'slice' in opts:
            offset, size = opts['slice']
            return data[offset:offset + size]
        return data

    def place_bytes(self, sha, data, rels):
        if hashlib.sha256(data).hexdigest() != sha:
            return False
        if sha in self.parts and not self.stored(sha):
            os.makedirs(lp(self.store), exist_ok=True)
            with open(lp(self.store + '/' + sha + '.kjatmp'), 'wb') as f:
                f.write(data)
            os.replace(lp(self.store + '/' + sha + '.kjatmp'), lp(self.store + '/' + sha))
        share = self.links and profiles.share(self, len(data), rels)
        for rel in (rels[:1] if share else rels):
            final, temp = self.write_temp(rel)
            if os.path.lexists(lp(temp)):
                os.remove(lp(temp))
            with open(lp(temp), 'xb') as f:
                f.write(self.reloc.forward(data) if rel in self.relocate else data)
            self.swap(temp, final)
            self.placed += 1
            self.bytes_placed += len(data)
        if share:
            self.copies(final, sha, rels)
            self.placed += len(rels) - 1
            self.bytes_placed += len(data) * (len(rels) - 1)
        self.settle()
        return True

    def place_file(self, sha, source, rels, move=False):
        """source is a file already known (or about to be checked) to carry sha."""
        if sha in self.parts or any(rel in self.relocate for rel in rels) or self.size[sha] <= BLOCK:
            with open(lp(source), 'rb') as f:
                return self.place_bytes(sha, f.read(), rels)
        final, temp = self.write_temp(rels[0])
        if os.path.lexists(lp(temp)):
            os.remove(lp(temp))
        h = hashlib.sha256()
        if move:
            with open(lp(source), 'rb') as f:
                for block in iter(lambda: f.read(BLOCK), b''):
                    h.update(block)
            if h.hexdigest() != sha:
                return False
            self.swap(source, final)
        else:
            with open(lp(source), 'rb') as f, open(lp(temp), 'wb') as out:
                for block in iter(lambda: f.read(BLOCK), b''):
                    h.update(block)
                    out.write(block)
            if h.hexdigest() != sha:
                os.remove(lp(temp))
                return False
            self.swap(temp, final)
        self.copies(final, sha, rels)
        self.placed += len(rels)
        self.bytes_placed += self.size[sha] * len(rels)
        self.settle()
        return True

    def fail(self, sha, why):
        self.failed[sha] = {'why': why, 'source': self.m['sources'][sha][:3], 'first': self.places.get(sha, ['(part of a container)'])[0],
                            'bytes': self.size.get(sha, 0)}

    # ---------- inputs ----------
    def cached_hashes(self, name):
        path = self.work + '/' + name
        try:
            with open(lp(path)) as f:
                return path, json.load(f)
        except (OSError, ValueError):
            return path, {}

    def find_by_hash(self, folders, wanted, label):
        """wanted: {sha: size}. Returns {sha: path} by hashing only files whose size matches."""
        sizes = {}
        for sha, size in wanted.items():
            sizes.setdefault(size, set()).add(sha)
        # Steam can replace a language file without changing its size or timestamp.
        # Only the shortlisted retail files need a fresh hash. Keep the archive cache.
        cache_path, cache = (None, {}) if label == 'retail' else self.cached_hashes('hashes_' + label + '.json')
        found, hashed, dirty, told = {}, 0, False, 0
        for folder in folders:
            for path, size, mtime in walk(folder.replace('\\', '/')):
                if size not in sizes or sizes[size] <= found.keys():
                    continue
                key = '%s|%d|%d' % (path, size, int(mtime))
                sha = cache.get(key)
                if sha is None:
                    sha = cache[key] = sha_file(path)
                    hashed += size
                    dirty = True
                    if hashed - told > (2 << 30):
                        told = hashed; say(label, "hashed %.1f GB" % (hashed / 1e9))
                if sha in wanted:
                    found.setdefault(sha, path)
        if cache_path and dirty and not self.args.dry:
            os.makedirs(lp(self.work), exist_ok=True)
            with open(lp(cache_path), 'w') as f:
                json.dump(cache, f)
        return found

    def tool(self, name):
        for folder in [self.args.tools, os.path.dirname(os.path.abspath(sys.argv[0])) + '/tools',
                       'C:/Program Files/7-Zip', 'C:/Program Files (x86)/7-Zip']:
            if folder and os.path.isfile(os.path.join(folder, name)):
                return os.path.join(folder, name)
        return None

    # ---------- sources ----------
    def from_retail(self, need):
        todo = {sha: rels for sha, rels in need.items() if self.m['sources'][sha][0] == 'R'}
        if not todo:
            return
        folders = [f for f in [self.args.k2, self.args.k1, self.args.ja, *self.args.retail] if f]
        say('Looking for', len(todo), 'retail files in', len(folders), 'game folders')
        found = self.find_by_hash(folders, {sha: self.size[sha] for sha in todo}, 'retail')
        backup = self.from_backup({sha: self.size[sha] for sha in todo if sha not in found})   # v018
        for sha, rels in todo.items():
            if sha in backup:
                if not self.args.dry and not self.place_bytes(sha, backup[sha], rels):
                    self.fail(sha, 'retail file in the KOTORModSync backup differs')
                continue
            if sha not in found and all(rel.rsplit('/', 1)[-1].casefold() in JUNK for rel in rels):
                self.skipped.extend(rels)   # a Mac folder file: nothing reads it
            elif sha not in found:
                self.fail(sha, 'not found in your game folders (different game version?)')
            elif not self.args.dry and not self.place_file(sha, found[sha], rels):
                self.fail(sha, 'retail file changed while copying')
        say('Retail:', len(todo) - sum(1 for s in todo if s in self.failed), 'of', len(todo), 'objects ready')

    def from_members(self, need):
        todo = {sha: rels for sha, rels in need.items() if self.m['sources'][sha][0] == 'M'}
        if not todo:
            return
        apps = {'208580': self.args.k2, '32370': self.args.k1}
        checked, changed, existing = {}, {}, {}
        for sha, rels in todo.items():
            _, app, original, original_sha, offset, size = self.m['sources'][sha]
            key = (app, original)
            if key not in checked:
                checked[key], existing[key] = self.retail_path(apps.get(app), original, original_sha)
                if checked[key] is None:
                    checked[key] = self.backup_container(original, original_sha)   # v018
            if checked[key] is None:
                changed.setdefault(key, []).append(sha)
                continue
            if self.args.dry:
                continue
            with open(lp(checked[key]), 'rb') as f:
                f.seek(offset)
                data = f.read(size)
            if not self.place_bytes(sha, data, rels):
                self.fail(sha, 'retail container member differs: ' + shown(original))
        # A container the player's mods changed: look the members up by size and hash instead of by offset.
        for (app, original), shas in changed.items():
            path = existing.get((app, original))
            found = {} if self.args.dry or not path else self.scan_members(path, set(shas))
            for sha in shas:
                if not (sha in found and self.place_bytes(sha, found[sha], todo[sha])):
                    self.fail(sha, 'retail container missing or modified: ' + shown(original))
            say('Modified retail container', shown(original) + ':', sum(1 for s in shas if s not in self.failed), 'of', len(shas), 'objects found inside')
        say('Retail container members:', len(todo) - sum(1 for s in todo if s in self.failed), 'of', len(todo), 'objects ready')

    # v018 Dec 4 2026: KOTORModSync keeps an untouched copy of the game in <game>/.modsync/last_good_backup.zip.
    def backup_zips(self):
        if getattr(self, '_backups', None) is None:
            self._backups = []
            for root in [self.args.k2, self.args.k1]:
                path = root and os.path.join(root, '.modsync', 'last_good_backup.zip')
                if path and os.path.isfile(lp(path)):
                    try:
                        z = zipfile.ZipFile(lp(path))
                        self._backups.append((path, z, {i.filename.replace(chr(92), '/').lower(): i for i in z.infolist()
                                                         if not i.is_dir()}))
                        say('KOTORModSync backup found:', path, '(%d files)' % len(self._backups[-1][2]))
                    except (OSError, zipfile.BadZipFile, ValueError):
                        pass
        return self._backups

    def from_backup(self, wanted):
        """wanted {sha: size}: whole files found in the KOTORModSync backups, {sha: bytes}."""
        found = {}
        if not wanted:
            return found
        sizes = {}
        for sha, size in wanted.items():
            sizes.setdefault(size, set()).add(sha)
        for path, z, index in self.backup_zips():
            for info in index.values():
                if info.file_size in sizes and not sizes[info.file_size] <= found.keys():
                    try:
                        data = z.read(info)
                    except (OSError, zipfile.BadZipFile, ValueError, RuntimeError):
                        continue
                    sha = hashlib.sha256(data).hexdigest()
                    if sha in wanted and sha not in found:
                        found[sha] = data
        if found:
            say('From the KOTORModSync backup:', len(found), 'of', len(wanted), 'original files')
        return found

    def backup_container(self, original, want_sha):
        """A retail container whose game-folder copy is missing or modified: the backup's copy (checked by SHA-256), extracted to
        the work folder. Returns its path or None."""
        rel = shown(original).replace(chr(92), '/').lower()
        for path, z, index in self.backup_zips():
            info = index.get(rel)
            if not info:
                continue
            target = self.work + '/backup/' + want_sha
            if os.path.isfile(lp(target)) and sha_file(target) == want_sha:
                return target
            h = hashlib.sha256()
            os.makedirs(lp(self.work + '/backup'), exist_ok=True)
            try:
                with z.open(info) as f, open(lp(target + '.kjatmp'), 'wb') as o:
                    for block in iter(lambda: f.read(1 << 20), b''):
                        h.update(block)
                        o.write(block)
            except (OSError, zipfile.BadZipFile, ValueError, RuntimeError):
                continue
            if h.hexdigest() != want_sha:
                os.remove(lp(target + '.kjatmp'))
                continue
            os.replace(lp(target + '.kjatmp'), lp(target))
            say('From the KOTORModSync backup:', shown(original))
            return target
        return None

    @staticmethod
    def retail_path(root, original, want_sha):
        """(path whose SHA-256 is want_sha or None, first existing candidate or None). Candidates: the recorded path, then - for a
        ModSync checkpoint copy (.modsync/checkpoints/...) - the same file at its normal place, where a clean Steam install keeps it."""
        if not root:
            return None, None
        rel = original.replace(chr(92), '/')
        cands = [rel]
        if rel.lower().startswith('.modsync/checkpoints/'):
            cands.append(rel[len('.modsync/checkpoints/'):])
        first = None
        for c in cands:
            path = root + '/' + c
            if os.path.isfile(lp(path)):
                first = first or path
                if sha_file(path) == want_sha:
                    return path, path
        return None, first

    def scan_members(self, path, wanted):
        found = {}
        try:
            if os.path.getsize(lp(path)) > (1 << 30):
                return found
            with open(lp(path), 'rb') as f:
                data = f.read()
            if data[:8] not in (b'MOD V1.0', b'ERF V1.0'):
                return found
            count = int.from_bytes(data[16:20], 'little')
            table = int.from_bytes(data[28:32], 'little')
            sizes = {self.size[sha] for sha in wanted}
            for i in range(min(count, 200000)):
                at = table + 8 * i
                offset, size = int.from_bytes(data[at:at + 4], 'little'), int.from_bytes(data[at + 4:at + 8], 'little')
                if size in sizes:
                    blob = data[offset:offset + size]
                    sha = hashlib.sha256(blob).hexdigest()
                    if sha in wanted:
                        found[sha] = blob
        except (OSError, ValueError):
            pass
        return found

    def from_exe_patch(self, need):
        """v016: X rows - the player's own retail file (by hash) + the variant's byte patches, checked by sha256."""
        todo = {sha: rels for sha, rels in need.items() if self.m['sources'][sha][0] == 'X'}
        if not todo:
            return
        patches = self.m.get('exe_patches', {})
        bases = {self.m['sources'][sha][1]: self.m['sources'][sha][2] for sha in todo}
        folders = [f for f in [self.args.k2, self.args.k1, *self.args.retail] if f]
        if getattr(self.args, 'gog_objects', None) is not None:
            retail = os.path.join(self.args.k2, 'swkotor2.exe')
            found = {sha_file(retail): retail}
        else:
            found = self.find_by_hash(folders, bases, 'retail')
        for sha, rels in todo.items():
            _, base, size, name = self.m['sources'][sha][:4]
            if base not in found:
                self.fail(sha, 'your game program was not found or differs from the supported GOG version')
                continue
            if self.args.dry:
                continue
            with open(lp(found[base]), 'rb') as f:
                data = bytearray(f.read())
            ok = hashlib.sha256(data).hexdigest() == base and name in patches
            for off, old, new in patches.get(name, []):
                old, new = bytes.fromhex(old), bytes.fromhex(new)
                if len(old) != len(new) or bytes(data[off:off + len(old)]) != old:
                    ok = False
                    break
                data[off:off + len(new)] = new
            if not ok or not self.place_bytes(sha, bytes(data), rels):
                self.fail(sha, 'patching your game program did not give the expected result')
        say('Game program:', len(todo) - sum(1 for s in todo if s in self.failed), 'of', len(todo), 'ready')

    def from_packs(self, need):
        qualified = getattr(self.args, 'gog_objects', None)
        todo = {sha: rels for sha, rels in need.items()
                if self.m['sources'][sha][0] == 'P' or
                (sha in self.failed and (qualified is None or self.m['sources'][sha][0] != 'X'))}
        if not todo:
            return
        index = qualified
        if index is None:
            index = {}
            for folder in self.args.packs:
                try:
                    with open(os.path.join(folder, 'INDEX.json')) as f:
                        for sha, part in json.load(f)['objects'].items():
                            index.setdefault(sha, os.path.join(folder, part))
                except OSError:
                    pass
        by_part = {}
        for sha in todo:
            if sha in index:
                by_part.setdefault(index[sha], []).append(sha)
            elif sha not in self.failed:
                self.fail(sha, 'content pack part missing')
        feedback = getattr(self.args, 'setup_feedback', None)
        for number, part in enumerate(sorted(by_part), 1):
            if feedback:
                feedback('pack', number, len(by_part))
            if not os.path.isfile(part):
                for sha in by_part[part]:
                    if sha not in self.failed:
                        self.fail(sha, 'content pack part missing: ' + os.path.basename(part))
                continue
            if self.args.dry:
                for sha in by_part[part]:
                    self.failed.pop(sha, None)
                continue
            with zipfile.ZipFile(part) as z:
                for sha in by_part[part]:
                    rels = todo[sha]
                    ok = False
                    if self.size[sha] <= (256 << 20) or any(r in self.relocate for r in rels):
                        ok = self.place_bytes(sha, z.read('o/' + sha), rels)
                    else:
                        final, temp = self.write_temp(rels[0])
                        h = hashlib.sha256()
                        if os.path.lexists(lp(temp)):
                            os.remove(lp(temp))
                        with z.open('o/' + sha) as src, open(lp(temp), 'xb') as out:
                            for block in iter(lambda: src.read(BLOCK), b''):
                                h.update(block)
                                out.write(block)
                        if h.hexdigest() == sha:
                            self.swap(temp, final)
                            self.copies(final, sha, rels)
                            self.settle()
                            self.placed += len(rels)
                            self.bytes_placed += self.size[sha] * len(rels)
                            ok = True
                        else:
                            os.remove(lp(temp))
                    if ok:
                        self.failed.pop(sha, None)
                    else:
                        self.fail(sha, 'content pack object damaged')
            say('Pack', os.path.basename(part), 'done;', self.placed, 'files placed, %.1f GB' % (self.bytes_placed / 1e9))

    def from_containers(self, todo):
        if not todo or self.args.dry:
            return
        built = 0
        for sha, rels in todo.items():
            _, skeleton, rows = self.m['sources'][sha]
            missing = [p for p in [skeleton] + [row[2] for row in rows] if not self.stored(p)]
            if missing:
                self.fail(sha, 'container part missing: %d of %d (see the failed parts)' % (len(missing), len(rows) + 1))
                continue
            with open(lp(self.store + '/' + skeleton), 'rb') as f:
                skel = f.read()
            out, used, cur = bytearray(), 0, 0
            for offset, size, part in sorted(rows):
                take = offset - cur
                out += skel[used:used + take]
                used += take
                with open(lp(self.store + '/' + part), 'rb') as f:
                    out += f.read()
                cur = offset + size
            out += skel[used:]
            if self.place_bytes(sha, bytes(out), rels):
                self.failed.pop(sha, None)
                built += 1
            else:
                self.fail(sha, 'rebuilt container differs')
        say('Containers rebuilt:', built, 'of', len(todo))

    def take_extracted(self, folder, wanted, by_name):
        """Match extracted files to wanted digests: by member name first, then by size + hash."""
        names, by_size = {}, {}
        for path, size, _ in walk(folder):
            names[path[len(folder) + 1:].casefold()] = path
            by_size.setdefault(size, []).append(path)
        got = set()
        for sha, member in by_name.items():
            path = names.get(member.replace('\\', '/').casefold())
            if path and self.place_extracted(sha, path, wanted[sha]):
                got.add(sha)
        for sha in set(wanted) - got:
            for path in by_size.get(self.size[sha], []):
                if os.path.isfile(lp(path)) and sha_file(path) == sha and self.place_file(sha, path, wanted[sha]):
                    got.add(sha)
                    break
        return got

    def place_extracted(self, sha, path, rels):
        if not os.path.isfile(lp(path)):
            return False
        spec = self.m['sources'][sha]
        if len(spec) > 3 and isinstance(spec[3], dict) and 'slice' in spec[3]:
            offset, size = spec[3]['slice']
            with open(lp(path), 'rb') as f:
                f.seek(offset)
                return self.place_bytes(sha, f.read(size), rels)
        if os.path.getsize(lp(path)) == self.size[sha]:
            # v020: an extracted movie that goes to both campaigns is moved into place once and hard-linked (no 40 GB copy)
            if self.place_file(sha, path, rels, move=(len(rels) == 1 or (self.links and all(is_movie(r) for r in rels)))
                               and not any(r in self.relocate for r in rels)):
                return True
        if os.path.getsize(lp(path)) < (64 << 20):
            with open(lp(path), 'rb') as f:
                data = f.read()
            fixed = data.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
            if len(fixed) == self.size[sha] and self.place_bytes(sha, fixed, rels):
                return True
        return False

    def from_originals(self, need):
        todo = {sha: rels for sha, rels in need.items() if self.m['sources'][sha][0] in ('A', 'I')}
        if not todo:
            return
        groups = {}
        for sha in todo:
            groups.setdefault(self.m['sources'][sha][1], []).append(sha)
        catalog = self.m['originals']
        say('Checking', len(groups), 'original downloads')
        have = self.find_by_hash(self.args.originals, {osha: catalog[osha]['bytes'] for osha in groups
                                                      if not (self.skip_optional and osha in OPTIONAL_ORIGINALS)}, 'originals')
        self.missing_originals = [dict(catalog[osha], sha256=osha) for osha in groups
                                  if osha not in have and osha not in OPTIONAL_ORIGINALS]
        seven, inno = self.tool('7z.exe'), self.tool('innoextract.exe')
        for number, (osha, shas) in enumerate(sorted(groups.items(), key=lambda kv: catalog[kv[0]]['name'].casefold()), 1):
            name = catalog[osha]['name']
            feedback = getattr(self.args, 'setup_feedback', None)
            if feedback and osha in have:
                feedback('extract', number, len(groups), name)
            if osha not in have and osha in OPTIONAL_ORIGINALS:
                self.use_retail_instead(osha, shas, todo)
                continue
            if osha not in have:
                for sha in shas:
                    self.fail(sha, 'original download missing: ' + name)
                continue
            if self.args.dry:
                continue
            wanted = {sha: todo[sha] for sha in shas}
            by_name = {sha: self.m['sources'][sha][2] for sha in shas}
            got = set()
            archive = have[osha]
            kind = self.m['sources'][shas[0]][0]
            with open(lp(archive), 'rb') as f:
                magic = f.read(4)
            if kind == 'A' and magic[:2] == b'PK':
                try:
                    with zipfile.ZipFile(archive) as z:
                        for sha, member in by_name.items():
                            try:
                                info = z.getinfo(member)
                            except KeyError:
                                continue
                            if info.file_size > (512 << 20):
                                continue
                            data = self.sliced(sha, z.read(info))
                            if self.place_bytes(sha, data, wanted[sha]):
                                got.add(sha)
                            else:
                                fixed = data.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
                                if self.place_bytes(sha, fixed, wanted[sha]):
                                    got.add(sha)
                except (zipfile.BadZipFile, NotImplementedError, RuntimeError, OSError):
                    pass
            left = {sha: wanted[sha] for sha in shas if sha not in got}
            if left:
                temp = self.work + '/x_' + osha[:16]
                shutil.rmtree(lp(temp), ignore_errors=True)
                os.makedirs(lp(temp), exist_ok=True)
                listed = False
                if kind == 'I':
                    if inno:
                        languages = []
                        for sha in shas:
                            language = self.m['sources'][sha][3].get('language')
                            if language not in languages:
                                languages.append(language)
                        for extra in ([], ['--collisions', 'rename-all']):
                            for language in languages:
                                pending = {sha: rels for sha, rels in left.items() if sha not in got}
                                if not pending:
                                    break
                                shutil.rmtree(lp(temp), ignore_errors=True)
                                os.makedirs(lp(temp), exist_ok=True)
                                cmd = [inno, '--extract', '--silent', '--lowercase', '--output-dir', temp] + extra
                                if language:
                                    cmd += ['--language', language]
                                subprocess.run(cmd + [archive], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                                got |= self.take_extracted(temp, pending, {sha: by_name[sha] for sha in pending})
                        shutil.rmtree(lp(temp), ignore_errors=True)
                        os.makedirs(lp(temp), exist_ok=True)
                elif seven:
                    listfile = temp + '.list'
                    with open(lp(listfile), 'w', encoding='utf-8') as f:
                        for sha in left:
                            f.write(by_name[sha].replace('/', '\\') + '\n')
                    subprocess.run([seven, 'x', '-y', '-spd', '-scsUTF-8', '-bso0', '-bsp0', '-o' + temp, archive, '@' + listfile],
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                    listed = True
                got |= self.take_extracted(temp, left, {sha: by_name[sha] for sha in left})
                left = {sha: rels for sha, rels in left.items() if sha not in got}
                if left and listed:
                    shutil.rmtree(lp(temp), ignore_errors=True)
                    os.makedirs(lp(temp), exist_ok=True)
                    subprocess.run([seven, 'x', '-y', '-bso0', '-bsp0', '-o' + temp, archive], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                    got |= self.take_extracted(temp, left, {sha: by_name[sha] for sha in left})
                shutil.rmtree(lp(temp), ignore_errors=True)
                try:
                    os.remove(lp(temp + '.list'))
                except OSError:
                    pass
            for sha in shas:
                if sha not in got:
                    self.fail(sha, 'could not reproduce from ' + name)
                else:
                    for rel in wanted[sha]:
                        self.keep_original.pop(rel, None)
            say('[%d/%d] %s: %d of %d objects' % (number, len(groups), name[:60], len(got), len(shas)),
                '| placed %.1f GB' % (self.bytes_placed / 1e9))

    def use_retail_instead(self, osha, shas, todo):
        """The upscaled cutscenes are not here (or not wanted): copy the game's own cutscene of the same name."""
        if self.restore_hd:
            for sha in shas:
                self.fail(sha, 'The HD cutscenes are missing. Choose Download and install to add them.')
            return
        sub = OPTIONAL_ORIGINALS[osha]
        name = self.m['originals'][osha]['name']
        folder = os.path.join(self.args.k2 or '', sub)
        try:
            names = {n.casefold(): n for n in os.listdir(lp(folder))}
        except OSError:
            names = {}
        used = 0
        for sha in shas:
            member = self.m['sources'][sha][2].replace(chr(92), '/').rsplit('/', 1)[-1]
            found = names.get(member.casefold())
            if not found:
                self.fail(sha, 'original download missing: %s (and your KOTOR II %s folder has no %s)' % (name, sub, member))
                continue
            source = os.path.join(folder, found)
            for rel in todo[sha]:
                self.keep_original[rel] = member
                if self.args.dry:
                    continue
                final, temp = self.write_temp(rel)
                try:
                    if os.path.getsize(lp(final)) == os.path.getsize(lp(source)):
                        continue
                except OSError:
                    pass
                shutil.copyfile(lp(source), lp(temp))
                self.swap(temp, final)
                self.placed += 1
                self.bytes_placed += os.path.getsize(lp(final))
                self.settle()
            used += 1
        say('Upscaled cutscenes %s: %s -> the game\'s original cutscenes are used (%d of %d)'
            % ('not ticked' if self.skip_optional else 'not downloaded', name, used, len(shas)))

    def save_originals(self):
        path = self.dest + '/.kja-setup/original_cutscenes.json'
        if not self.keep_original and not os.path.isfile(lp(path)):
            return
        os.makedirs(lp(os.path.dirname(path)), exist_ok=True)
        with open(lp(path + '.tmp'), 'w', encoding='utf-8') as f:
            json.dump(self.keep_original, f, indent=1, sort_keys=True)
        os.replace(lp(path + '.tmp'), lp(path))

    # ---------- actions ----------
    def run(self):
        action = self.args.action
        if action != 'plan':
            languages.require(self.dest, self.args.k1, self.args.k2)
        self.missing_originals = []
        if action == 'verify':
            self.skip_optional = True   # files that use the original cutscenes on purpose are not "wrong"
            wrong = self.missing(deep=True)
            say('VERIFY', 'PASS' if not wrong else 'DIFFERENCES', len(self.m['files']), 'files;', sum(map(len, wrong.values())), 'wrong or missing')
            self.report({'action': 'verify', 'wrong': [[rel, sha] for sha, rels in wrong.items() for rel in rels][:5000]})
            return 0 if not wrong else 1
        if action == 'finish':
            return self.finish()
        self.args.dry = action == 'plan'
        if self.args.dry and getattr(self.args, 'profile', None):
            plan = dict(profile=self.preset, off=sorted(self.off), files=len(self.m['files']),
                        logical_bytes=sum(row[1] for row in self.m['files']),
                        projected_ntfs_bytes=profiles.estimate(self, self.places, compressible, is_movie, COMPRESSED))
            say('PLAN', json.dumps(plan))
            if not any((self.args.k1, self.args.k2, self.args.ja, self.args.retail, self.args.originals, self.args.packs)):
                if self.args.report:
                    self.report(plan)
                return 0
        if action == 'install':
            if not os.path.abspath(self.dest).isascii() and not os.path.isfile(lp(self.dest + '/.kja-setup/installed.json')):
                raise SystemExit('Choose an install folder whose path uses only plain English letters, numbers and signs. '
                                 'Jedi Academy cannot read other letters in its path.')
            self.preflight()
        no_compress = action == 'install' and storage_opted_out(self.dest + '/.kja-setup', getattr(self.args, 'no_compress', False) or is_wine())
        if not self.args.dry:
            os.makedirs(lp(self.work), exist_ok=True)
        if self.unrecorded and not self.args.deep and os.path.isdir(lp(self.dest)) and any(os.scandir(lp(self.dest))):
            say('This folder has no record of an earlier finished install: checking every file already there (this takes longer).')
        need = self.missing(deep=self.args.deep or self.unrecorded)
        say(self.m['candidate'] + ':', len(self.m['files']), 'files;', sum(map(len, need.values())), 'to place,',
            '%.1f GB' % (sum(self.size[s] * len(r) for s, r in need.items()) / 1e9))
        if need and not self.args.dry:
            free = shutil.disk_usage(self.dest).free
            counted = {s: r for s, r in need.items() if not (self.skip_optional and self.m['sources'][s][0] in ('A', 'I')
                                                              and self.m['sources'][s][1] in OPTIONAL_ORIGINALS)}
            unit = cluster_size(self.dest)   # v020: every file takes whole allocation units
            wanted = sum(-(-self.size[s] // unit) * unit * len(r) for s, r in counted.items())
            if unit > 65536:
                say('This drive stores files in %d KB blocks, so small files take more room than their size: about %.0f GB needed, '
                    '%.0f GB free' % (unit // 1024, (wanted + self.reserve) / 1e9, free / 1e9))
            # v020: on NTFS, files are compressed as they are placed and identical movies are stored once
            self.ntfs = self.links = action == 'install' and is_ntfs(self.dest)
            if action == 'install' and not self.ntfs and is_wine():
                self.links = can_link(self.dest)
                if self.links:   # LINUX85-P4: every preset shares what Lite and Custom share on Windows
                    self.shared = True
                    wanted = profiles.estimate(self, counted, compressible, is_movie, 1)
                say('Linux / SteamOS (Proton): %s: about %.0f GB needed, %.0f GB free'
                    % ('files both campaigns use are stored once' if self.links else
                       'this drive cannot store identical files once, so the install keeps its full size',
                       (wanted + (30 << 30)) / 1e9, free / 1e9))
            elif action == 'install' and not self.ntfs:   # v020b
                say('This drive is not NTFS, so files cannot be compressed while they are installed: the install keeps its full '
                    'size. An NTFS drive needs far less room.')
            if self.ntfs and not no_compress:
                self.comp = Compressor(self.dest)
                if self.shared:
                    wanted = profiles.estimate(self, counted, compressible, is_movie, COMPRESSED) + BACKLOG
                else:
                    wanted = int(sum(self.size[s] * (1 if all(is_movie(x) for x in r) else len(r)) *
                                     (COMPRESSED if compressible(r[0]) else 1.0) for s, r in counted.items())) + BACKLOG
                say('Files are compressed (Windows file compression) while they are installed: about %.0f GB needed, %.0f GB free'
                    % ((wanted + self.reserve) / 1e9, free / 1e9))
            feedback = getattr(self.args, 'setup_feedback', None)
            if feedback:
                feedback('headroom', free, wanted + self.reserve)
            if free < wanted + self.reserve and not self.args.ignore_space:
                raise SystemExit('Not enough free space: need %.0f GB, have %.0f GB' % ((wanted + self.reserve) / 1e9, free / 1e9))
        containers = {sha: rels for sha, rels in need.items() if self.m['sources'][sha][0] == 'C'}
        for sha in containers:
            spec = self.m['sources'][sha]
            for part in [spec[1]] + [row[2] for row in spec[2]]:
                if not self.stored(part):
                    need.setdefault(part, [])
        if containers:
            say('Rebuilding', len(containers), 'containers from', sum(1 for s in need if s in self.parts), 'parts')
        feedback = getattr(self.args, 'setup_feedback', None)
        if feedback:
            feedback('phase', 'Installing files', f'{sum(map(len, need.values())):,} files to place')
        if self.off and not self.args.dry and not os.path.exists(self.dest + '/.kja-setup/profile.json'):
            profiles.save(self, write_storage_record)  # resume a fresh Lite install after interruption
        if action == 'install' and is_wine():
            self.linux_names(need)   # LINUX85-P8
        self.from_retail(need)
        self.from_members(need)
        self.from_originals(need)
        self.from_exe_patch(need)
        self.from_packs({sha: rels for sha, rels in need.items() if self.m['sources'][sha][0] != 'C'})
        self.from_containers(containers)
        if not self.args.dry:
            self.save_originals()
        if self.skipped:
            say('Skipped', len(self.skipped), 'Mac folder file(s) your game copy does not have:', ', '.join(self.skipped[:3]))
        summary = {'original_cutscenes': len(self.keep_original), 'skipped': self.skipped, 'action': action, 'candidate': self.m['candidate'], 'files': len(self.m['files']), 'placed': self.placed,
                   'bytes_placed': self.bytes_placed, 'failed_objects': len(self.failed),
                   'failed_files': sum(len(self.places.get(s, [])) for s in self.failed),
                   'missing_originals': self.missing_originals, 'failed': self.failed}
        self.settle()
        for rel in self.unfilled:   # LINUX85-P8: names that got no file (skipped or failed)
            if os.path.isfile(lp(self.dest + '/' + rel)) and not os.path.getsize(lp(self.dest + '/' + rel)):
                os.remove(lp(self.dest + '/' + rel))
        for name in ('/names', '/names.done'):
            if is_wine() and os.path.isfile(lp(self.work + name)):
                os.remove(lp(self.work + name))
        if feedback:
            feedback('placed', self.placed, self.bytes_placed)
        if self.comp is not None:
            say('Finishing file compression...')
            self.comp.close()
            say('Compressed %d files while installing (%d left for the launcher); %d movies stored once for both campaigns'
                % (self.comp.done, self.comp.failed, self.linked))
        summary.update(compressed_files=self.comp.done if self.comp else 0, linked_movies=self.linked, shared_links=self.shared_links)
        self.report(summary)
        self.placed_at = time.strftime('%H:%M')   # v020: for the launch check's explanation of a file that disappears afterwards
        say('RESULT', 'COMPLETE' if not self.failed else 'INCOMPLETE', '| placed', self.placed, 'files',
            '| failed objects', len(self.failed), '| missing originals', len(self.missing_originals))
        if feedback and self.failed:
            first = next(iter(self.failed.values()))
            feedback('placement-failed', first['first'], first['why'])
        if not self.failed and not self.args.dry:
            profiles.save(self, write_storage_record)
            shutil.rmtree(lp(self.store), ignore_errors=True)
            shutil.rmtree(lp(self.work + '/backup'), ignore_errors=True)   # v018: containers taken from the KOTORModSync backup
            with open(lp(self.dest + '/KJA_INSTALL_STATE.json'), 'w') as f:
                json.dump({'candidate': self.m['candidate'], 'manifest_sha256': sha_file(self.args.manifest),
                           'installed': time.strftime('%Y-%m-%dT%H:%M:%S'), 'files': len(self.full_files)}, f, indent=1)
        if not self.failed and action == 'install' and not self.args.no_finish:
            return self.finish()
        return 0 if not self.failed else 1

    # ---------- hand-over to the launcher ----------
    def swtor_root(self):
        root = self.args.swtor
        if not root:
            raise SystemExit('Star Wars: The Old Republic must be installed on this PC. Give its folder with --swtor.')
        root = os.path.abspath(root)
        client = os.path.join(root, 'swtor', 'retailclient', 'swtor.exe')
        if not os.path.isfile(client) or os.path.getsize(client) < (1 << 20):
            raise SystemExit('SWTOR client not found under ' + root + ' (swtor/retailclient/swtor.exe)')
        assets = os.path.realpath(os.path.join(root, 'Assets'))
        count = total = 0
        if os.path.isdir(assets):
            for name in os.listdir(assets):
                if name.startswith('swtor_main_') and name.endswith('.tor'):
                    size = os.path.getsize(os.path.join(assets, name))
                    if size >= (1 << 20):
                        count, total = count + 1, total + size
        if count < 3 or total < (64 << 20):
            raise SystemExit('SWTOR game archives are missing or incomplete under ' + root)
        return root

    def jka_root(self):
        root = os.path.abspath(self.args.ja or '')
        if os.path.basename(root).casefold() == 'gamedata':
            root = os.path.dirname(root)
        if not os.path.isfile(os.path.join(root, 'GameData', 'jasp.exe')):
            raise SystemExit('Jedi Academy not found (need the folder that contains GameData/jasp.exe)')
        return root

    def preflight(self):
        for name, marker in (('k2', 'swkotor2.exe'), ('k1', 'swkotor.exe')):
            folder = getattr(self.args, name)
            if not folder or not os.path.isfile(os.path.join(folder, marker)):
                raise SystemExit('KOTOR ' + ('II' if name == 'k2' else 'I') + ' not found: give its folder with --' + name)
        self.jka_root()
        self.swtor_root()
        inside = os.path.abspath(self.dest).casefold() + os.sep
        for folder in (self.args.k1, self.args.k2, self.jka_root(), self.swtor_root()):
            other = os.path.abspath(folder).casefold() + os.sep
            if inside.startswith(other) or other.startswith(inside):
                raise SystemExit('Choose an install folder outside your existing game folders: ' + folder)

    def identity(self):
        # the same build has the same identity however it was installed, so one update fits fresh and updated installations
        return self.index_override or self.m.get('release_index') or sha_file(self.args.manifest), rows_digest(self.full_files)

    def finish(self):
        global LAST_LAUNCHER, LAST_SHORTCUT
        feedback = getattr(self.args, 'setup_feedback', None)
        if feedback:
            feedback('phase', 'Finishing installation', 'Checking module records and preparing the launcher.')
        if os.name != 'nt':   # LINUX64-P3: the backend, launcher and game must share ONE Proton prefix (one wineserver)
            raise SystemExit('Kotor Academy runs on Linux / SteamOS only inside Proton: start KJA-Setup.exe in the same Proton '
                             'prefix as KOTOR II (Setup, the launcher and the game all in one prefix). It cannot be finished from '
                             'native Linux Python.')
        game = os.path.join(os.path.abspath(self.dest), 'game')
        backend = os.path.join(game, '.kja', 'runtime', 'setup', 'KotorAcademy.exe')
        launcher = os.path.join(game, '.kja', 'runtime', 'launcher', 'KotorAcademyExpandedGalaxy.exe')
        LAST_LAUNCHER = launcher
        for path in (backend, launcher):
            if not os.path.isfile(path):
                raise SystemExit('Install is incomplete: missing ' + path)
        self.vc_runtime = ensure_vc_runtime(feedback)   # v048
        self.stamp()
        own_names(self.dest)   # LINK93
        index, rows = self.identity()
        version = self.args.version or self.m.get('version') or 'v0.1.0'
        command = [backend, 'portable-enroll', '--game', game, '--k1', os.path.abspath(self.args.k1),
                   '--k2', os.path.abspath(self.args.k2), '--jka', self.jka_root(), '--swtor', self.swtor_root(),
                   '--build', self.m['candidate'], '--version', version, '--index-sha256', index, '--manifest-sha256', rows]
        done = enroll_own(command, os.path.dirname(backend), self.dest, say)   # LINK93b
        say('Enroll:', (done.stdout.strip() or done.stderr.strip())[:600])
        if done.returncode != 0:
            say('RESULT ENROLL FAILED (files are installed; fix the reported item and run the finish step again)')
            return 2
        # v020b: Setup's own record right after Enroll, so both records name the same release even if Setup is closed during the
        # launch check below (that left the launcher's updates refused on a player's install, Dec 5 2026)
        self.save_state(index, rows, version)
        authority = sha_file(os.path.join(os.path.dirname(launcher), 'paired-launch-roots-v001.json'))
        # The deep read-back is the same check as portable-verify, and it also saves the launch memo,
        # so the first Play after an install does not repeat it.
        check = subprocess.run([backend, 'portable-readback', '--game', game, '--authority-sha256', authority],
                               capture_output=True, text=True, cwd=os.path.dirname(backend))
        verdict = {}
        try:
            verdict = json.loads(check.stdout.strip().splitlines()[-1])
        except (ValueError, IndexError):
            say('Launch check output:', (check.stdout + check.stderr).strip()[-600:])
        for host, row in sorted(verdict.get('hosts', {}).items()):
            say('Launch check', host.upper() + ':', row.get('status'), row.get('reason') or '', row.get('required_rows') or '')
            if row.get('status') != 'READY_' + host.upper():
                self.explain_gone(row.get('reason') or '')   # v020
        self.renderer_off_under_wine()   # LINUX64-P2
        self.dll_order_under_wine()   # LINUX85-P4
        self.frame_times_under_wine()   # LINUX85-P6
        self.report({'action': 'finish', 'version': version, 'index_sha256': index, 'manifest_sha256': rows, 'vc_runtime': getattr(self, 'vc_runtime', None),
                     'enroll': done.stdout.strip(), 'launch_check': verdict, 'launch_check_exit': check.returncode})
        if is_wine():   # LINUX85-P4: no PowerShell there, and Steam is what starts the game
            LAST_SHORTCUT = 'steam'
            say('Shortcut: none on Linux / SteamOS. Start Kotor Academy from Steam, with the entry that started Setup')
        elif not self.args.no_shortcut:
            try:   # v020c: the shortcut never stops the finish step (GitHub #20)
                self.shortcut(launcher, game)
            except Exception as error:
                say('Shortcut: could not create the shortcut (%s). Start the game with %s' % (type(error).__name__, launcher))
        hosts = verdict.get('hosts', {})
        ok = (check.returncode == 0 and set(hosts) >= {'k1', 'k2'}
              and all(row.get('status') == 'READY_' + host.upper() for host, row in hosts.items()))
        if ok:
            self.storage_receipt(game, index)
        say('RESULT', 'READY TO PLAY' if ok else 'INSTALLED, LAUNCH CHECK REPORTED A PROBLEM', '| version', version)
        return 0 if ok else 3

    def dll_order_under_wine(self):
        """LINUX85-P4: the renderer starts through game/dinput8.dll. Wine takes its own dinput8.dll first unless the prefix
        says otherwise, so say it here, for swkotor2.exe only."""
        if not is_wine():
            return
        import winreg
        try:
            with winreg.CreateKey(winreg.HKEY_CURRENT_USER, r'Software\Wine\AppDefaults\swkotor2.exe\DllOverrides') as key:
                winreg.SetValueEx(key, 'dinput8', 0, winreg.REG_SZ, 'native,builtin')
            say('Linux / SteamOS (Proton): dinput8 = native,builtin set for swkotor2.exe')
        except OSError as error:
            say('Linux / SteamOS (Proton): could not set the DLL order for swkotor2.exe (%s)' % error)

    def frame_times_under_wine(self):
        """LINUX85-P6: under Wine / Proton the new renderer writes its frame times to odypbr.log every 10 s."""
        if not is_wine():
            return
        for camp in ('game', 'k1game'):
            path = os.path.join(os.path.abspath(self.dest), camp, 'odypbr', 'odypbr.ini')
            try:
                with open(lp(path), 'rb') as stream:
                    data = stream.read()
                new = re.sub(rb'(?m)^([ \t]*perf_log[ \t]*=[ \t]*)0(?![0-9])', rb'\g<1>1', data, count=1)
                if new != data:
                    with open(lp(path + '.new'), 'wb') as stream:
                        stream.write(new)
                    os.replace(lp(path + '.new'), lp(path))
            except OSError as error:
                say('Linux / SteamOS (Proton): the frame time log stays off in %s (%s)' % (camp, error))

    def renderer_off_under_wine(self):
        """LINUX64-P2: under Wine / Proton the remaster starts off ([Renderer] Enabled=0). Only a file byte-identical to its
        shipped row is changed, so a player's own edit (or our earlier one) is never overwritten."""
        if not is_wine():
            return
        shipped = {rel.replace('\\', '/').lower(): sha for rel, size, sha in self.m['files']}
        for camp in ('game', 'k1game'):
            path = os.path.join(os.path.abspath(self.dest), camp, 'patches', 'renderer-diligent.ini')
            try:
                with open(lp(path), 'rb') as stream:
                    data = stream.read()
            except OSError:
                continue
            if shipped.get(camp + '/patches/renderer-diligent.ini') != hashlib.sha256(data).hexdigest():
                continue
            lines, section, changed = data.splitlines(keepends=True), b'', False   # shipped file mixes LF and CRLF: keep each line's own
            for i, line in enumerate(lines):
                body = line.rstrip(b'\r\n')
                bare = body.strip()
                if bare.startswith(b'[') and bare.endswith(b']'):
                    section = bare[1:-1].strip().lower()
                elif section == b'renderer' and bare.split(b'=', 1)[0].strip().lower() == b'enabled' and bare != b'Enabled=0':
                    lines[i], changed = b'Enabled=0' + line[len(body):], True
            if changed:
                with open(lp(path), 'wb') as stream:
                    stream.write(b''.join(lines))
                say('Linux / SteamOS (Proton): the graphics remaster starts off in', camp, '(it needs Scroll Lock, untested under Proton)')

    def storage_receipt(self, game, index):
        # These are placements from this Setup run. The compact process exit is not a per-file receipt.
        state = self.dest + '/.kja-setup'
        if storage_opted_out(state, False):
            return
        try:
            pending = set(self.comp.pending) if self.comp is not None else set()
            # A repair can prove the exact affected file even when Setup already stored it compactly.
            try:
                with open(lp(state + '/storage_inflight_v3.json'), 'rb') as stream:
                    old = json.loads(stream.read(8193))
                interrupted = old['row']['path']
                if isinstance(interrupted, str):
                    pending.add(interrupted)
            except (OSError, ValueError, KeyError, TypeError):
                pass
            installed = state + '/installed.json'
            record = {'schema': 'kja.storage.placements.v3', 'index': index,
                      'installed': sha_file(installed), 'installedWritten': os.stat(lp(installed)).st_mtime_ns // 100 + 116444736000000000,
                      'current': sha_file(os.path.join(game, '.kja', 'current.json')),
                      'files': [row for row in self.m['files'] if row[0] in self.storage_placed and row[0] in pending
                                and 8192 <= row[1] <= 64 << 20]}
            data = json.dumps(record, ensure_ascii=True, separators=(',', ':')).encode('utf-8')
            if len(data) <= 24 << 20 and len(record['files']) <= 100_000:
                write_storage_record(state, STORAGE_PLACEMENTS, data)
        except OSError as error:
            say('Storage maintenance receipt unavailable:', type(error).__name__)

    def stamp(self):
        """The JKA-mode module records trust some files by size and modified time only (no hash on record).
        Give every recorded file inside this installation its recorded time, or those modules read as stale."""
        root = os.path.abspath(self.dest).casefold() + os.sep
        done = wrong = stamped = 0
        for rel in ('ja/base/kja_modules_install_MODRT01_v001.json', 'ja_k1/base/kja_modules_install_MODRT01_v001.json'):
            try:
                with open(lp(self.dest + '/' + rel), encoding='utf-8') as f:
                    rows = json.load(f).get('modules', [])
            except (OSError, ValueError):
                continue
            seen = {}
            for row in rows:
                fp = row.get('source_fingerprint') or {}
                for rec in list(fp.get('resources', {}).values()) + list(fp.get('module_sources', [])) + [fp.get('chitin_key') or {}]:
                    target, when = rec.get('path'), rec.get('mtime_ns')
                    if target and isinstance(when, int):
                        # v019: a file needs its recorded time only while one of its records has no sha256 (the check hashes the rest)
                        key = os.path.abspath(target)
                        seen[key] = (when, rec.get('size'), (key in seen and seen[key][2]) or not rec.get('sha256'))
            self.lists = {} if is_wine() else None   # LINUX85-P11
            for target, (when, size, need) in seen.items():
                if not target.casefold().startswith(root):
                    continue
                try:
                    st = None if self.lists is None else self.listed(target[len(root):].replace(os.sep, '/'))
                    if st is False:
                        raise FileNotFoundError(target)
                    st = st or os.stat(lp(target))
                    if size is not None and st.st_size != size:
                        wrong += 1
                        continue
                    if need and st.st_mtime_ns != when:
                        if os.stat(lp(target)).st_nlink > 1:   # LINK93: a new time must not reach the other campaign's file
                            own_copy(target)
                        os.utime(lp(target), ns=(when, when))
                        stamped += 1
                    done += 1
                except OSError:
                    wrong += 1
        self.lists = None
        say('Module records:', done, 'files checked,', stamped, 'time-stamped (records without a hash)'
            + (' | %d missing or different' % wrong if wrong else ''))

    def save_state(self, index, rows, version):
        state = self.dest + '/.kja-setup'
        os.makedirs(lp(state), exist_ok=True)
        kept = state + '/manifest.json.gz'
        if os.path.abspath(self.args.manifest) != os.path.abspath(kept):
            shutil.copyfile(lp(self.args.manifest), lp(kept + '.tmp'))
            os.replace(lp(kept + '.tmp'), lp(kept))
        for name, doc in (('selection.json', {'k1': os.path.abspath(self.args.k1), 'k2': os.path.abspath(self.args.k2),
                                             'ja': self.jka_root(), 'swtor': self.swtor_root()}),
                          ('installed.json', {'candidate': self.m['candidate'], 'version': version, 'index_sha256': index,
                                             'manifest_sha256': rows, 'files': len(self.full_files),
                                             'installed': time.strftime('%Y-%m-%dT%H:%M:%S')})):
            with open(lp(state + '/' + name + '.tmp'), 'w', encoding='utf-8') as f:
                json.dump(doc, f, indent=1)
            os.replace(lp(state + '/' + name + '.tmp'), lp(state + '/' + name))

    def shortcut(self, launcher, game):
        """One player-facing shortcut: a Desktop and a Start menu entry for the current launcher. Older Kotor Academy
        launcher shortcuts are moved (never deleted) into the Setup work folder, with a receipt.
        v020c (Dec 6 2026, GitHub #20: the PowerShell call never returned on a player's PC, so Setup never reached READY TO PLAY):
        the shortcuts are made first, older ones are looked for only directly in the Desktop, the Start menu Programs folder and its
        "Kotor Academy" folder (no recursive scan), and only .lnk files whose name says Kotor / Academy / KJA are opened. The call
        is stopped after SHORTCUT_SECONDS (its own process only). Any failure prints one line naming the launcher and Setup
        carries on: the shortcut never stops the finish step."""
        global LAST_SHORTCUT
        LAST_SHORTCUT = False
        keep = os.path.abspath(self.work + '/retired_shortcuts_' + time.strftime('%Y%m%d_%H%M%S'))
        script = r"""
$ErrorActionPreference='Stop'
$sh=New-Object -ComObject WScript.Shell
$target=$env:KJA_LNK_TARGET
$line='launch --game "'+$env:KJA_LNK_GAME+'" --mode player'
if($env:KJA_LNK_PLACES){ $places=@($env:KJA_LNK_PLACES -split ';') } else { $places=@([Environment]::GetFolderPath('Desktop'),[Environment]::GetFolderPath('Programs')) }
foreach($dir in $places){
  New-Item -ItemType Directory -Force -Path $dir | Out-Null
  $s=$sh.CreateShortcut((Join-Path $dir 'Kotor Academy.lnk'))
  $s.TargetPath=$target; $s.Arguments=$line; $s.WorkingDirectory=(Split-Path $target); $s.IconLocation=$target+',0'; $s.Save()
}
'KJA_LNK_MADE'
$retired=@()
$look=@($places)
if($places.Count -gt 1){ $look += (Join-Path $places[1] 'Kotor Academy') }
foreach($dir in $look){
  if(-not (Test-Path -LiteralPath $dir)){ continue }
  $found=@(Get-ChildItem -LiteralPath $dir -Filter *.lnk -File -ErrorAction SilentlyContinue | Where-Object { $_.Name -match 'kotor|academy|kja' })
  foreach($f in $found){
    try { $l=$sh.CreateShortcut($f.FullName) } catch { continue }
    if([IO.Path]::GetFileName($l.TargetPath) -ine 'KotorAcademyExpandedGalaxy.exe'){ continue }
    # Setup 45 (COORD Dec 20): retire only STALE KJA shortcuts (target exe gone) or duplicates of this install; a shortcut to another
    # existing Kotor Academy install is left alone, no prompt (a test install took the director's own shortcut).
    if($l.TargetPath -ine $target -and (Test-Path -LiteralPath $l.TargetPath -PathType Leaf)){ continue }
    if($l.TargetPath -ieq $target -and $f.BaseName -ieq 'Kotor Academy' -and ($places -icontains $f.DirectoryName)){ continue }
    New-Item -ItemType Directory -Force -Path $env:KJA_LNK_RETIRE | Out-Null
    $to=Join-Path $env:KJA_LNK_RETIRE ((Get-Date -Format 'HHmmssfff')+'_'+$f.Name)
    Move-Item -LiteralPath $f.FullName -Destination $to
    $retired += [pscustomobject]@{from=$f.FullName; to=$to; target=$l.TargetPath; arguments=$l.Arguments}
  }
}
ConvertTo-Json -Compress -Depth 4 @{retired=@($retired); made=@($places)}
"""
        script = os.environ.get('KJA_SETUP_TEST_SHORTCUT_SCRIPT') or script   # gate only: a stub (e.g. one that never returns)
        env = dict(os.environ, KJA_LNK_TARGET=launcher, KJA_LNK_GAME=game, KJA_LNK_RETIRE=keep)
        out, err, why = '', '', None
        try:
            proc = subprocess.Popen(['powershell.exe', '-NoProfile', '-NonInteractive', '-Command', script], env=env,
                                    stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
                                    errors='replace', creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        except OSError as error:
            proc, why = None, 'PowerShell did not start: %s' % error
        if proc is not None:
            try:
                out, err = proc.communicate(timeout=SHORTCUT_SECONDS)
            except subprocess.TimeoutExpired:
                why = 'no answer after %d seconds' % SHORTCUT_SECONDS
                try:
                    proc.kill()   # this call's own process (by its handle), nothing else
                except OSError:
                    pass
                try:
                    out, err = proc.communicate(timeout=5)
                except (subprocess.TimeoutExpired, OSError, ValueError):
                    out, err = '', ''
        lines = (out or '').strip().splitlines()
        made = any(x.strip() == 'KJA_LNK_MADE' for x in lines)
        doc = None
        if why is None and proc is not None and proc.returncode == 0 and lines:
            try:
                doc = json.loads(lines[-1])
            except ValueError:
                doc = None
        if not made:
            if why is None:
                why = ((err or out or '').strip()[:300] or 'exit %s' % (proc.returncode if proc is not None else '?')).replace('\n', ' ')
            say('Shortcut: could not create the shortcut (%s). Start the game with %s' % (why, launcher))
            return
        LAST_SHORTCUT = True
        retired = (doc or {}).get('retired') or []
        if isinstance(retired, dict):
            retired = [retired]
        if retired:
            try:
                with open(lp(keep + '/RECEIPT.json'), 'w', encoding='utf-8') as f:
                    json.dump({'when': time.strftime('%Y-%m-%dT%H:%M:%S'), 'current_target': launcher,
                               'made_in': doc.get('made'), 'retired': retired}, f, indent=1)
            except OSError:
                pass
            say('Shortcut: moved %d older Kotor Academy shortcut(s) to %s (receipt inside)' % (len(retired), keep))
        elif doc is None:
            say('Shortcut: older shortcuts were not checked (%s)' % (why or 'no list returned'))
        say('Shortcut: Kotor Academy (Desktop and Start menu)')

    def explain_gone(self, reason):
        """v020: a launch-check reason that names a file Setup placed and checked. If that file is gone or changed now, another program
        removed or changed it after Setup (seen with a security program, Dec 5). Say so plainly and name the step that puts it back."""
        known = {r[0].replace(chr(92), '/').casefold(): r for r in self.m['files']}
        for name in dict.fromkeys(re.findall(r'[\w./\\ -]+?\.[A-Za-z0-9]{1,8}\b', reason)):
            row = known.get(name.strip().replace(chr(92), '/').casefold())
            if not row:
                continue
            try:
                size = os.path.getsize(lp(self.dest + '/' + row[0]))
            except OSError:
                size = None
            if size is not None and size == row[1] and not self.good(row[0], row[2], True):
                what = 'was changed (same size, different content)'
            elif size is not None and size == row[1]:
                continue   # the file is as Setup placed it: the reason is something else
            elif size is None:
                what = 'is gone'
            else:
                what = 'was changed (%s bytes now; Setup placed %s bytes)' % (format(size, ','), format(row[1], ','))
            when = getattr(self, 'placed_at', None)
            say('%s %s. Setup placed and checked it%s, then another program removed or changed it, often a security program. '
                'Look in that program\'s quarantine or protection history. Then run Setup and press Install / Repair (not only the '
                'finish step): Repair puts the file back and runs the launch check again.'
                % (row[0], what, ' at ' + when if when else ''))

    def report(self, doc):
        path = self.args.report or (self.work + '/REPORT_%s_%s.json' % (self.args.action, time.strftime('%Y%m%d_%H%M%S')))
        os.makedirs(lp(os.path.dirname(os.path.abspath(path))), exist_ok=True)
        with open(lp(path), 'w', encoding='utf-8') as f:
            json.dump(doc, f, indent=1)
        say('Report:', path)


def main(guard=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('action', choices=('plan', 'install', 'verify', 'finish'))
    p.add_argument('--manifest', required=True)
    p.add_argument('--dest', required=True, help='Install folder (the paired game copy is built here)')
    p.add_argument('--packs', action='append', default=[], help='Folder with KJA_PACK parts and INDEX.json')
    p.add_argument('--originals', action='append', default=[], help='Folder with the downloaded original mod archives')
    p.add_argument('--k2', help='Your KOTOR II folder')
    p.add_argument('--k1', help='Your KOTOR I folder')
    p.add_argument('--ja', help='Your Jedi Academy folder')
    p.add_argument('--swtor', help='Your Star Wars: The Old Republic folder (must be installed)')
    p.add_argument('--version', help='Release version recorded for the launcher (default: from the manifest)')
    p.add_argument('--no-finish', action='store_true', help='Place files only; do not enroll or make the shortcut')
    p.add_argument('--no-shortcut', action='store_true')
    p.add_argument('--retail', action='append', default=[], help='Extra folder to search for retail files')
    p.add_argument('--tools', help='Folder with 7z.exe and innoextract.exe')
    p.add_argument('--report')
    p.add_argument('--deep', action='store_true', help='Hash existing files instead of trusting their size')
    p.add_argument('--ignore-space', action='store_true')
    p.add_argument('--no-compress', action='store_true', help='v020: do not compress files while installing')
    p.add_argument('--variant', help='KJA_GOG_VARIANT.json: install the GOG track of this release')
    p.add_argument('--profile', choices=profiles.PRESETS, help='Default to the installed choice, otherwise Full')
    p.add_argument('--off', help='Custom only. Leave out hd, renderer or both, separated by a comma.')
    p.add_argument('--no-hd-movies', action='store_true', help="Use the game's original cutscenes instead of the upscaled ones")
    args = p.parse_args()
    if args.variant:
        raise SystemExit('Use the .53 Setup Download and install or Install / Repair action for authenticated GOG media.')
    if guard:
        guard(args)
    return Setup(args).run()


def rows_digest(files):
    rows = hashlib.sha256()
    for rel, size, sha in sorted(files):
        rows.update((rel + '\t' + sha + '\n').encode('utf-8'))
    return rows.hexdigest()


def merge_variant(m, v, variant_sha256):
    """Merge verified GOG metadata in memory before Setup writes anything into the install."""
    if v.get('schema') != 'kja.gog.variant.v1':
        raise SystemExit('Unknown GOG variant file')
    if v.get('base_release_index') != m.get('release_index'):
        raise SystemExit('This GOG variant belongs to a different release (download the matching Setup files)')
    drop = {rel.casefold() for rel in v.get('drop', [])}
    rows = {row[0].casefold(): row for row in v.get('rows', [])}
    files = [row for row in m['files'] if row[0].casefold() not in drop and row[0].casefold() not in rows]
    for rel, size, sha, source in rows.values():
        files.append([rel, size, sha])
        m['sources'][sha] = source
    m['files'] = sorted(files)
    m['soft'] = sorted(set(m.get('soft', [])) - {rel for rel in m.get('soft', []) if rel.casefold() in drop})
    m['exe_patches'] = v.get('exe_patches', {})
    m['release_index'] = v['release_index']
    m['variant'] = {'name': 'gog', 'base_release_index': v['base_release_index'], 'file_sha256': variant_sha256,
                    'rows': sorted(row[0] for row in rows.values())}   # v017: these files are always hashed
    for key in ('version', 'candidate'):   # v017: a GOG track can carry a newer release than the installer manifest
        if v.get(key):
            m[key] = v[key]
    return m


def write_variant_manifest(m, dest):
    out = os.path.abspath(dest) + '/.kja-setup-work/manifest_variant.json.gz'
    os.makedirs(lp(os.path.dirname(out)), exist_ok=True)
    with gzip.open(lp(out + '.tmp'), 'wt', encoding='utf-8') as f:
        json.dump(m, f)
    os.replace(lp(out + '.tmp'), lp(out))
    say('GOG variant:', len(m['variant']['rows']), 'rows replaced')
    return out


if __name__ == '__main__':
    sys.exit(main())
