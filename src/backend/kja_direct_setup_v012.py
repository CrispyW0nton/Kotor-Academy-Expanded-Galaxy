"""Kotor Academy direct Setup (private beta engine).

Brings an install folder to the exact reference state described by a manifest. Every file comes from one of:
  R  the player's own retail game folders (found by content hash)
  M  a resource inside one of the player's retail game containers
  A  a member of an original mod archive the player downloaded        (7-Zip / zip)
  I  a member of an original Inno Setup installer the player downloaded (innoextract)
  P  the Kotor Academy content pack
Every written file is checked against its SHA-256. Re-running continues an interrupted install and repairs changed files.

  plan     report what is present / missing, write nothing
  install  place every missing or wrong file (also: repair)
  verify   hash every installed file against the manifest
"""
import argparse, gzip, hashlib, json, os, re, shutil, subprocess, sys, time, zipfile

BLOCK = 8 << 20


def lp(path):
    path = os.path.abspath(path)
    if os.name == 'nt' and not path.startswith('\\\\?\\'):
        return '\\\\?\\' + path
    return path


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
        self.size = {}
        self.places = {}
        for rel, size, sha in self.m['files']:
            self.size[sha] = size
            self.places.setdefault(sha, []).append(rel)
        self.failed = {}
        self.placed = 0
        self.bytes_placed = 0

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
        for index, (rel, size, sha) in enumerate(self.m['files'], 1):
            if not self.good(rel, sha, deep):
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
        try:
            os.replace(lp(source), lp(final))
        except PermissionError:
            # A program in use (the launcher that started an update) can be renamed aside, then replaced.
            aside = final + '.old-' + time.strftime('%Y%m%d%H%M%S')
            os.replace(lp(final), lp(aside))
            os.replace(lp(source), lp(final))

    def place_bytes(self, sha, data, rels):
        if hashlib.sha256(data).hexdigest() != sha:
            return False
        for rel in rels:
            final, temp = self.write_temp(rel)
            with open(lp(temp), 'wb') as f:
                f.write(self.reloc.forward(data) if rel in self.relocate else data)
            self.swap(temp, final)
            self.placed += 1
            self.bytes_placed += len(data)
        return True

    def place_file(self, sha, source, rels, move=False):
        """source is a file already known (or about to be checked) to carry sha."""
        if any(rel in self.relocate for rel in rels) or self.size[sha] <= BLOCK:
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
            other, temp = self.write_temp(rel)
            shutil.copyfile(lp(final), lp(temp))
            self.swap(temp, other)
        self.placed += len(rels)
        self.bytes_placed += self.size[sha] * len(rels)
        return True

    def fail(self, sha, why):
        self.failed[sha] = {'why': why, 'source': self.m['sources'][sha][:3], 'first': self.places[sha][0], 'bytes': self.size[sha]}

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
        for sha, rels in todo.items():
            if sha not in found:
                self.fail(sha, 'not found in your game folders (different game version?)')
            elif not self.args.dry and not self.place_file(sha, found[sha], rels):
                self.fail(sha, 'retail file changed while copying')
        say('Retail:', len(todo) - sum(1 for s in todo if s in self.failed), 'of', len(todo), 'objects ready')

    def from_members(self, need):
        todo = {sha: rels for sha, rels in need.items() if self.m['sources'][sha][0] == 'M'}
        if not todo:
            return
        apps = {'208580': self.args.k2, '32370': self.args.k1}
        checked, changed = {}, {}
        for sha, rels in todo.items():
            _, app, original, original_sha, offset, size = self.m['sources'][sha]
            key = (app, original)
            if key not in checked:
                path = (apps.get(app) or '') + '/' + original
                checked[key] = path if apps.get(app) and os.path.isfile(lp(path)) and sha_file(path) == original_sha else None
            if checked[key] is None:
                changed.setdefault(key, []).append(sha)
                continue
            if self.args.dry:
                continue
            with open(lp(checked[key]), 'rb') as f:
                f.seek(offset)
                data = f.read(size)
            if not self.place_bytes(sha, data, rels):
                self.fail(sha, 'retail container member differs: ' + original)
        # A container the player's mods changed: look the members up by size and hash instead of by offset.
        for (app, original), shas in changed.items():
            path = (apps.get(app) or '') + '/' + original
            found = {} if self.args.dry or not apps.get(app) else self.scan_members(path, set(shas))
            for sha in shas:
                if not (sha in found and self.place_bytes(sha, found[sha], todo[sha])):
                    self.fail(sha, 'retail container missing or modified: ' + original)
            say('Modified retail container', original + ':', sum(1 for s in shas if s not in self.failed), 'of', len(shas), 'objects found inside')
        say('Retail container members:', len(todo) - sum(1 for s in todo if s in self.failed), 'of', len(todo), 'objects ready')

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
                                other, t2 = self.write_temp(rel)
                                shutil.copyfile(lp(final), lp(t2))
                                os.replace(lp(t2), lp(other))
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
        if os.path.getsize(lp(path)) == self.size[sha]:
            if self.place_file(sha, path, rels, move=len(rels) == 1 and rels[0] not in self.relocate):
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
        have = self.find_by_hash(self.args.originals, {osha: catalog[osha]['bytes'] for osha in groups}, 'originals')
        self.missing_originals = [dict(catalog[osha], sha256=osha) for osha in groups if osha not in have]
        seven, inno = self.tool('7z.exe'), self.tool('innoextract.exe')
        for number, (osha, shas) in enumerate(sorted(groups.items(), key=lambda kv: catalog[kv[0]]['name'].casefold()), 1):
            name = catalog[osha]['name']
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
                            data = z.read(info)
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
            say('[%d/%d] %s: %d of %d objects' % (number, len(groups), name[:60], len(got), len(shas)),
                '| placed %.1f GB' % (self.bytes_placed / 1e9))

    # ---------- actions ----------
    def run(self):
        action = self.args.action
        self.missing_originals = []
        if action == 'verify':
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
            wanted = sum(self.size[s] * len(r) for s, r in need.items())
            if free < wanted + (30 << 30) and not self.args.ignore_space:
                raise SystemExit('Not enough free space: need %.0f GB, have %.0f GB' % ((wanted + (30 << 30)) / 1e9, free / 1e9))
        self.from_retail(need)
        self.from_members(need)
        self.from_originals(need)
        self.from_packs(need)
        summary = {'action': action, 'candidate': self.m['candidate'], 'files': len(self.m['files']), 'placed': self.placed,
                   'bytes_placed': self.bytes_placed, 'failed_objects': len(self.failed),
                   'failed_files': sum(len(self.places[s]) for s in self.failed),
                   'missing_originals': self.missing_originals, 'failed': self.failed}
        self.report(summary)
        say('RESULT', 'COMPLETE' if not self.failed else 'INCOMPLETE', '| placed', self.placed, 'files',
            '| failed objects', len(self.failed), '| missing originals', len(self.missing_originals))
        if not self.failed and not self.args.dry:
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
        game = os.path.join(os.path.abspath(self.dest), 'game')
        backend = os.path.join(game, '.kja', 'runtime', 'setup', 'KotorAcademy.exe')
        launcher = os.path.join(game, '.kja', 'runtime', 'launcher', 'KotorAcademyExpandedGalaxy.exe')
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
        self.report({'action': 'finish', 'version': version, 'index_sha256': index, 'manifest_sha256': rows,
                     'enroll': done.stdout.strip(), 'launch_check': verdict, 'launch_check_exit': check.returncode})
        self.save_state(index, rows, version)
        if not self.args.no_shortcut:
            self.shortcut(launcher, game)
        hosts = verdict.get('hosts', {})
        ok = (check.returncode == 0 and set(hosts) >= {'k1', 'k2'}
              and all(row.get('status') == 'READY_' + host.upper() for host, row in hosts.items()))
        say('RESULT', 'READY TO PLAY' if ok else 'INSTALLED, LAUNCH CHECK REPORTED A PROBLEM', '| version', version)
        return 0 if ok else 3

    def stamp(self):
        """The JKA-mode module records trust some files by size and modified time only (no hash on record).
        Give every recorded file inside this installation its recorded time, or those modules read as stale."""
        root = os.path.abspath(self.dest).casefold() + os.sep
        done = wrong = 0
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
                        seen[os.path.abspath(target)] = (when, rec.get('size'))
            for target, (when, size) in seen.items():
                if not target.casefold().startswith(root):
                    continue
                try:
                    st = os.stat(lp(target))
                    if size is not None and st.st_size != size:
                        wrong += 1
                        continue
                    if st.st_mtime_ns != when:
                        os.utime(lp(target), ns=(when, when))
                    done += 1
                except OSError:
                    wrong += 1
        say('Module records:', done, 'files time-stamped' + (' | %d missing or different' % wrong if wrong else ''))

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
        launcher shortcuts are moved (never deleted) into the Setup work folder, with a receipt."""
        keep = os.path.abspath(self.work + '/retired_shortcuts_' + time.strftime('%Y%m%d_%H%M%S'))
        script = r"""
$ErrorActionPreference='Stop'
$sh=New-Object -ComObject WScript.Shell
$target=$env:KJA_LNK_TARGET
$line='launch --game "'+$env:KJA_LNK_GAME+'" --mode player'
if($env:KJA_LNK_PLACES){ $places=@($env:KJA_LNK_PLACES -split ';') } else { $places=@([Environment]::GetFolderPath('Desktop'),[Environment]::GetFolderPath('Programs')) }
$retired=@()
$n=0
foreach($dir in $places){
  if(-not (Test-Path -LiteralPath $dir)){ continue }
  if($n -eq 0){ $found=@(Get-ChildItem -LiteralPath $dir -Filter *.lnk -File -ErrorAction SilentlyContinue) } else { $found=@(Get-ChildItem -LiteralPath $dir -Filter *.lnk -File -Recurse -ErrorAction SilentlyContinue) }
  $n++
  foreach($f in $found){
    try { $l=$sh.CreateShortcut($f.FullName) } catch { continue }
    if([IO.Path]::GetFileName($l.TargetPath) -ine 'KotorAcademyExpandedGalaxy.exe'){ continue }
    if($l.TargetPath -ieq $target -and $f.BaseName -ieq 'Kotor Academy' -and $f.DirectoryName -ieq $dir){ continue }
    New-Item -ItemType Directory -Force -Path $env:KJA_LNK_RETIRE | Out-Null
    $to=Join-Path $env:KJA_LNK_RETIRE ((Get-Date -Format 'HHmmssfff')+'_'+$f.Name)
    Move-Item -LiteralPath $f.FullName -Destination $to
    $retired += [pscustomobject]@{from=$f.FullName; to=$to; target=$l.TargetPath; arguments=$l.Arguments}
  }
}
foreach($dir in $places){
  New-Item -ItemType Directory -Force -Path $dir | Out-Null
  $s=$sh.CreateShortcut((Join-Path $dir 'Kotor Academy.lnk'))
  $s.TargetPath=$target; $s.Arguments=$line; $s.WorkingDirectory=(Split-Path $target); $s.IconLocation=$target+',0'; $s.Save()
}
ConvertTo-Json -Compress -Depth 4 @{retired=@($retired); made=@($places)}
"""
        env = dict(os.environ, KJA_LNK_TARGET=launcher, KJA_LNK_GAME=game, KJA_LNK_RETIRE=keep)
        made = subprocess.run(['powershell.exe', '-NoProfile', '-NonInteractive', '-Command', script], env=env,
                              capture_output=True, text=True)
        try:
            doc = json.loads(made.stdout.strip().splitlines()[-1])
        except (ValueError, IndexError):
            doc = None
        if made.returncode != 0 or not isinstance(doc, dict):
            say('Shortcut: not created:', (made.stderr or made.stdout).strip()[:300])
            return
        retired = doc.get('retired') or []
        if isinstance(retired, dict):
            retired = [retired]
        if retired:
            with open(lp(keep + '/RECEIPT.json'), 'w', encoding='utf-8') as f:
                json.dump({'when': time.strftime('%Y-%m-%dT%H:%M:%S'), 'current_target': launcher,
                           'made_in': doc.get('made'), 'retired': retired}, f, indent=1)
            say('Shortcut: moved %d older Kotor Academy shortcut(s) to %s (receipt inside)' % (len(retired), keep))
        say('Shortcut: Kotor Academy (Desktop and Start menu)')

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
    args = p.parse_args()
    return Setup(args).run()


if __name__ == '__main__':
    sys.exit(main())
