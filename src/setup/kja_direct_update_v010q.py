"""Kotor Academy direct Setup (updater v010: engine v015; files that use the original cutscenes on purpose stay as they are): apply a signed update offer staged by the launcher (launcher-upgrade)."""
import argparse, base64, gzip, hashlib, hmac, json, os, re, shutil, subprocess, sys, time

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


def upgrade(argv, allow_unsigned=False):
    p = argparse.ArgumentParser(prog='KJA-Setup launcher-upgrade')
    p.add_argument('--game', required=True)
    p.add_argument('--offer', required=True)
    p.add_argument('--swtor')
    p.add_argument('--tester', action='store_true')
    p.add_argument('--jka')
    p.add_argument('--expected-index')
    p.add_argument('--steam-root', action='append')
    a = p.parse_args(argv)
    game = os.path.abspath(a.game)
    dest = os.path.dirname(game)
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

    work = os.path.join(dest, '.kja-setup-work', 'update_' + rel['version'] + '_' + time.strftime('%Y%m%d_%H%M%S'))
    packs = os.path.join(work, 'packs')
    os.makedirs(packs, exist_ok=True)
    if recipe['objects']:
        part = 'KJA_PACK_U001.zip'
        whole = hashlib.sha256()
        with open(os.path.join(packs, part), 'wb') as out:
            for row in top['packs']:
                data = read(os.path.join(offer, row['name']), 17 << 20)
                need(len(data) == row['bytes'] and sha_bytes(data) == row['sha256'], 'Update part is damaged: ' + row['name'])
                whole.update(data)
                out.write(data)
        need(whole.hexdigest() == recipe['pack']['sha256'], 'Reassembled update pack differs from the recipe.')
        with open(os.path.join(packs, 'INDEX.json'), 'w', encoding='utf-8') as f:
            json.dump({'objects': {sha: part for sha in recipe['objects']}, 'parts': {part: recipe['pack']}}, f)

    with gzip.open(os.path.join(state, 'manifest.json.gz')) as f:
        base = json.load(f)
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
    new = dict(base, candidate=rel['candidate'], version=rel['version'], files=rows,
               sources={sha: s for sha, s in sources.items() if sha in used},
               relocate=rel['relocate'], soft=rel.get('soft', []), parent=installed['index_sha256'], release_index=sha_bytes(raw))
    manifest = os.path.join(work, 'manifest.json.gz')
    with gzip.open(manifest, 'wt', encoding='utf-8', compresslevel=6) as f:
        json.dump(new, f, sort_keys=True, separators=(',', ':'))
    removed = os.path.join(work, 'removed')
    for path in rel['remove']:
        source = os.path.join(dest, path)
        if os.path.isfile(engine.lp(source)):
            target = os.path.join(removed, path)
            os.makedirs(engine.lp(os.path.dirname(target)), exist_ok=True)
            os.replace(engine.lp(source), engine.lp(target))
    args = argparse.Namespace(action='install', manifest=manifest, dest=dest, packs=[packs], originals=[],
                              k2=chosen['k2'], k1=chosen['k1'], ja=chosen['ja'], swtor=a.swtor or chosen['swtor'], retail=[],
                              tools=None, report=None, deep=False, ignore_space=False, version=rel['version'],
                              no_finish=False, no_shortcut=True, no_hd_movies=True)
    setup = engine.Setup(args)
    # Player-owned files are placed only when missing; an update never replaces them.
    setup.force = {row[0] for row in rel['files']} - set(rel.get('soft', []))
    setup.index_override = sha_bytes(raw)
    code = setup.run()
    if code == 0:
        apply_settings(rel, dest, work)
    engine.say('UPDATE', 'APPLIED ' + rel['version'] if code == 0 else 'DID NOT FINISH (exit %s); run it again to continue' % code)
    return code


if __name__ == '__main__':
    sys.exit(upgrade(sys.argv[1:]))
