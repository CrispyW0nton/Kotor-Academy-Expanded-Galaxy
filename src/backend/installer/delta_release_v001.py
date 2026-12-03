"""Build and verify the signed UPDATE01 transport. Payload bytes are opaque."""
import argparse
import base64
from contextlib import nullcontext
import hashlib
import json
from pathlib import Path
import re
import shutil
import tempfile

from installer import release_v1
from installer.common_v1 import Refused, contained, digest, hash_value, no_links, object_digest, read_json, write_json

MANIFEST = 'update-manifest-v2.json'
SIGNATURE = 'update-manifest-v2.sig'
INDEX = 'release.json'
RECIPE = 'chunk-recipe-v2.json'
CHUNK = 1024 * 1024
PACK = 16 * CHUNK
INDEX_LIMIT = 32 * CHUNK
MANIFEST_LIMIT = CHUNK
CHANNELS = ('beta', 'hotfix')
VERSION = re.compile(r'v(0|[1-9][0-9]{0,8})\.(0|[1-9][0-9]{0,8})\.(0|[1-9][0-9]{0,8})')
REPO = re.compile(r'[A-Za-z0-9][A-Za-z0-9-]{0,38}/[A-Za-z0-9_][A-Za-z0-9_.-]{0,99}')
PACK_NAME = re.compile(r'chunks-[0-9]{4}\.bin')


def version(value):
    match = VERSION.fullmatch(value) if isinstance(value, str) else None
    if not match:
        raise Refused('Expected a numeric version such as v0.2.1')
    return tuple(map(int, match.groups()))


def is_int(value, minimum, maximum):
    return type(value) is int and minimum <= value <= maximum


def trust(path):
    from cryptography.hazmat.primitives.asymmetric.rsa import RSAPublicKey
    from cryptography.hazmat.primitives.serialization import load_der_public_key
    cfg = read_json(path, 8192)
    if (not REPO.fullmatch(cfg['repository']) or cfg['repository'].endswith('.')
            or cfg['channel'] not in CHANNELS):
        raise Refused('Use the reviewed public repository and beta or hotfix channel')
    key = load_der_public_key(base64.b64decode(cfg['publicKeySpki'], validate=True))
    if not isinstance(key, RSAPublicKey) or key.key_size != 3072:
        raise Refused('Expected the pinned RSA-3072 public key')
    return cfg, key


def rsa_parameters():
    from cryptography.hazmat.primitives import hashes
    from cryptography.hazmat.primitives.asymmetric import padding
    return padding.PKCS1v15(), hashes.SHA256()


def read_offer(folder, configuration, *, expected_channel=None):
    from cryptography.exceptions import InvalidSignature
    cfg, key = trust(configuration)
    path = contained(folder, MANIFEST)
    signature = contained(folder, SIGNATURE)
    if not 0 < path.stat().st_size <= MANIFEST_LIMIT or signature.stat().st_size != 384:
        raise Refused('Invalid update signature or manifest size')
    raw = path.read_bytes()
    try:
        key.verify(signature.read_bytes(), raw, *rsa_parameters())
    except InvalidSignature as error:
        raise Refused('Update signature verification failed') from error
    # The same immutable bytes that passed signature verification are parsed.
    def unique(pairs):
        values = dict(pairs)
        if len(values) != len(pairs):
            raise Refused('Duplicate key in signed update')
        return values

    offer = json.loads(raw, object_pairs_hook=unique)
    if (offer['schema'] != 2 or offer['repository'] != cfg['repository']
            or offer['channel'] not in CHANNELS
            or offer['channel'] != (expected_channel or cfg['channel'])
            or not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9._-]{0,99}', offer['candidate'])):
        raise Refused('Invalid signed repository, channel or release identity')
    version(offer['version'])
    if not isinstance(offer['notes'], str) or len(offer['notes']) > 27000:
        raise Refused('Invalid signed notes')
    hash_value(offer['baseIndexSha256'])
    hash_value(offer['baseManifestSha256'])
    if not isinstance(offer['packs'], list) or len(offer['packs']) > 990:
        raise Refused('Invalid chunk pack list')
    assets = [offer['index'], offer['recipe'], *offer['packs']]
    names = [asset['name'] for asset in assets]
    if names[:2] != [INDEX, RECIPE] or len(names) != len(set(names)):
        raise Refused('Invalid or repeated update asset')
    for asset in assets:
        name = asset['name']
        if name not in (INDEX, RECIPE) and not PACK_NAME.fullmatch(name):
            raise Refused('Invalid chunk pack name')
        if not is_int(asset['bytes'], 1, INDEX_LIMIT if name in (INDEX, RECIPE) else PACK):
            raise Refused('Invalid signed update asset size')
        hash_value(asset['sha256'])
    return offer


def checked_asset(folder, asset):
    path = contained(folder, asset['name'])
    if path.stat().st_size != asset['bytes'] or digest(path) != asset['sha256']:
        raise Refused('Missing or corrupt update asset: ' + asset['name'])
    return path


def describe(path):
    return {'name': path.name, 'bytes': path.stat().st_size, 'sha256': digest(path)}


def by_target(spec):
    return {row['target'].casefold(): row for row in spec['files']}


def changed_rows(previous, spec):
    old, new = by_target(previous), by_target(spec)
    locked = ('profile', 'intake', 'shortcuts', 'requirements', 'director_decision', 'owned_content_decision')
    if any(previous.get(key) != spec.get(key) for key in locked):
        raise Refused('Profile, intake, owned content or shortcut policy changed. Use the reviewed installer.')
    retired = {p.casefold() for p in spec.get('retirements', [])}
    if retired != old.keys() - new.keys() or len(retired) != len(spec.get('retirements', [])):
        raise Refused('Retirements must exactly match the admitted predecessor')
    changes = []
    for key in old.keys() | new.keys():
        p, n = old.get(key), new.get(key)
        if p and n and p['target'] != n['target']:
            raise Refused('An owned path changed spelling')
        for row in (p, n):
            if row and row.get('optional_component') is not None:
                raise Refused('Optional archives are installed locally by Setup')
        if p and n and p['sha256'] == n['sha256'] and p['bytes'] == n['bytes']:
            if (p.get('disposition') == 'LOCAL_ONLY') != (n.get('disposition') == 'LOCAL_ONLY'):
                raise Refused('Local ownership policy changed. Use the reviewed installer.')
            continue
        if (key.startswith(('runtime/setup/', 'runtime/launcher/'))
                or any(row and row.get('disposition') == 'LOCAL_ONLY' for row in (p, n))):
            raise Refused('A stable launcher, Setup or local derivative changed. Use the reviewed installer.')
        if n:
            changes.append((p, n))
    return sorted(changes, key=lambda pair: pair[1]['target'].casefold())


def chunks(path, row):
    seen, total = hashlib.sha256(), 0
    with path.open('rb') as source:
        for data in iter(lambda: source.read(CHUNK), b''):
            offset = total
            total += len(data)
            if total > row['bytes']:
                raise Refused('Build object exceeds admitted size')
            seen.update(data)
            yield offset, hashlib.sha256(data).hexdigest(), data
    if total != row['bytes'] or seen.hexdigest() != row['sha256']:
        raise Refused('Build object does not match admission: ' + row['target'])


class PackWriter:
    def __init__(self, out):
        self.out = out
        self.paths = []
        self.references = {}
        self.size = PACK

    def add(self, sha, data):
        if sha in self.references:
            return
        if self.size + len(data) > PACK:
            if len(self.paths) == 990:
                raise Refused('Update exceeds the release asset count. Stage the reviewed full installer.')
            path = self.out / f'chunks-{len(self.paths) + 1:04}.bin'
            path.touch(exist_ok=False)
            self.paths.append(path)
            self.size = 0
        path = self.paths[-1]
        self.references[sha] = {'pack': path.name, 'offset': self.size, 'bytes': len(data)}
        with path.open('ab') as output:
            output.write(data)
        self.size += len(data)


def make_recipe(changes, before, after, out):
    pack = PackWriter(out)
    files = {}
    for old, row in changes:
        old_chunks = {}
        if old:
            for offset, sha, _ in chunks(contained(before, old['sha256']), old):
                old_chunks.setdefault(sha, offset)
        refs = []
        for _, sha, data in chunks(contained(after, row['sha256']), row):
            local = old_chunks.get(sha)
            if local is None:
                pack.add(sha, data)
            refs.append({'sha256': sha, 'bytes': len(data), 'oldOffset': local})
        files[row['target']] = refs
    return {'schema': 2, 'files': files, 'chunks': pack.references}, [describe(p) for p in pack.paths]


def reconstruct(folder, offer, recipe, changes, old_source, output):
    """Check every pack and output. The caller supplies only receipt-owned source paths."""
    if recipe['schema'] != 2 or set(recipe['files']) != {row['target'] for _, row in changes}:
        raise Refused('Chunk recipe does not match changed files')
    table = recipe['chunks']
    packs = {asset['name']: checked_asset(folder, asset) for asset in offer['packs']}
    pack_sizes = {asset['name']: asset['bytes'] for asset in offer['packs']}
    runs = {name: [] for name in packs}
    for sha, ref in table.items():
        hash_value(sha)
        name = ref['pack']
        if (name not in packs or not is_int(ref['bytes'], 1, CHUNK)
                or not is_int(ref['offset'], 0, pack_sizes[name] - ref['bytes'])):
            raise Refused('Invalid packed chunk address')
        runs[name].append((ref['offset'], ref['bytes']))
    for name, segments in runs.items():
        end = 0
        for offset, count in sorted(segments):
            if offset != end:
                raise Refused('Chunk pack coverage has a gap or overlap')
            end += count
        if end != pack_sizes[name]:
            raise Refused('Chunk pack coverage differs from the signed size')

    needed = sum({row['sha256']: row['bytes'] for _, row in changes}.values())
    if shutil.disk_usage(output.parent)[2] < needed + 32 * CHUNK:
        raise Refused('Insufficient space to reconstruct the changed files')
    output.mkdir(exist_ok=False)
    supplied, used = {}, set()
    for old, row in changes:
        refs = recipe['files'][row['target']]
        if not isinstance(refs, list) or len(refs) != (row['bytes'] + CHUNK - 1) // CHUNK:
            raise Refused('Invalid chunk count for ' + row['target'])
        destination = contained(output, row['sha256'])
        copy_needed = not destination.exists()
        with (destination.open('xb') if copy_needed else nullcontext()) as stream:
            remaining = row['bytes']
            seen = hashlib.sha256()
            for ref in refs:
                sha = hash_value(ref['sha256'])
                count = min(CHUNK, remaining)
                if not is_int(ref['bytes'], count, count):
                    raise Refused('Invalid file chunk length')
                offset = ref['oldOffset']
                if offset is None:
                    packed = table[sha]
                    if packed['bytes'] != count:
                        raise Refused('Packed range length differs from its file reference')
                    path, offset = packs[packed['pack']], packed['offset']
                    used.add(sha)
                else:
                    if not old or not is_int(offset, 0, old['bytes'] - count) or offset % CHUNK:
                        raise Refused('Invalid predecessor chunk offset')
                    path = old_source(old)
                with path.open('rb') as source:
                    source.seek(offset)
                    data = source.read(count)
                if len(data) != count or hashlib.sha256(data).hexdigest() != sha:
                    raise Refused('Corrupt or modified chunk: ' + row['target'])
                if stream:
                    stream.write(data)
                seen.update(data)
                remaining -= count
            if remaining or seen.hexdigest() != row['sha256']:
                raise Refused('Reconstructed object digest differs: ' + row['target'])
        supplied[row['sha256']] = destination
    if set(table) != used:
        raise Refused('Unreferenced chunks in the staged feed')
    return supplied


def build(args, *, signing_key=None):
    from cryptography.hazmat.primitives.asymmetric.rsa import RSAPrivateKey
    from cryptography.hazmat.primitives.serialization import load_pem_private_key

    current_version = version(args.version)
    prior = release_v1.load(args.previous, args.previous_sha256)
    admitted = release_v1.load(args.admitted, args.admitted_sha256)
    if prior.get('public_version') and current_version <= version(prior['public_version']):
        raise Refused('Version must advance the signed predecessor')
    if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9._-]{0,99}', admitted['build']):
        raise Refused('Invalid admitted build identifier')
    changes = changed_rows(prior, admitted)
    old = by_target(prior)
    spec = dict(admitted, public_version=args.version, base_manifest_sha256=object_digest(prior))
    # Transport v2 supplies objects directly. The original full installer index stays separate.
    spec.update(assets=[], files=[dict(row, before_sha256=old.get(row['target'].casefold(), {}).get('sha256', 'absent'))
                                 for row in admitted['files']])
    release_v1.validate(spec)
    cfg, public_key = trust(args.trust)
    out = no_links(args.out).resolve()
    before, after = (no_links(path).resolve() for path in (args.previous_objects, args.objects))
    if any(out.is_relative_to(root) or root.is_relative_to(out) for root in (before, after)):
        raise Refused('Stage output must be separate from build inputs')
    key = signing_key
    if key is None:
        key_path = no_links(args.key).resolve()
        workspace = next((p for p in Path(__file__).resolve().parents if p.name.casefold() == 'custompatches'), None)
        if (workspace and key_path.is_relative_to(workspace)) or any(key_path.is_relative_to(root) for root in (before, after, out)):
            raise Refused('Keep the release signing key outside the project, build inputs and staging tree')
        key = load_pem_private_key(key_path.read_bytes(), password=None)
    if not isinstance(key, RSAPrivateKey) or key.public_key().public_numbers() != public_key.public_numbers():
        raise Refused('Signing key does not match the installed trust')
    notes_path = no_links(args.notes)
    if notes_path.stat().st_size > 27000:
        raise Refused('Release notes exceed the metadata budget')
    notes = notes_path.read_text(encoding='utf-8-sig').strip()
    if not notes:
        raise Refused('Supply the reviewed changelog')

    out.mkdir(parents=True, exist_ok=False)
    feed = out / 'upload.pending'
    feed.mkdir()
    recipe, packs = make_recipe(changes, before, after, feed)
    write_json(feed / INDEX, spec)
    write_json(feed / RECIPE, recipe)
    offer = {'schema': 2, 'repository': cfg['repository'], 'channel': cfg['channel'],
             'version': args.version, 'candidate': spec['build'], 'notes': notes,
             'baseIndexSha256': args.previous_sha256, 'baseManifestSha256': spec['base_manifest_sha256'],
             'index': describe(feed / INDEX), 'recipe': describe(feed / RECIPE), 'packs': packs}
    write_json(feed / MANIFEST, offer)
    with (feed / SIGNATURE).open('xb') as signature:
        signature.write(key.sign((feed / MANIFEST).read_bytes(), *rsa_parameters()))
    verified = read_offer(feed, args.trust)
    for field in ('index', 'recipe'):
        checked_asset(feed, verified[field])
    with tempfile.TemporaryDirectory(prefix='verification-', dir=out) as staging:
        reconstruct(feed, verified, recipe, changes, lambda row: contained(before, row['sha256']),
                    Path(staging) / 'new')
    transfer = sum(p.stat().st_size for p in feed.iterdir())
    full = sum(part['bytes'] for part in admitted['assets']) or sum(release_v1.validate(admitted).values())
    receipt = {'tag': f"{cfg['channel']}-{args.version}", 'repository': cfg['repository'],
               'candidate': spec['build'], 'admittedIndexSha256': args.admitted_sha256,
               'baseIndexSha256': args.previous_sha256, 'fullPayloadBytes': full, 'transferBytes': transfer,
               'changedFiles': len(changes), 'verifiedUploadAssets': [describe(p) for p in sorted(feed.iterdir())]}
    write_json(out / 'STAGE_RECEIPT_v001.json', receipt)
    with (out / 'CHANGELOG_v001.md').open('x', encoding='utf-8') as log:
        log.write(f"# {receipt['tag']}\n\n{notes}\n")
    feed.rename(out / 'upload')
    print(f"{receipt['tag']}: {transfer:,} update bytes versus {full:,} full payload bytes. Staged in upload/.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('admitted', 'previous', 'previous-objects', 'objects', 'trust', 'key', 'notes', 'out'):
        parser.add_argument('--' + name, required=True, type=Path)
    for name in ('admitted-sha256', 'previous-sha256', 'version'):
        parser.add_argument('--' + name, required=True)
    try:
        build(parser.parse_args())
    except (Refused, OSError, ValueError, KeyError, TypeError) as error:
        parser.exit(3, 'Release staging refused: ' + str(error) + '\n')


if __name__ == '__main__':
    main()
