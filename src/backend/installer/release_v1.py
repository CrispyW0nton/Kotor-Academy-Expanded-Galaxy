"""Trusted-index validation and bounded allowlisted payload extraction."""
from pathlib import Path
import shutil
import stat
import zipfile

from installer.common_v1 import (Refused, contained, digest, hash_value, no_links, read_json,
                                 relative, target)
from installer import swtor_content_v1, owned_content_v1, tslrcm_v1

ASSET_LIMIT = 1_900_000_000


def validate(spec, *, allow_dry_run=False):
    if spec.get('schema') != 1 or not isinstance(spec.get('build'), str):
        raise Refused('Unsupported release schema')
    if not allow_dry_run:
        if not spec.get('release_ready') or spec.get('mode') != 'release':
            raise Refused('This is an incomplete internal dry-run package, not a playable beta')
        if not spec.get('profile', {}).get('complete') or not spec.get('intake', {}).get('complete'):
            raise Refused('Release profile or owned-game intake is incomplete')
        if not spec.get('launch', {}).get('qualified') or not spec.get('acceptance', {}).get('windows_clean_machine'):
            raise Refused('Runtime/clean-machine acceptance is incomplete')
        if not spec.get('notices_complete') or not spec.get('corresponding_source_complete'):
            raise Refused('Notices/corresponding-source closure is incomplete')
    files = spec.get('files', [])
    if not files or len(files) > 100000:
        raise Refused('Invalid payload file count')
    names, objects = set(), {}
    for row in files:
        # Use a lexical validation root only; do not touch or discover game paths.
        parts = relative(row['target'])
        if len(parts) < 2 or parts[0] not in ('GAME', 'RUNTIME'):
            raise Refused('Invalid release target root')
        if parts[0] == 'GAME' and parts[1].casefold() in ('saves', 'cloudsaves', '.kja', 'swkotor2.exe'):
            raise Refused('Protected retail/user/control release target')
        key = row['target'].casefold()
        if key in names:
            raise Refused('Case-insensitive release target collision')
        names.add(key)
        hash_value(row['sha256'])
        if row['before_sha256'] != 'absent':
            hash_value(row['before_sha256'])
        if not isinstance(row['bytes'], int) or isinstance(row['bytes'], bool) or row['bytes'] < 0:
            raise Refused('Invalid object size')
        tslrcm_v1.reject_payload(row)
        swtor_gated = swtor_content_v1.validate_row(row, spec)
        owned_shipped = owned_content_v1.validate_row(row, spec)
        if not allow_dry_run and not (swtor_gated or owned_shipped):
            if row.get('disposition') not in ('PUBLIC_APPROVED', 'LOCAL_ONLY'):
                raise Refused('Uncleared content: ' + row['target'])
            if row.get('disposition') == 'LOCAL_ONLY' and not row.get('recipe'):
                raise Refused('Local output has no owned-game recipe')
            if row.get('disposition') == 'PUBLIC_APPROVED' and (not row.get('authors') or not row.get('url', '').startswith('https://') or not row.get('permission_evidence_sha256')):
                raise Refused('Missing author/source/permission evidence: ' + row['target'])
            if row.get('disposition') == 'PUBLIC_APPROVED':
                hash_value(row['permission_evidence_sha256'])
        if row.get('disposition') != 'LOCAL_ONLY':
            previous = objects.setdefault(row['sha256'], row['bytes'])
            if previous != row['bytes']:
                raise Refused('Inconsistent deduplicated object size')
    return objects


def load(index, expected_sha256, *, allow_dry_run=False):
    hash_value(expected_sha256)
    if digest(index) != expected_sha256:
        raise Refused('Release index checksum mismatch. Obtain the digest from a trusted release channel.')
    spec = read_json(index)
    validate(spec, allow_dry_run=allow_dry_run)
    return spec


def extract(spec, package_dir, out, *, reused=None):
    objects = validate(spec, allow_dry_run=True)
    out = no_links(out).resolve()
    assets = spec['assets']
    if not assets or len(assets) > 990:
        raise Refused('Invalid release asset count')
    reused = reused or {}
    seen, checks = set(), []
    reused_sources = {}
    for asset in assets:
        if len(relative(asset['name'])) != 1:
            raise Refused('Asset must be a simple filename')
        if asset['name'] in reused:
            hash_value(asset['sha256'])
            if not isinstance(asset['bytes'], int) or not 0 < asset['bytes'] <= ASSET_LIMIT or not asset['objects']:
                raise Refused('Invalid reused asset declaration')
            for sha in asset['objects']:
                path = reused[asset['name']].get(sha)
                if sha in seen or sha not in objects or path is None or path.stat().st_size != objects[sha] or digest(path) != sha:
                    raise Refused('Installed bytes cannot supply reused release part: ' + asset['name'])
                seen.add(sha)
                reused_sources[sha] = path
            continue
        src = contained(package_dir, asset['name'])
        if src.stat().st_size != asset['bytes'] or asset['bytes'] > ASSET_LIMIT or digest(src) != asset['sha256']:
            raise Refused('Missing/corrupt/oversized release asset: ' + asset['name'])
        with zipfile.ZipFile(src) as archive:
            infos = archive.infolist()
            allowed = set(asset['objects'])
            if len(allowed) != len(asset['objects']) or len(infos) != len(allowed):
                raise Refused('Duplicate/unlisted archive members')
            for entry in infos:
                parts = relative(entry.filename)
                if len(parts) != 2 or parts[0] != 'objects':
                    raise Refused('Unexpected archive member')
                sha = hash_value(parts[1])
                if sha not in allowed or sha not in objects or sha in seen:
                    raise Refused('Unlisted/duplicate archive object')
                if entry.file_size != objects[sha] or entry.flag_bits & 1 or stat.S_ISLNK(entry.external_attr >> 16):
                    raise Refused('Invalid archive object size/type')
                seen.add(sha)
        checks.append((src, asset))
    if seen != set(objects):
        raise Refused('Incomplete payload object set')
    # No destination is created until the complete archive structure and checksums
    # pass. Extraction has a per-member uncompressed size bound and no extractall.
    needed = sum(objects.values()) + 32 * 1024 * 1024
    ancestor = out.parent
    while not ancestor.exists():
        ancestor = ancestor.parent
    if shutil.disk_usage(ancestor)[2] < needed:
        raise Refused('Insufficient staging disk space')
    out.mkdir(parents=True, exist_ok=False)
    for sha, source in reused_sources.items():
        with source.open('rb') as stream, (out / sha).open('xb') as destination:
            shutil.copyfileobj(stream, destination, 4 * 1024 * 1024)
        if digest(out / sha) != sha:
            raise Refused('Installed source changed during reuse')
    for src, asset in checks:
        if digest(src) != asset['sha256']:
            raise Refused('Asset changed after validation')
        with zipfile.ZipFile(src) as archive:
            for sha in asset['objects']:
                dst = out / sha
                remaining = objects[sha]
                with archive.open('objects/' + sha) as source, dst.open('xb') as destination:
                    while remaining:
                        block = source.read(min(4 * 1024 * 1024, remaining))
                        if not block:
                            raise Refused('Truncated archive object')
                        destination.write(block)
                        remaining -= len(block)
                    if source.read(1):
                        raise Refused('Oversized archive object')
                if digest(dst) != sha:
                    raise Refused('Extracted object hash mismatch')
    return {'objects': len(objects), 'bytes': sum(objects.values())}
