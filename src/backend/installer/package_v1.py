"""Offline deterministic part builder; each finished asset is <=1,900,000,000 bytes."""
import argparse
import copy
from pathlib import Path
import shutil
import zipfile

from installer.common_v1 import Refused, contained, digest, no_links, read_json, write_json
from installer.release_v1 import ASSET_LIMIT, validate


def assemble(spec, store, out, *, mode, limit=ASSET_LIMIT, previous_assets=()):
    if mode not in ('release', 'dry-run') or not 1024 <= limit <= ASSET_LIMIT:
        raise Refused('Invalid package mode/asset limit')
    objects = validate(spec, allow_dry_run=mode == 'dry-run')
    out = no_links(out).resolve()
    store = no_links(store).resolve()
    if out.is_relative_to(store) or store.is_relative_to(out):
        raise Refused('Output must be separate from input objects')
    groups, group, estimate = [], [], 256
    assigned = set()
    for asset in previous_assets:
        shas = asset['objects']
        if (shas and len(shas) == len(set(shas)) and not assigned.intersection(shas)
                and all(sha in objects for sha in shas)
                and 256 + sum(objects[sha] + 512 for sha in shas) <= limit):
            groups.append(shas)
            assigned.update(shas)
    for sha, size in sorted(objects.items()):
        src = contained(store, sha)
        if digest(src) != sha or src.stat().st_size != size:
            raise Refused('Corrupt package input: ' + sha)
        if sha in assigned:
            continue
        # DEFLATE can expand incompressible input. ZIP_STORED gives an exact
        # conservative bound, portable independent archives, and stable bytes.
        cost = size + 512
        if cost + 256 > limit:
            raise Refused('Single object exceeds asset budget; an explicit chunk recipe is required')
        if group and estimate + cost > limit:
            groups.append(group)
            group, estimate = [], 256
        group.append(sha)
        estimate += cost
    if group:
        groups.append(group)
    if len(groups) > 990:
        raise Refused('Too many release parts')
    out.mkdir(parents=True, exist_ok=False)
    result = copy.deepcopy(spec)
    result['mode'] = mode
    result['release_ready'] = mode == 'release' and bool(spec.get('release_ready'))
    result['assets'] = []
    for number, shas in enumerate(groups, 1):
        path = out / f'payload-{number:03d}.zip'
        with zipfile.ZipFile(path, 'x', compression=zipfile.ZIP_STORED, allowZip64=True) as archive:
            for sha in shas:
                info = zipfile.ZipInfo('objects/' + sha, (1980, 1, 1, 0, 0, 0))
                info.compress_type = zipfile.ZIP_STORED
                info.create_system = 0
                info.external_attr = 0x20
                with contained(store, sha).open('rb') as source, archive.open(info, 'w', force_zip64=True) as destination:
                    shutil.copyfileobj(source, destination, 4 * 1024 * 1024)
        if path.stat().st_size > limit:
            raise Refused('Final archive exceeds asset cap; output retained for investigation')
        with zipfile.ZipFile(path) as archive:
            if archive.testzip() is not None:
                raise Refused('Archive CRC roundtrip failed')
        result['assets'].append({'name': path.name, 'bytes': path.stat().st_size,
                                 'sha256': digest(path), 'objects': shas})
    write_json(out / 'release.json', result)
    if (out / 'release.json').stat().st_size > limit:
        raise Refused('Release index exceeds asset limit')
    with (out / 'SHA256SUMS').open('x', encoding='ascii', newline='\n') as stream:
        for path in [out / x['name'] for x in result['assets']] + [out / 'release.json']:
            stream.write(digest(path) + '  ' + path.name + '\n')
    write_json(out / 'build_receipt.json', {'schema': 1, 'mode': mode, 'objects': len(objects),
               'raw_bytes': sum(objects.values()), 'asset_limit': limit, 'assets': result['assets'],
               'release_index_sha256': digest(out / 'release.json'), 'release_ready': result['release_ready']})
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--manifest', required=True, type=Path)
    parser.add_argument('--objects', required=True, type=Path)
    parser.add_argument('--out', required=True, type=Path)
    parser.add_argument('--mode', choices=('dry-run', 'release'), required=True)
    args = parser.parse_args()
    try:
        result = assemble(read_json(args.manifest), args.objects, args.out, mode=args.mode)
        print(f"Built {len(result['assets'])} parts; release_ready={result['release_ready']}")
        return 0
    except (Refused, OSError, KeyError, ValueError) as e:
        print('Build refused: ' + str(e))
        return 3


if __name__ == '__main__':
    raise SystemExit(main())
