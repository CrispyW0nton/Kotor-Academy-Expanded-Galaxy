"""Kotor Academy direct Setup (updater v010: engine v015; files that use the original cutscenes on purpose stay as they are): apply a signed update offer staged by the launcher (launcher-upgrade)."""
import argparse, base64, gzip, hashlib, hmac, json, os, re, shutil, subprocess, sys, time
import kja_language_v001 as languages

import kja_direct_setup_v020c as full   # v047: only for its X rows (GOG game program)
import kja_direct_setup_v015q as engine  # v010q Dec 5 2026: v015q = v015p + Setup's record before the launch check; Setup v30 (Dec 4 2026): v015 + Defender time-stamp fix (= backend src_v011 engine)

UPDATE, SIG = 'update-manifest-v2.json', 'update-manifest-v2.sig'
INDEX, RECIPE = 'release.json', 'chunk-recipe-v2.json'
SCHEMA = 'kja.direct.update.v1'
GAMES = ('swkotor2.exe', 'swkotor.exe', 'openjk_sp.x86_64.exe')
PREFIX = bytes.fromhex('3031300d060960864801650304020105000420')


def need(ok, why):
    if not ok:
        raise SystemExit(why)


def sha_bytes(data):
    return hashlib.sha256(data).hexdigest()


def read(path, limit):
    need(os.path.isfile(path) and os.path.getsize(path) <= limit, 'Update file missing or too large: ' + os.path.basename(path))
    with open(path, 'rb') as f:
        return f.read()


def der(data, pos):
    length = data[pos + 1]
    pos += 2
    if length & 0x80:
        count = length & 0x7f
        length = int.from_bytes(data[pos:pos + count], 'big')
        pos += count
    return pos, pos + length


def spki_numbers(spki):
    start, end = der(spki, 0)                 # SubjectPublicKeyInfo
    _, after = der(spki, start)               # algorithm
    start, end = der(spki, after)             # BIT STRING
    key = spki[start + 1:end]
    start, end = der(key, 0)                  # RSAPublicKey
    n0, n1 = der(key, start)
    e0, e1 = der(key, n1)
    return int.from_bytes(key[n0:n1], 'big'), int.from_bytes(key[e0:e1], 'big')


def rsa_verify(message, signature, n, e):
    size = (n.bit_length() + 7) // 8
    if len(signature) != size:
        return False
    tail = PREFIX + hashlib.sha256(message).digest()
    expected = bytes([0, 1]) + bytes([255]) * (size - len(tail) - 3) + bytes([0]) + tail
    actual = pow(int.from_bytes(signature, 'big'), e, n).to_bytes(size, 'big')
    return hmac.compare_digest(actual, expected)


def games_running():
    try:
        out = subprocess.run(['tasklist', '/FO', 'CSV', '/NH'], capture_output=True, text=True).stdout.casefold()
    except OSError:
        return []
    return [name for name in GAMES if '"' + name + '"' in out]


def rows_digest(files):
    h = hashlib.sha256()
    for rel, size, sha in sorted(files):
        h.update((rel + '\t' + sha + '\n').encode('utf-8'))
    return h.hexdigest()


class UpdateSetup(engine.Setup):
    def __init__(self, args):
        super().__init__(args)
        self.checked_parts = {}

    def swtor_root(self):
        # Setup 47 (Dec 22 2026, players asked whether SWTOR is required for updates): an update reads no SWTOR file. When the
        # folder chosen at install no longer passes the SWTOR check, the update keeps that recorded folder and carries on. The
        # first install still requires SWTOR (engine.Setup.swtor_root, unchanged). finish() then passes --swtor-optional.
        try:
            return super().swtor_root()
        except SystemExit as error:
            if not self.args.swtor:
                raise
            # Setup 47 build 3 (Dec 22 2026, COORD): the backend of a release before v0.2.85 does not know --swtor-optional and its
            # enroll still checks SWTOR, so keeping the folder there would place every file and then fail at the end. Such a step
            # refuses here, in preflight, before a single file is placed (as Setup 46 does).
            step = re.fullmatch(r'v(\d+)\.(\d+)\.(\d+)', str(getattr(self.args, 'version', '') or ''))
            if not step or tuple(int(x) for x in step.groups()) < (0, 2, 85):
                raise SystemExit(str(error) + ' This update (%s) still needs Star Wars: The Old Republic in that folder; '
                                 'updates from v0.2.85 on do not.' % (getattr(self.args, 'version', None) or 'unknown'))
            if not getattr(self, 'swtor_kept', None):
                self.swtor_kept = os.path.abspath(self.args.swtor)
                engine.say('UPDATE', 'SWTOR47 kept the SWTOR folder recorded at install (%s). An update does not need SWTOR; '
                           'a first install still does.' % error)
            return self.swtor_kept

    def from_retail(self, need):
        super().from_retail(need)
        full.Setup.from_exe_patch(self, need)   # v047: a missing or damaged GOG game program is made again from the player's own

    def stored(self, sha):
        if sha not in self.checked_parts:
            return super().stored(sha)
        path = self.store + '/' + sha
        try:
            return os.path.getsize(engine.lp(path)) == self.checked_parts[sha] and engine.sha_file(path) == sha
        except OSError:
            return False

    def place_bytes(self, sha, data, rels):
        if sha in self.checked_parts and len(data) != self.checked_parts[sha]:
            return False
        return super().place_bytes(sha, data, rels)

    # Setup 48 (Dec 23 2026, a player's .85 -> .86 'Setup could not place a file'): upgrade() checks every file once, before it
    # moves or places anything, and run() uses that result.
    def missing(self, deep=False):
        need = getattr(self, 'checked_need', None)
        if need is not None:
            self.checked_need = None
            return need
        return super().missing(deep)

    def finish(self):
        hook = getattr(self, 'before_finish', None)
        if hook:
            self.before_finish = None
            hook()
        # Setup 48 (COORD 07:3x): the runtime the game's add-ons need, also on an update (it was only in the full Setup).
        saved = full.say
        full.say = engine.say
        try:
            self.vc_runtime = full.ensure_vc_runtime(getattr(self.args, 'setup_feedback', None))
        except Exception as error:   # never stop an update over this
            engine.say('Visual C++ runtime: not checked (%s); the update goes on.' % type(error).__name__)
        finally:
            full.say = saved
        full.own_names(self.dest, engine.say)   # LINK93
        engine.ENROLL = lambda command, cwd, dest, say: full.enroll_own(command, cwd, dest, engine.say)   # LINK93b
        return super().finish()


# Setup 48: the launch check's own files (the pinned programs of both games) and the launcher runtime. An update always puts our
# version of these in place; any other file that this update neither adds nor changes stays as the player has it.
MUST_BE_OURS = frozenset(p.casefold() for p in (
    'game/BasiliskLauncher.exe', 'game/KotorPatcher.dll', 'game/patch_config.toml', 'game/patches/kja-bridge-k2.dll',
    'game/patches/kja_handoff.ini', 'game/patches/kja_keymap.ini', 'game/swkotor2.exe', 'ja/base/jagamex86_64.dll',
    'ja_dist/SDL2.dll', 'ja_dist/kja_keys_INPUT01.exe', 'ja_dist/msvcp140.dll', 'ja_dist/openjk_sp.x86_64.exe',
    'ja_dist/rdsp-vanilla_x86_64.dll', 'ja_dist/vcruntime140.dll', 'ja_dist/vcruntime140_1.dll', 'ja_k1/base/jagamex86_64.dll',
    'ja_k1/bin/SDL2.dll', 'ja_k1/bin/kja_keys_INPUT01.exe', 'ja_k1/bin/msvcp140.dll', 'ja_k1/bin/openjk_sp.x86_64.exe',
    'ja_k1/bin/rdsp-vanilla_x86_64.dll', 'ja_k1/bin/vcruntime140.dll', 'ja_k1/bin/vcruntime140_1.dll', 'k1game/KotorPatcher.dll',
    'k1game/patch_config.toml', 'k1game/patches/kja-bridge-k2.dll', 'k1game/patches/kja_handoff.ini',
    'k1game/patches/kja_keymap.ini', 'k1game/swkotor2.exe'))
RUNTIME = 'game/.kja/runtime/'


def must_be_ours(rel):
    return rel.casefold() in MUST_BE_OURS or rel.casefold().startswith(RUNTIME)


def update_can_place(setup, sha, objects):
    kind = setup.m['sources'][sha][0]
    return (kind == 'P' and sha in objects) or kind in ('C', 'R', 'M', 'X')


def short_list(paths):
    paths = sorted(paths)
    return ', '.join(paths[:3]) + (' and %d more' % (len(paths) - 3) if len(paths) > 3 else '')


def repair_message(path, sha, why):
    return ('Cannot update container %s (%s): %s. Restore a verified copy of the module or run the matching full Setup '
            'repair, then retry this offer.' % (path, sha, why))


def container_layout(spec, size):
    _, skeleton, rows = spec
    if size < 0:
        raise ValueError('negative container size')
    gaps, cur, sizes = [], 0, {}
    for offset, count, sha in sorted(rows):
        if not (cur <= offset <= offset + count <= size) or sizes.get(sha, count) != count:
            raise ValueError('invalid or inconsistent component offsets and sizes')
        if cur < offset:
            gaps.append((cur, offset))
        sizes[sha] = count
        cur = offset + count
    if cur < size:
        gaps.append((cur, size))
    count = sum(end - start for start, end in gaps)
    if sizes.get(skeleton, count) != count:
        raise ValueError('inconsistent skeleton size')
    sizes[skeleton] = count
    return sizes, gaps


def recover_from_installed(setup, base, pending):
    base_reloc = engine.Relocator(base['reference'], setup.dest, base.get('relocate_map'))
    layouts = ((base, set(base.get('relocate', [])), base_reloc), (setup.m, setup.relocate, setup.reloc))
    donors = ((doc['sources'].get(sha), rel, size, sha, rel in relocated, relocator)
              for doc, relocated, relocator in layouts for rel, size, sha in doc['files'])
    for spec, rel, size, sha, relocated, relocator in donors:
        if not pending:
            break
        if not spec or spec[0] != 'C':
            continue
        _, skeleton, rows = spec
        if skeleton not in pending and not any(part in pending for _, _, part in rows):
            continue
        try:
            _, gaps = container_layout(spec, size)
            with open(engine.lp(setup.dest + '/' + rel), 'rb') as f:
                if not relocated and os.fstat(f.fileno()).st_size != size:
                    continue
                data = relocator.backward(f.read()) if relocated else f.read(size + 1)
        except (OSError, TypeError, ValueError):
            continue
        if len(data) != size or sha_bytes(data) != sha:
            continue
        for offset, count, part in rows:
            if part in pending and setup.place_bytes(part, data[offset:offset + count], []):
                pending.remove(part)
        if skeleton in pending and setup.place_bytes(skeleton, b''.join(data[a:b] for a, b in gaps), []):
            pending.remove(skeleton)


def prepare_containers(setup, base, pack, objects):
    import zipfile
    sources = setup.m['sources']
    rebuild, owners, reasons = {}, {}, {}
    for rel, size, sha in setup.m['files']:
        spec = sources[sha]
        if spec[0] != 'C':
            continue
        try:
            if setup.good(rel, sha, deep=True):
                continue
        except OSError:
            pass
        setup.force.add(rel)
        if sha in rebuild:
            continue
        rebuild[sha] = rel
        try:
            sizes, _ = container_layout(spec, size)
        except (TypeError, ValueError) as error:
            raise SystemExit(repair_message(rel, sha, str(error))) from None
        for part, count in sizes.items():
            need(count == setup.size.get(part, count) == setup.parts.get(part, count),
                 repair_message(rel, sha, 'conflicting size for component ' + part))
            setup.parts[part] = setup.size[part] = setup.checked_parts[part] = count
            owners.setdefault(part, sha)

    if not rebuild:
        return
    pending = {part for part in owners if not setup.stored(part)}
    packed = pending & objects
    if packed:
        try:
            with zipfile.ZipFile(pack) as archive:
                for part in sorted(packed):
                    try:
                        info = archive.getinfo('o/' + part)
                        size = setup.checked_parts[part]
                        if info.file_size != size:
                            reasons[part] = 'signed pack object size mismatch'
                        elif setup.place_bytes(part, archive.read(info), []):
                            pending.remove(part)
                        else:
                            reasons[part] = 'signed pack object hash mismatch'
                    except (KeyError, OSError, zipfile.BadZipFile, RuntimeError, NotImplementedError):
                        reasons[part] = 'signed pack object missing or unreadable'
        except (OSError, zipfile.BadZipFile):
            reasons.update(dict.fromkeys(packed & pending, 'signed pack archive unreadable'))

    recover_from_installed(setup, base, pending)
    loaders = ((('R',), setup.from_retail), (('M',), setup.from_members), (('A', 'I'), setup.from_originals))
    for kinds, loader in loaders:
        todo = {part: [] for part in sorted(pending) if sources.get(part) and sources[part][0] in kinds}
        if not todo:
            continue
        try:
            loader(todo)
        except (OSError, KeyError, ValueError) as error:
            for part in todo:
                reasons.setdefault(part, 'source could not be read (%s)' % error)
        pending.difference_update(part for part in todo if setup.stored(part))
    if pending:
        part = min(pending)
        why = reasons.get(part) or setup.failed.get(part, {}).get('why') or 'no verified installed, cached, or offered bytes'
        sha = owners[part]
        raise SystemExit(repair_message(rebuild[sha], sha, '%d unavailable components, including %s (%s)'
                                       % (len(pending), part, why)))

    setup.failed.clear()
    setup.from_containers({sha: [] for sha in rebuild})
    for sha, failure in setup.failed.items():
        raise SystemExit(repair_message(rebuild[sha], sha, failure['why']))
    # These fallbacks are only for a staged part that disappears before Setup places it.
    setup.m['sources'] = dict(sources)
    for part in owners:
        setup.m['sources'].setdefault(part, ['P'])


def set_key(data, section, key, old, new):
    """INI bytes with section/key changed from old to new; unchanged when the player's value is something else.
    old None means: add the key to the section (or a new section) only when it is absent."""
    nl = b'\r\n' if b'\r\n' in data else b'\n'
    lines, inside, start = data.split(nl), False, None
    for i, line in enumerate(lines):
        text = line.strip()
        if text.startswith(b'[') and text.endswith(b']'):
            inside = text[1:-1].strip().lower() == section.lower().encode()
            if inside and start is None:
                start = i
            continue
        name, mark, value = text.partition(b'=')
        if inside and mark and name.strip().lower() == key.lower().encode():
            if old is None or value.strip() != old.encode():
                return data, 'kept the player value ' + value.strip().decode('ascii', 'replace')
            lines[i] = name.strip() + b'=' + new.encode()
            return nl.join(lines), 'changed %s -> %s' % (old, new)
    if old is not None:
        return data, 'key not present'
    if start is None:
        lines += [b'[' + section.encode() + b']', key.encode() + b'=' + new.encode(), b'']
    else:
        lines.insert(start + 1, key.encode() + b'=' + new.encode())
    return nl.join(lines), 'added ' + new


def apply_settings(rel, dest, work):
    soft = set(rel.get('soft', []))
    for row in rel.get('settings', []):
        path = row['path']
        need(path in soft and path.lower().endswith('.ini') and re.fullmatch('[A-Za-z0-9_]{1,40}', row['section'])
             and re.fullmatch('[A-Za-z0-9_]{1,60}', row['key']) and re.fullmatch('[0-9A-Za-z_.-]{1,40}', row['to']),
             'Unknown settings change in this update.')
        full = os.path.join(dest, path)
        if not os.path.isfile(engine.lp(full)):
            continue
        with open(engine.lp(full), 'rb') as f:
            data = f.read()
        changed, what = set_key(data, row['section'], row['key'], row['from'], row['to'])
        engine.say('SETTING', path, row['key'], what)
        if changed != data:
            keep = os.path.join(work, 'settings_before', path)
            os.makedirs(engine.lp(os.path.dirname(keep)), exist_ok=True)
            if not os.path.exists(engine.lp(keep)):
                with open(engine.lp(keep), 'xb') as f:
                    f.write(data)
            with open(engine.lp(full + '.kjatmp'), 'wb') as f:
                f.write(changed)
            os.replace(engine.lp(full + '.kjatmp'), engine.lp(full))


def arguments(argv):
    p = argparse.ArgumentParser(prog='KJA-Setup launcher-upgrade')
    p.add_argument('--game', required=True)
    p.add_argument('--offer', required=True)
    p.add_argument('--swtor')
    p.add_argument('--tester', action='store_true')
    p.add_argument('--jka')
    p.add_argument('--expected-index')
    p.add_argument('--steam-root', action='append')
    return p.parse_args(argv)


def upgrade(argv, allow_unsigned=False, feedback=None):
    a = arguments(argv)
    game = os.path.abspath(a.game)
    dest = os.path.dirname(game)
    languages.require(dest, update=True)
    state = os.path.join(dest, '.kja-setup')
    offer = os.path.abspath(a.offer)
    for name in ('installed.json', 'selection.json', 'manifest.json.gz'):
        need(os.path.isfile(os.path.join(state, name)), 'This install has no Setup record (' + name + '). Start KJA-Setup.exe from your install folder, press Install / Repair and leave it open until it says READY TO PLAY; then open the launcher again.')
    with open(os.path.join(state, 'installed.json'), encoding='utf-8') as f:
        installed = json.load(f)
    with open(os.path.join(state, 'selection.json'), encoding='utf-8') as f:
        chosen = json.load(f)
    trust = json.loads(read(os.path.join(game, '.kja', 'runtime', 'launcher', 'release_service_v001.json'), 65536))
    n, e = spki_numbers(base64.b64decode(trust['publicKeySpki']))
    signed = read(os.path.join(offer, UPDATE), 1 << 20)
    if os.path.isfile(os.path.join(offer, SIG)):
        need(rsa_verify(signed, read(os.path.join(offer, SIG), 4096), n, e), 'Update signature verification failed.')
    else:
        need(allow_unsigned, 'This update is not signed. It can only be applied by running its own Setup program.')
        engine.say('UPDATE', 'unsigned package: applied because you started this Setup yourself')
    top = json.loads(signed)
    need(top.get('schema') == 2 and top.get('repository') == trust['repository'] and top.get('channel') == trust['channel'],
         'This update is for a different release channel.')
    raw = read(os.path.join(offer, INDEX), 32 << 20)
    need(sha_bytes(raw) == top['index']['sha256'], 'Update index differs from the signed manifest.')
    need(not a.expected_index or a.expected_index == sha_bytes(raw), 'This is not the update that was queued.')
    recipe_raw = read(os.path.join(offer, RECIPE), 32 << 20)
    need(sha_bytes(recipe_raw) == top['recipe']['sha256'], 'Update recipe differs from the signed manifest.')
    rel, recipe = json.loads(raw), json.loads(recipe_raw)
    need(rel.get('schema') == SCHEMA and rel['version'] == top['version'], 'Unknown update format.')
    need(rel['base_index_sha256'] == installed['index_sha256'] == top['baseIndexSha256']
         and rel['base_manifest_sha256'] == installed['manifest_sha256'] == top['baseManifestSha256'],
         'This update is for a different installed build. Start KJA-Setup.exe from your install folder, press Install / Repair and leave it open until it says READY TO PLAY; then open the launcher again: it installs the update.')
    running = games_running()
    need(not running, 'Close the game before updating: ' + ', '.join(running))
    if feedback:
        feedback('target', rel['version'] if re.fullmatch(r'v\d+\.\d+\.\d+', rel['version']) else '')

    work = os.path.join(dest, '.kja-setup-work', 'update_' + rel['version'] + '_' + time.strftime('%Y%m%d_%H%M%S'))
    packs = os.path.join(work, 'packs')
    os.makedirs(packs, exist_ok=True)
    part = 'KJA_PACK_U001.zip'
    pack = os.path.join(packs, part)
    if recipe['objects']:
        whole = hashlib.sha256()
        if feedback:
            verified_bytes = 0
            total_bytes = sum(row['bytes'] for row in top['packs'])
            feedback('phase', 'Verifying local update files', f'{total_bytes:,} bytes listed in the update package')
        with open(pack, 'wb') as out:
            for row in top['packs']:
                data = read(os.path.join(offer, row['name']), 17 << 20)
                need(len(data) == row['bytes'] and sha_bytes(data) == row['sha256'], 'Update part is damaged: ' + row['name'])
                whole.update(data)
                out.write(data)
                if feedback:
                    verified_bytes += len(data)
                    feedback('phase', 'Verifying local update files',
                             f'{verified_bytes:,} of {total_bytes:,} bytes verified')
        need(whole.hexdigest() == recipe['pack']['sha256'], 'Reassembled update pack differs from the recipe.')
        with open(os.path.join(packs, 'INDEX.json'), 'w', encoding='utf-8') as f:
            json.dump({'objects': {sha: part for sha in recipe['objects']}, 'parts': {part: recipe['pack']}}, f)

    with gzip.open(os.path.join(state, 'manifest.json.gz')) as f:
        base = json.load(f)
    need(rows_digest(base['files']) == installed['manifest_sha256'],
         'Installed file list differs from the signed update base. Run the matching full Setup repair.')
    files = {row[0]: row for row in base['files']}
    # 'forget' paths leave the list but stay on disk exactly as they are (the player's, or private records of older builds).
    need(not set(rel.get('forget', [])) & set(rel['remove']), 'A path is both removed and left alone.')
    for path in list(rel['remove']) + list(rel.get('forget', [])):
        files.pop(path, None)
    for row in rel['files']:
        files[row[0]] = row
    rows = sorted(files.values())
    need(rows_digest(rows) == rel['manifest_sha256'], 'The updated file list does not match the signed update.')
    sources = dict(base['sources'])
    sources.update(rel['sources'])
    used = {row[2] for row in rows}
    for path, _, sha in rows:
        need(sources.get(sha), 'Cannot update %s (%s): missing file source record. Run the matching full Setup repair.'
             % (path, sha))
    for sha in sorted(used):
        spec = sources[sha]
        if spec[0] == 'C':
            used.add(spec[1])
            used.update(row[2] for row in spec[2])
    new = dict(base, candidate=rel['candidate'], version=rel['version'], files=rows,
               sources={sha: s for sha, s in sources.items() if sha in used},
               relocate=rel['relocate'], soft=rel.get('soft', []), parent=installed['index_sha256'], release_index=sha_bytes(raw))
    new.update({key: rel[key] for key in ('variant', 'exe_patches') if key in rel})   # v047: GOG updates name their own files
    engine.profiles.carry(base, installed, new)
    manifest = os.path.join(work, 'manifest.json.gz')
    with gzip.open(manifest, 'wt', encoding='utf-8', compresslevel=6) as f:
        json.dump(new, f, sort_keys=True, separators=(',', ':'))
    args = argparse.Namespace(action='install', manifest=manifest, dest=dest, packs=[packs], originals=[],
                              k2=chosen['k2'], k1=chosen['k1'], ja=chosen['ja'], swtor=a.swtor or chosen['swtor'], retail=[],
                              tools=None, report=None, dry=False, deep=False, ignore_space=False, version=rel['version'],
                              no_finish=False, no_shortcut=True, no_hd_movies=True)
    args.setup_feedback = feedback
    setup = UpdateSetup(args)
    # Player-owned files are placed only when missing; an update never replaces them.
    setup.force = {row[0] for row in rel['files']} - set(rel.get('soft', []))
    setup.index_override = sha_bytes(raw)
    setup.preflight()
    prepare_containers(setup, base, pack, set(recipe['objects']))
    if setup.parts != new.get('parts', {}):
        new['parts'] = setup.parts
        with gzip.open(manifest, 'wt', encoding='utf-8', compresslevel=6) as f:
            json.dump(new, f, sort_keys=True, separators=(',', ':'))
    removed = os.path.join(work, 'removed')

    def take_out(paths):
        for path in paths:
            source = os.path.join(dest, path)
            if os.path.isfile(engine.lp(source)):
                target = os.path.join(removed, path)
                os.makedirs(engine.lp(os.path.dirname(target)), exist_ok=True)
                os.replace(engine.lp(source), engine.lp(target))

    # Setup 48: check first, move later. Every file of the new list is checked before anything is moved or placed.
    if feedback:
        feedback('phase', 'Verifying files for the update', f'{len(rows):,} release files to check')
    changed = {row[0] for row in rel['files']}
    objects = set(recipe['objects'])
    keep, left = {}, []
    for sha, rels in setup.missing().items():
        mine = [r for r in rels if r in changed or must_be_ours(r)]
        if mine:
            keep[sha] = mine
        left.extend(r for r in rels if r not in mine)
    stuck = [r for sha, rels in keep.items() for r in rels if r not in changed and not update_can_place(setup, sha, objects)]
    need(not stuck, 'Kotor Academy needs %s, and it is missing or was changed on this PC. This update does not bring it, so '
         'nothing was changed: your installed version stays as it was. A security program often removes such a file: look in '
         'its quarantine or protection history and put it back, then press Check for Updates again. If it is not there, ask on '
         'our Discord and send KJA_SETUP_LOG.txt from your install folder.' % short_list(stuck))
    wanted = sum(setup.size[s] * len(r) for s, r in keep.items())
    free = shutil.disk_usage(dest).free
    need(free >= wanted + engine.UPDATE_RESERVE or setup.args.ignore_space, engine.space_message(wanted, free))
    if left:
        engine.say('UPDATE', 'LEFT48 %d file(s) that this update does not change are missing or differ from ours on this PC; the '
                   'update leaves them as they are: %s' % (len(left), short_list(left)))
    # A removed path that the new list uses again (as a file or as a folder) goes first, as before. Every other removed path goes
    # only when every file is in place, just before the launch check, so an update that stops leaves it where it was.
    reused = set()
    for path in files:
        parts = path.casefold().split('/')
        reused.update('/'.join(parts[:i]) for i in range(1, len(parts) + 1))
    early = [p for p in rel['remove'] if p.casefold() in reused]
    take_out(early)
    for path in early:
        if path in files and not any(path in r for r in keep.values()):
            keep.setdefault(files[path][2], []).append(path)
    setup.checked_need = keep
    setup.before_finish = lambda: take_out([p for p in rel['remove'] if p.casefold() not in reused])
    if left and feedback:
        feedback('left-files', len(left), short_list(left))
    code = setup.run()
    if code == 0:
        apply_settings(rel, dest, work)
        note = os.path.join(state, 'left_files_v048.json')
        if left:
            with open(note, 'w', encoding='utf-8') as f:
                json.dump({'version': rel['version'], 'at': time.strftime('%Y-%m-%dT%H:%M:%S'), 'files': sorted(left)}, f, indent=1)
            engine.say('UPDATE', 'LEFT48 the update finished and left %d file(s) as they are (list: .kja-setup/left_files_v048.json). '
                       'Repair in the launcher puts back the ones from the full install set.' % len(left))
        elif os.path.isfile(note):
            os.remove(note)
    engine.say('UPDATE', 'APPLIED ' + rel['version'] if code == 0 else 'DID NOT FINISH (exit %s); run it again to continue' % code)
    return code


if __name__ == '__main__':
    sys.exit(upgrade(sys.argv[1:]))
