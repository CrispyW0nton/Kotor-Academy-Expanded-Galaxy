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
import argparse, ctypes, glob, gzip, hashlib, json, os, queue, re, shutil, subprocess, sys, threading, time, zipfile

BLOCK = 8 << 20
# v015: optional original archives -> the retail folder (inside the KOTOR II folder) that holds a same-name fallback.
OPTIONAL_ORIGINALS = {'663f66ea05de510ab84c9afb66b00f5cee320d5f01a0436b8f24d9273d617cbe': 'Movies'}   # k2rs_30fps_1920x1080.7z
JUNK = ('.ds_store',)
# v020: compression while installing, with the launcher storage job's rules (StorageMaintenance.cs SkipDirs / SkipExt).
COMPRESS_SKIP_DIRS = {'movies', 'saves', 'ja_home', '.kja-setup', '.kja-setup-work', 'gameinprogress', 'logs', 'log'}
COMPRESS_SKIP_EXT = {'.ini', '.log', '.cfg', '.txt', '.json', '.bik', '.tmp', '.kjatmp', '.part', '.pk3', '.wav', '.mp3', '.kjalink'}
COMPRESSED = 0.6         # on-disk share assumed for a compressible file in the space check (measured Dec 4: 0.45-0.6)
BACKLOG = 4 << 30        # placed but not yet compressed: at most this much
LOW_SPACE = 3 << 30      # below this much free space, placing waits for the compressor


def is_movie(path):
    p = path.replace('\\', '/').lower()
    return p.endswith('.bik') and '/movies/' in p


def compressible(rel):
    parts = rel.replace('\\', '/').lower().split('/')
    return not (set(parts[:-1]) & COMPRESS_SKIP_DIRS) and os.path.splitext(parts[-1])[1] not in COMPRESS_SKIP_EXT


def is_ntfs(path):
    if os.name != 'nt':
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
        self.thread = threading.Thread(target=self.work, daemon=True)
        self.thread.start()

    def low(self):
        try:
            return shutil.disk_usage(self.dest).free < LOW_SPACE
        except OSError:
            return False

    def add(self, path):
        rel = path[len(self.dest):] if path.startswith(self.dest) else path
        if not compressible(rel):
            return
        try:
            size = os.path.getsize(lp(path))
        except OSError:
            return
        if size < 8192:
            return
        with self.cv:
            while self.backlog > BACKLOG or (self.backlog and self.low()):
                self.cv.wait(5)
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
            ok = False
            if paths:
                try:
                    ok = subprocess.run(['compact.exe', '/c', '/exe:xpress8k', '/i', '/q'] + paths, stdout=subprocess.DEVNULL,
                                        stderr=subprocess.DEVNULL, creationflags=0x08000000, timeout=3600).returncode == 0
                except (OSError, subprocess.SubprocessError):
                    ok = False
            if ok:
                self.done += len(paths)
            else:
                self.failed += len(paths)
            with self.cv:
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


def sha_file(path):
    h = hashlib.sha256()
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

class Setup:
    def __init__(self, args):
        self.args = args
        with gzip.open(args.manifest) as f:
            self.m = json.load(f)
        if self.m['schema'] != 'kja.direct.manifest.v1':
            raise SystemExit('Unknown manifest')
        self.dest = os.path.abspath(args.dest).replace('\\', '/')
        self.work = self.dest + '/.kja-setup-work'
        self.reloc = Relocator(self.m['reference'], self.dest, self.m.get('relocate_map'))
        self.relocate = set(self.m.get('relocate', []))
        self.soft = set(self.m.get('soft', []))
        self.force = set()
        # Files whose content changed since the build recorded in this install are re-checked by hash,
        # so a same-size replacement is never mistaken for an up-to-date file.
        try:
            with gzip.open(self.dest + '/.kja-setup/manifest.json.gz') as f:
                before = {row[0].casefold(): row[2] for row in json.load(f)['files']}
            self.force = {rel for rel, size, sha in self.m['files']
                          if rel not in self.soft and before.get(rel.casefold(), sha) != sha}
        except (OSError, ValueError, KeyError):
            pass
        self.index_override = None
        self.skip_optional = bool(getattr(args, 'no_hd_movies', False))
        self.skipped = []
        self.keep_original = {}
        try:
            with open(lp(self.dest + '/.kja-setup/original_cutscenes.json'), encoding='utf-8') as f:
                self.keep_original = dict(json.load(f))
        except (OSError, ValueError, TypeError):
            pass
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
        self.fresh = []      # v020: placed by the step that is still running
        self.comp = None
        self.ntfs = False
        self.linked = 0

    # ---------- state ----------
    def good(self, rel, sha, deep):
        path = self.dest + '/' + rel
        try:
            st = os.stat(lp(path))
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
                return hashlib.sha256(self.reloc.backward(f.read())).hexdigest() == sha
        if st.st_size != self.size[sha]:
            return False
        return (not deep) or sha_file(path) == sha

    def missing(self, deep=False):
        need = {}
        # v017: files a GOG variant replaces are always hashed (a converted GOG DLL has the Steam build's size, so a size check
        # would keep a Steam build on a GOG game program)
        hashed = {rel.casefold() for rel in (self.m.get('variant') or {}).get('rows', [])}
        for index, (rel, size, sha) in enumerate(self.m['files'], 1):
            if not self.good(rel, sha, deep or rel.casefold() in hashed):
                need.setdefault(sha, []).append(rel)
            if deep and index % 10000 == 0:
                say('verified', index, 'of', len(self.m['files']), 'files;', sum(map(len, need.values())), 'wrong or missing')
        return need

    # ---------- placing ----------
    def write_temp(self, rel):
        final = self.dest + '/' + rel
        os.makedirs(lp(os.path.dirname(final)), exist_ok=True)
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
                self.comp.add(path)
        self.fresh = []

    def dup(self, final, rel):
        """v020: a second place for the same content. Identical movies are hard-linked on NTFS; everything else is copied."""
        other, temp = self.write_temp(rel)
        if self.ntfs and is_movie(final) and is_movie(other):
            try:
                if os.path.lexists(lp(temp)):
                    os.remove(lp(temp))
                os.link(lp(final), lp(temp))
                self.swap(temp, other)
                self.linked += 1
                return
            except OSError:
                pass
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
        for rel in rels:
            final, temp = self.write_temp(rel)
            with open(lp(temp), 'wb') as f:
                f.write(self.reloc.forward(data) if rel in self.relocate else data)
            self.swap(temp, final)
            self.placed += 1
            self.bytes_placed += len(data)
        self.settle()
        return True

    def place_file(self, sha, source, rels, move=False):
        """source is a file already known (or about to be checked) to carry sha."""
        if sha in self.parts or any(rel in self.relocate for rel in rels) or self.size[sha] <= BLOCK:
            with open(lp(source), 'rb') as f:
                return self.place_bytes(sha, f.read(), rels)
        first, rest = rels[0], rels[1:]
        final, temp = self.write_temp(first)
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
        for rel in rest:
            self.dup(final, rel)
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
        cache_path, cache = self.cached_hashes('hashes_' + label + '.json')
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
        if dirty and not self.args.dry:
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
        todo = {sha: rels for sha, rels in need.items() if self.m['sources'][sha][0] == 'P' or sha in self.failed}
        if not todo:
            return
        index = {}
        for folder in self.args.packs:
            try:
                with open(os.path.join(folder, 'INDEX.json')) as f:
                    for sha, part in json.load(f)['objects'].items():
                        index.setdefault(sha, os.path.join(folder, part))
            except OSError:
                pass
        if self.m.get('variant'):   # v017: the GOG pack is downloaded beside the release packs; its objects are not in their INDEX.json
            for folder in self.args.packs:
                for part in sorted(glob.glob(os.path.join(folder, 'KJA_PACK_gog_*.zip'))):
                    try:
                        with zipfile.ZipFile(part) as z:
                            for name in z.namelist():
                                if name.startswith('o/') and len(name) == 66:
                                    index.setdefault(name[2:], part)
                    except (OSError, zipfile.BadZipFile):
                        pass
        by_part = {}
        for sha in todo:
            if sha in index:
                by_part.setdefault(index[sha], []).append(sha)
            elif sha not in self.failed:
                self.fail(sha, 'content pack part missing')
        for part in sorted(by_part):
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
                        with z.open('o/' + sha) as src, open(lp(temp), 'wb') as out:
                            for block in iter(lambda: src.read(BLOCK), b''):
                                h.update(block)
                                out.write(block)
                        if h.hexdigest() == sha:
                            self.swap(temp, final)
                            for rel in rels[1:]:
                                self.dup(final, rel)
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
            if self.place_file(sha, path, rels, move=(len(rels) == 1 or (self.ntfs and all(is_movie(r) for r in rels)))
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
        if action == 'install':
            if not os.path.abspath(self.dest).isascii() and not os.path.isfile(lp(self.dest + '/.kja-setup/installed.json')):
                raise SystemExit('Choose an install folder whose path uses only plain English letters, numbers and signs. '
                                 'Jedi Academy cannot read other letters in its path.')
            self.preflight()
        if not self.args.dry:
            os.makedirs(lp(self.work), exist_ok=True)
        need = self.missing(deep=self.args.deep)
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
                    '%.0f GB free' % (unit // 1024, (wanted + (30 << 30)) / 1e9, free / 1e9))
            # v020: on NTFS, files are compressed as they are placed and identical movies are stored once
            self.ntfs = action == 'install' and is_ntfs(self.dest)
            if action == 'install' and not self.ntfs:   # v020b
                say('This drive is not NTFS, so files cannot be compressed while they are installed: the install keeps its full '
                    'size. An NTFS drive needs far less room.')
            if self.ntfs and not getattr(self.args, 'no_compress', False):
                self.comp = Compressor(self.dest)
                wanted = int(sum(self.size[s] * (1 if all(is_movie(x) for x in r) else len(r)) *
                                 (COMPRESSED if compressible(r[0]) else 1.0) for s, r in counted.items())) + BACKLOG
                say('Files are compressed (Windows file compression) while they are installed: about %.0f GB needed, %.0f GB free'
                    % ((wanted + (30 << 30)) / 1e9, free / 1e9))
            if free < wanted + (30 << 30) and not self.args.ignore_space:
                raise SystemExit('Not enough free space: need %.0f GB, have %.0f GB' % ((wanted + (30 << 30)) / 1e9, free / 1e9))
        containers = {sha: rels for sha, rels in need.items() if self.m['sources'][sha][0] == 'C'}
        for sha in containers:
            spec = self.m['sources'][sha]
            for part in [spec[1]] + [row[2] for row in spec[2]]:
                if not self.stored(part):
                    need.setdefault(part, [])
        if containers:
            say('Rebuilding', len(containers), 'containers from', sum(1 for s in need if s in self.parts), 'parts')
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
        if self.comp is not None:
            say('Finishing file compression...')
            self.comp.close()
            say('Compressed %d files while installing (%d left for the launcher); %d movies stored once for both campaigns'
                % (self.comp.done, self.comp.failed, self.linked))
        summary.update(compressed_files=self.comp.done if self.comp else 0, linked_movies=self.linked)
        self.report(summary)
        self.placed_at = time.strftime('%H:%M')   # v020: for the launch check's explanation of a file that disappears afterwards
        say('RESULT', 'COMPLETE' if not self.failed else 'INCOMPLETE', '| placed', self.placed, 'files',
            '| failed objects', len(self.failed), '| missing originals', len(self.missing_originals))
        if not self.failed and not self.args.dry:
            shutil.rmtree(lp(self.store), ignore_errors=True)
            shutil.rmtree(lp(self.work + '/backup'), ignore_errors=True)   # v018: containers taken from the KOTORModSync backup
            with open(lp(self.dest + '/KJA_INSTALL_STATE.json'), 'w') as f:
                json.dump({'candidate': self.m['candidate'], 'manifest_sha256': sha_file(self.args.manifest),
                           'installed': time.strftime('%Y-%m-%dT%H:%M:%S'), 'files': len(self.m['files'])}, f, indent=1)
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
        rows = hashlib.sha256()
        for rel, size, sha in sorted(self.m['files']):
            rows.update((rel + '\t' + sha + '\n').encode('utf-8'))
        # the same build has the same identity however it was installed, so one update fits fresh and updated installations
        return self.index_override or self.m.get('release_index') or sha_file(self.args.manifest), rows.hexdigest()

    def finish(self):
        global LAST_LAUNCHER
        game = os.path.join(os.path.abspath(self.dest), 'game')
        backend = os.path.join(game, '.kja', 'runtime', 'setup', 'KotorAcademy.exe')
        launcher = os.path.join(game, '.kja', 'runtime', 'launcher', 'KotorAcademyExpandedGalaxy.exe')
        LAST_LAUNCHER = launcher
        for path in (backend, launcher):
            if not os.path.isfile(path):
                raise SystemExit('Install is incomplete: missing ' + path)
        self.stamp()
        index, rows = self.identity()
        version = self.args.version or self.m.get('version') or 'v0.1.0'
        command = [backend, 'portable-enroll', '--game', game, '--k1', os.path.abspath(self.args.k1),
                   '--k2', os.path.abspath(self.args.k2), '--jka', self.jka_root(), '--swtor', self.swtor_root(),
                   '--build', self.m['candidate'], '--version', version, '--index-sha256', index, '--manifest-sha256', rows]
        done = subprocess.run(command, capture_output=True, text=True, cwd=os.path.dirname(backend))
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
        self.report({'action': 'finish', 'version': version, 'index_sha256': index, 'manifest_sha256': rows,
                     'enroll': done.stdout.strip(), 'launch_check': verdict, 'launch_check_exit': check.returncode})
        if not self.args.no_shortcut:
            try:   # v020c: the shortcut never stops the finish step (GitHub #20)
                self.shortcut(launcher, game)
            except Exception as error:
                say('Shortcut: could not create the shortcut (%s). Start the game with %s' % (type(error).__name__, launcher))
        hosts = verdict.get('hosts', {})
        ok = (check.returncode == 0 and set(hosts) >= {'k1', 'k2'}
              and all(row.get('status') == 'READY_' + host.upper() for host, row in hosts.items()))
        say('RESULT', 'READY TO PLAY' if ok else 'INSTALLED, LAUNCH CHECK REPORTED A PROBLEM', '| version', version)
        return 0 if ok else 3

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
            for target, (when, size, need) in seen.items():
                if not target.casefold().startswith(root):
                    continue
                try:
                    st = os.stat(lp(target))
                    if size is not None and st.st_size != size:
                        wrong += 1
                        continue
                    if need and st.st_mtime_ns != when:
                        os.utime(lp(target), ns=(when, when))
                        stamped += 1
                    done += 1
                except OSError:
                    wrong += 1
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
                                             'manifest_sha256': rows, 'files': len(self.m['files']),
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


def main():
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
    p.add_argument('--no-hd-movies', action='store_true', help="Use the game's original cutscenes instead of the upscaled ones")
    args = p.parse_args()
    if args.variant:
        args.manifest = apply_variant(args.manifest, args.variant, args.dest)
    return Setup(args).run()


def apply_variant(manifest, variant, dest):
    """v016: write the GOG track's manifest (release manifest + variant) and return its path."""
    with gzip.open(manifest) as f:
        m = json.load(f)
    with open(variant, encoding='utf-8') as f:
        v = json.load(f)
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
    m['variant'] = {'name': 'gog', 'base_release_index': v['base_release_index'], 'file_sha256': sha_file(variant),
                    'rows': sorted(row[0] for row in rows.values())}   # v017: these files are always hashed
    for key in ('version', 'candidate'):   # v017: a GOG track can carry a newer release than the installer manifest
        if v.get(key):
            m[key] = v[key]
    out = os.path.abspath(dest) + '/.kja-setup-work/manifest_variant.json.gz'
    os.makedirs(lp(os.path.dirname(out)), exist_ok=True)
    with gzip.open(lp(out + '.tmp'), 'wt', encoding='utf-8') as f:
        json.dump(m, f)
    os.replace(lp(out + '.tmp'), lp(out))
    say('GOG variant:', len(drop), 'rows dropped,', len(rows), 'rows replaced or added')
    return out


if __name__ == '__main__':
    sys.exit(main())
