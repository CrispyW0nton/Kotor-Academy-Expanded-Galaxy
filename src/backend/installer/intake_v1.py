"""Deterministic local owned-game intake. Never imports an installed mod folder.

Only explicit hash-pinned sources, one ZIP member or one KEY/BIF resource are read.
Recipes are data: no shell, arbitrary Python, downloads or account inspection.
"""
import hashlib
from pathlib import Path
import shutil
import struct
import zipfile

from installer.common_v1 import Refused, contained, digest, hash_value, no_links, object_digest, relative, write_json

MAX_RESOURCE = 256 * 1024 * 1024


def key_bif(root, recipe):
    keypath = contained(root, recipe['source'])
    data = keypath.read_bytes()
    if len(data) < 64 or data[:8] != b'KEY V1  ':
        raise Refused('Unsupported KEY version')
    bifs, count, bifoff, keyoff = struct.unpack_from('<IIII', data, 8)
    if bifs > 4096 or count > 1000000 or bifoff + bifs * 12 > len(data) or keyoff + count * 22 > len(data):
        raise Refused('Malformed KEY table bounds')
    wanted = recipe['resref'].encode('ascii')
    if len(wanted) > 16:
        raise Refused('Invalid KOTOR resref')
    matches = []
    for i in range(count):
        name, typ, rid = struct.unpack_from('<16sHI', data, keyoff + 22 * i)
        if name.rstrip(b'\0').lower() == wanted.lower() and typ == recipe['resource_type']:
            matches.append(rid)
    if len(matches) != 1:
        raise Refused('Missing/ambiguous KEY resource')
    rid = matches[0]
    bif_index, resource_index = rid >> 20, rid & 0xfffff
    if bif_index >= bifs:
        raise Refused('Invalid KEY BIF index')
    _, nameoff, namelen, _ = struct.unpack_from('<IIHH', data, bifoff + 12 * bif_index)
    if nameoff + namelen > len(data):
        raise Refused('Invalid KEY BIF filename')
    bifname = data[nameoff:nameoff + namelen].rstrip(b'\0').decode('ascii').replace('\\', '/')
    if bifname.casefold() != recipe['bif'].casefold():
        raise Refused('KEY resource points to a different BIF')
    bif = contained(root, recipe['bif'])
    if digest(bif) != recipe['bif_sha256']:
        raise Refused('Owned BIF hash mismatch')
    with bif.open('rb') as stream:
        header = stream.read(20)
        if len(header) != 20 or header[:8] != b'BIFFV1  ':
            raise Refused('Unsupported BIF format')
        variable, fixed, offset = struct.unpack_from('<III', header, 8)
        if fixed or resource_index >= variable or offset + variable * 16 > bif.stat().st_size:
            raise Refused('Unsupported/malformed BIF table')
        stream.seek(offset + 16 * resource_index)
        entryid, start, size, typ = struct.unpack('<IIII', stream.read(16))
        if entryid & 0xfffff != resource_index or typ != recipe['resource_type'] or size > MAX_RESOURCE or start + size > bif.stat().st_size:
            raise Refused('BIF resource bounds/identity mismatch')
        stream.seek(start)
        return stream.read(size)


def transform(data, recipe):
    if len(data) > MAX_RESOURCE:
        raise Refused('Resource exceeds intake budget')
    if hashlib.sha256(data).hexdigest() != recipe.get('input_sha256', recipe['sha256']):
        raise Refused('Extracted resource preimage hash mismatch: ' + recipe['id'])
    out = bytearray(data)
    last = 0
    for edit in recipe.get('edits', []):
        offset = edit['offset']
        payload = bytes.fromhex(edit['data_hex'])
        if not payload or len(payload) > 8192 or offset < last or offset + len(payload) > len(data):
            raise Refused('Overlapping/out-of-range binary patch')
        if hashlib.sha256(data[offset:offset + len(payload)]).hexdigest() != edit['before_sha256']:
            raise Refused('Binary patch old-value predicate failed')
        out[offset:offset + len(payload)] = payload
        last = offset + len(payload)
    if len(out) != recipe['bytes'] or hashlib.sha256(out).hexdigest() != recipe['sha256']:
        raise Refused('Deterministic intake output hash mismatch: ' + recipe['id'])
    return out


def build(recipes, roots, out):
    out = no_links(out).resolve()
    roots = {key: no_links(root).resolve() for key, root in roots.items()}
    if any(out.is_relative_to(root) or root.is_relative_to(out) for root in roots.values()):
        raise Refused('Intake staging must be outside both owned game installations')
    # Validate recipe paths/hashes before creating staging.
    unique = {}
    ids = set()
    for recipe in recipes:
        if recipe['id'] in ids:
            raise Refused('Duplicate intake recipe ID')
        ids.add(recipe['id'])
        if recipe['game'] not in roots or recipe['operation'] not in ('copy', 'zip_member', 'key_bif'):
            raise Refused('Unsupported intake operation/game')
        relative(recipe['source'])
        hash_value(recipe['sha256'])
        hash_value(recipe['source_sha256'])
        size = recipe['bytes']
        if not isinstance(size, int) or isinstance(size, bool) or size < 0:
            raise Refused('Invalid intake output size')
        if unique.setdefault(recipe['sha256'], size) != size:
            raise Refused('Conflicting intake object size')
        if recipe.get('member'):
            relative(recipe['member'])
    ancestor = out.parent
    while not ancestor.exists():
        ancestor = ancestor.parent
    if shutil.disk_usage(ancestor)[2] < sum(unique.values()) + 32 * 1024 * 1024:
        raise Refused('Insufficient owned-game staging volume space')
    out.mkdir(parents=True, exist_ok=False)
    objects = out / 'objects'
    objects.mkdir()
    outputs = []
    for recipe in recipes:
        root = roots[recipe['game']]
        src = contained(root, recipe['source'])
        if digest(src) != recipe['source_sha256']:
            raise Refused('Owned source hash mismatch: ' + recipe['id'])
        dst = objects / recipe['sha256']
        if dst.exists():
            if digest(dst) != recipe['sha256']:
                raise Refused('Intake object collision')
        elif recipe['operation'] == 'copy' and not recipe.get('edits'):
            if src.stat().st_size != recipe['bytes'] or recipe['source_sha256'] != recipe['sha256']:
                raise Refused('Copy recipe size/hash mismatch')
            with src.open('rb') as source, dst.open('xb') as destination:
                shutil.copyfileobj(source, destination, 4 * 1024 * 1024)
        else:
            if recipe['operation'] == 'key_bif':
                data = key_bif(root, recipe)
            elif recipe['operation'] == 'zip_member':
                with zipfile.ZipFile(src) as archive:
                    entries = [x for x in archive.infolist() if x.filename.casefold() == recipe['member'].casefold()]
                    if len(entries) != 1 or entries[0].filename != recipe['member'] or entries[0].file_size > MAX_RESOURCE or entries[0].flag_bits & 1:
                        raise Refused('Missing/ambiguous/oversized ZIP member')
                    data = archive.read(entries[0])
            else:
                if src.stat().st_size > MAX_RESOURCE:
                    raise Refused('Patch source exceeds budget')
                data = src.read_bytes()
            with dst.open('xb') as stream:
                stream.write(transform(data, recipe))
        if digest(src) != recipe['source_sha256'] or digest(dst) != recipe['sha256']:
            raise Refused('Source/output changed during intake')
        outputs.append({'id': recipe['id'], 'sha256': recipe['sha256'], 'bytes': recipe['bytes'],
                        'source_sha256': recipe['source_sha256']})
    receipt = {'schema': 1, 'recipe_sha256': object_digest(recipes), 'outputs': outputs,
               'role': 'local-only owned-game derivatives; never release assets'}
    write_json(out / 'receipt.json', receipt)
    return receipt
