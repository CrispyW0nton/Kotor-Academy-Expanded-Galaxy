"""Install choices for the paired release. Container parts and the full release identity stay untouched."""
import hashlib
import json
import os
import re

import kja_parts061_v001 as roster

PRESETS = ('full', 'lite', 'custom')
PARTS = {'hd', 'renderer', 'hdtex'}
LEGACY_LITE = {'hd', 'renderer'}   # v45: a Lite install made by Setup 40-44 keeps its HD textures until a fresh install
FILE = 'profile.json'
INVALID = 'Setup cannot read the saved install options. Check the install folder before continuing.'
UNSUPPORTED = 'These options need the matching Setup files. Download the latest full set and try again.'


# v45 (Dec 20 2026, director: "build it as Setup 45"): Lite also leaves out the HD texture packs (UCO, the Ultimate ... High
# Resolution packs and their compatibility patches). Every texture they place has a same-name original texture, except the ones
# in HDTEX_SWAP, which come from the base mods' own files instead, and MAL_wa01B, which nothing uses (retail models.bif,
# the Malachor modules and every Override model / txi checked Dec 20). Nothing else in these archives is used by the build.
HDTEX = frozenset({
    '25cf282dfb28ffdf1255008595d5feaa11683b3250d3d99e6e7e69dbe7553f33',  # Canonical Jedi Exile - Compatibility Patch-1060-3-0-1629717058.rar
    '6d781cd15eeceae1d87ff7cbfb0bdd8a99f2cd90123bde81ccca02f1d064ee8e',  # Fixed Hologram Models and Admiralty Redux - Compatibility Patch-1060-3-0-1629717
    '514c51b56e784b09d26c93e85b669daef1af34b0e479ffc0749ae99999676ed9',  # JCs Minor Fixes - Compatibility Patch-1060-3-0-1629717168.rar
    '28a09afd65caafe6aaf28bbaca08863ddc2aa56344e3380b92aea00dae9e84f3',  # JCs Minor Fixes - Compatibility Patch-1282-4-1-1629713341.rar
    '1110b6879a1a69103e8a56d944db5ccb650c149cbfc634b33e5c05203469e4f6',  # KOTOR 2 Community Patch - Compatibility Patch-1060-3-0-1629717259.rar
    'aae7b6984e70839e2059196618b3f38535dcac3aec4f802dd74079563605df37',  # Miscellaneous Compatibility Patches-1060-3-0-1629717320.rar
    '8bc574b9537112fda55032c9a4d7490a98c7fdc00d3ca6c860c1ccd3ae014db2',  # Miscellaneous Compatibility Patches-1282-4-1-1629713437.rar
    '16dbc3654bbaf4a15de5b6d89b649f2c5a44efcf1114f4055d0b11bae6149ee9',  # The Sith Lords Restored Content Mod - Compatibility Patch-1060-3-0-1629717420.ra
    '54862b9062d1caa891cbf05fe06fd77882bd9755a6c2349e4b5a64ac3bcb13bc',  # Ultimate Character Overhaul -REDUX- ( LITE ) - TPC Version-1060-3-0-1628674441.r
    '27ee469896ea7096672feef033b6c448f52680eb354dce20cd66915d23c98752',  # Ultimate Dantooine High Resolution - TPC Version-1103-2-1-1670680013.rar
    '810be6bccaaea067fdb4e74d5de0840f0a1e217f3492075b6beb2aa8b8fc2d89',  # Ultimate Dxun High Resolution - TPC Version-1105-1-1-1670681825.rar
    '61fd130601101471c40a6982c2b066208ea70b435d2cdc02e998fe5656b9b00b',  # Ultimate High Resolution Texture Pack - TPC Version-1100-1-1-1670426755.rar
    '6dbb6a726bd2dc930a7c338addffc39626d3a948d85458a2d1a20a708d4cc35b',  # Ultimate Korriban High Resolution - TPC Version-1104-1-0-1607783470.rar
    '9c587b682f8469c22093e9b718d1110a209c0666ece65dd007fceb9b002a11ee',  # Ultimate Korriban High Resolution - TPC Version-1367-1-2-1668960810.rar
    '711e16c8cfc82fa4a7d410ef4b7520f2564088b182be4cb493113121213c6bc0',  # Ultimate Malachor V High Resolution - TPC Version-1106-1-1-1670682360.rar
    '6dd006e47fe60bb078f2a2b061ab2a1e200c6b4b05b5a2e4cb448fbff324a426',  # Ultimate Nar Shaddaa High Resolution - TPC Version-1101-2-1-1670677562.rar
    '76c9267d1b06db45c5a0231a27e457a29f22ef00654d963b0ad3ed78dfd1364a',  # Ultimate Onderon High Resolution - TPC Version-1102-1-1-1670678459.rar
})
# The game's own update helper (game/.kja/runtime/setup) reads profile.json too: a release whose helper knows 'hdtex' carries
# this file. Without it, the helper of that release would refuse every update of an install with the HD textures left out.
HELPER_MARK = 'game/.kja/runtime/setup/_internal/installer/data/profile_parts_v001.json'
HDTEX_OLD = 'This Kotor Academy release cannot leave out the HD textures yet, so they are installed.'


def hdtex_ready(files):
    return any(row[0] == HELPER_MARK for row in files)


HDTEX_SWAP = {   # name -> (bytes, sha256, source) of the base mod's own version
    'dprepmed_h_fb01.tpc': (349680, '85fc3816ddc4126899bc5090f10cfa94fcd715c2dc0d47d7a6d564fdaaa4df2d', ['A', '7e922a771723fd3de1560cc7c40b71132505c96a620e11dc34450296e8b7c467', '[TSL]_Fixed_Hologram_Models_and_Admiralty_Redux_for_TSLRCM_v1.61/tslpatchdata/DPRepMed_H_FB01.tpc', {}]),
    'dp_repoff_f02.tpc': (349652, 'c407057b0cc49201cda7f230c17d9c502b92c551d86525863952bc5d189326e2', ['A', '7e922a771723fd3de1560cc7c40b71132505c96a620e11dc34450296e8b7c467', '[TSL]_Fixed_Hologram_Models_and_Admiralty_Redux_for_TSLRCM_v1.61/tslpatchdata/DP_RepOff_F02.tpc', {}]),
    'gotoholobdy.tpc': (174904, 'e43d7b2bcca4f92fe6361b7e3836993e420fe18fbd097d3fbce8916084ca9f65', ['A', '7e922a771723fd3de1560cc7c40b71132505c96a620e11dc34450296e8b7c467', '[TSL]_Fixed_Hologram_Models_and_Admiralty_Redux_for_TSLRCM_v1.61/tslpatchdata/GotoHoloBdy.tpc', {}]),
    'n_admrlcede01.tpc': (349708, '3184f9396b4330c927ee4a556f2656ada03d1c0a3fd51fc7e99bd722c2cd0744', ['A', '7e922a771723fd3de1560cc7c40b71132505c96a620e11dc34450296e8b7c467', '[TSL]_Fixed_Hologram_Models_and_Admiralty_Redux_for_TSLRCM_v1.61/tslpatchdata/N_AdmrlCede01.tpc', {}]),
    'n_admrlonasi01.tpc': (349708, '53e15c3e4a6f5bf884c1b9b296ee40c3624483158337868441fbfd2b104711a3', ['A', '7e922a771723fd3de1560cc7c40b71132505c96a620e11dc34450296e8b7c467', '[TSL]_Fixed_Hologram_Models_and_Admiralty_Redux_for_TSLRCM_v1.61/tslpatchdata/N_AdmrlOnasi01.tpc', {}]),
    'n_mainofc01.tga': (1048620, 'b2ddb4617252d2c450c5fbedd4b813a2f8c82dfcd485788a3e4ace7a550aab41', ['A', '2dbdc868cc003be8512b636f29615f537d027b9958ab1f19b26cec2eac368ce4', 'N_MainOfC01.tga', {}]),
    'n_miner01corpse.tga': (1048620, '2a189f1f8c6f2a26ec320f3ca47d183a0467af16da80d709f14c4536e5a0d75b', ['A', '2dbdc868cc003be8512b636f29615f537d027b9958ab1f19b26cec2eac368ce4', 'N_Miner01Corpse.tga', {}]),
    'duro_mask.tga': (48423, 'd600791130becfd674bc779d458e519116a499026fd54178d2710762be2c03a6', ['I', '94c99c4807da4b304de6e0efed1be55e0f43d13cc5a274582ed3323ac0e2f1a6', 'app/override/duro_mask.tga', {'language': 'english'}]),
    'n_duros06.tga': (633877, 'd6e3ea2d182d2ea7d13b7260e767db25310f1e4b3651bdc18a53837fddf615c6', ['I', '94c99c4807da4b304de6e0efed1be55e0f43d13cc5a274582ed3323ac0e2f1a6', 'app/override/n_duros06.tga', {'language': 'english'}]),
}


def choice(preset, off):
    if preset not in PRESETS or not off <= PARTS:
        raise SystemExit(INVALID)
    if preset == 'lite':
        return preset, (set(off) if off == LEGACY_LITE else PARTS.copy())
    return preset, (off if preset == 'custom' else set())


def load(dest):
    try:
        with open(os.path.join(dest, '.kja-setup', FILE), encoding='utf-8') as f:
            doc = json.load(f)
    except FileNotFoundError:
        return 'full', set()
    except (OSError, ValueError):
        raise SystemExit(INVALID)
    if (not isinstance(doc, dict) or doc.get('schema') != 'kja.profile.v3'
            or not isinstance(doc.get('off'), list) or not all(isinstance(x, str) for x in doc['off'])):
        raise SystemExit(INVALID)
    preset, off = choice(doc.get('profile'), set(doc['off']))
    if sorted(off) != doc['off']:
        raise SystemExit(INVALID)
    return preset, off


def carry(base, installed, new):
    # Carry the reviewed baseline when the offer advances its index.
    if ((installed['index_sha256'], installed['manifest_sha256']) == (roster.INDEX, roster.ROWS)
            or base.get('lite_base') == roster.INDEX
            or installed['index_sha256'] in roster.PUBLIC_DESCENDANTS):  # v41: chain updated by a pre-v40 helper
        new['lite_base'] = roster.INDEX


def configure(setup, sha_file):
    args, m = setup.args, setup.m
    setup.full_files = m['files']
    saved, previous = load(setup.dest)
    preset = getattr(args, 'profile', None)
    names = getattr(args, 'off', None)
    if names is not None and preset != 'custom':
        raise SystemExit('Choose Custom to change individual options.')
    setup.preset, setup.off = choice(preset or saved, previous if names is None else set(filter(None, names.split(','))))
    if 'hdtex' in setup.off and not hdtex_ready(setup.full_files):
        setup.off = setup.off - {'hdtex'}   # v45: HDTEX_OLD (a new set: choice() may return `previous` itself)
    if args.action == 'finish' and (setup.preset, setup.off) != (saved, previous):
        raise SystemExit('Use Install / Repair to change install options.')
    setup.restore_hd = False
    setup.shared = bool(setup.off)
    if not (setup.off or previous):
        return

    # The archived composition gzip precedes the offer. Only metadata planning may use that exact preimage.
    index = m.get('release_index')
    if args.action == 'plan' and index != roster.INDEX and sha_file(args.manifest) == roster.TARGET:
        index = roster.INDEX
    if index == roster.INDEX:
        digest = hashlib.sha256()
        for path, _, sha in sorted(setup.full_files):
            digest.update(f'{path}\t{sha}\n'.encode())
        if digest.hexdigest() != roster.ROWS:
            raise SystemExit(UNSUPPORTED)
    elif ((m.get('lite_base') != roster.INDEX and m.get('release_index') not in roster.PUBLIC_DESCENDANTS)  # v41: see roster
          or not m.get('parent') or m.get('version') == 'v0.2.61'):
        raise SystemExit(UNSUPPORTED)
    if (m.get('variant') or {}).get('name') not in (None, 'gog'):
        raise SystemExit(UNSUPPORTED)   # v047: the GOG list differs from the Steam one only in game-program files, no option touches them

    if 'renderer' in setup.off:
        # If a release changes the active registry, require a new review before omitting any scene.
        pins = {p: h for p, _, h in setup.full_files if p in roster.BINDINGS}
        if pins != roster.BINDINGS or not set(pins) <= setup.relocate:
            raise SystemExit(UNSUPPORTED)
        if args.action == 'install' and os.path.isdir(os.path.join(setup.dest, roster.SCENE)):
            raise SystemExit('This folder already has the Telos scene pack. Keep it selected or choose an empty install folder.')
    if ('hdtex' in setup.off and 'hdtex' not in previous and args.action == 'install'
            and os.path.isfile(os.path.join(setup.dest, '.kja-setup', 'installed.json'))):
        raise SystemExit('Leaving out the HD textures needs an empty install folder. Choose a new folder, or choose Custom and keep HD textures ticked.')
    rows, movies = [], []
    for row in setup.full_files:
        path, size, sha = row
        if 'renderer' in setup.off and path.startswith(roster.SCENE):
            if (m['sources'][sha] != ['P'] or path in setup.soft or path in setup.relocate
                    or os.path.splitext(path)[1].lower() not in ('', '.json', '.txt', '.kwchunk2', '.kwtex2')):
                raise SystemExit(UNSUPPORTED)
            continue
        src = m['sources'][sha]
        if src[0] in ('A', 'I') and src[1] in HDTEX and 'hdtex' in setup.off:
            name = path.rsplit('/', 1)[-1].casefold()
            if not re.fullmatch(r'(?:k1)?game/Override/[^/]+\.(?:tpc|tga|txi)', path, re.I) or path in setup.relocate:
                raise SystemExit(UNSUPPORTED)
            setup.soft.discard(path)
            setup.keep_original.pop(path, None)
            if name not in HDTEX_SWAP:
                continue   # the original texture of the same name is used
            length, base, source = HDTEX_SWAP[name]
            m['sources'].setdefault(base, source)
            if m['sources'][base] != source:
                raise SystemExit(UNSUPPORTED)
            rows.append([path, length, base])
            continue
        if src[0] in ('A', 'I') and src[1] in HDTEX and 'hdtex' in previous:
            setup.force.add(path)   # back to Full: the HD texture replaces the original or base-mod one
        if src[:2] == ['A', roster.ARCHIVE] and ('hd' in previous or 'hd' in setup.off):
            movies.append(path)
            name = path.rsplit('/', 1)[-1]
            if (path not in setup.soft or not re.fullmatch(r'(?:k1)?game/Movies/[^/]+\.bik', path, re.I)
                    or src[2].replace('\\', '/').split('/')[-1].casefold() != name.casefold()
                    or name.casefold() not in roster.MOVIES):
                raise SystemExit(UNSUPPORTED)
            length, retail = roster.MOVIES[name.casefold()]
            # The regular retail reader checks the exact SHA again when placing it.
            if 'hd' in setup.off:
                m['sources'].setdefault(retail, ['R'])
                if m['sources'][retail] != ['R']:
                    raise SystemExit(UNSUPPORTED)
                row = [path, length, retail]
            else:
                setup.restore_hd = True
            setup.soft.discard(path)
            setup.keep_original.pop(path, None)
            if ('hd' in previous) != ('hd' in setup.off):
                target = os.path.join(setup.dest, path)
                if args.action == 'install' and os.path.exists(target) and sha_file(target) not in (sha, retail):
                    raise SystemExit('A cutscene has been changed. Back it up and restore the original before switching.')
                setup.force.add(path)
        rows.append(row)
    if 'hd' in setup.off and hashlib.sha256('\n'.join(sorted(movies)).encode()).hexdigest() != roster.MOVIE_PATHS:
        raise SystemExit(UNSUPPORTED)
    setup.skip_optional = 'hd' in setup.off
    m['files'] = rows


def save(setup, write):
    folder = setup.dest + '/.kja-setup'
    if setup.off or os.path.isfile(os.path.join(folder, FILE)):
        write(folder, FILE, json.dumps({'schema': 'kja.profile.v3', 'profile': setup.preset,
                                       'off': sorted(setup.off)}).encode())


# Only newly written, hash-checked static payloads. No links to a source, cache, existing install or player file.
STATIC = re.compile(r'(?:(?:k1)?game/(?:override/[^/]+\.(?:mdl|mdx|tga|tpc|dds)|data/[^/]+\.bif|'
                    r'texturepacks/[^/]+\.erf|stream(?:voice|sounds|music)/.+\.(?:mp3|wav)|movies/[^/]+\.bik)'
                    r'|ja(?:_k1)?/base/[^/]+\.pk3)', re.I)
BATCH = 900


def share(setup, size, rels):
    return (setup.shared and size >= 8192 and len(rels) > 1
            and all(r not in setup.relocate and r not in setup.soft and STATIC.fullmatch(r) for r in rels))


def estimate(setup, places, compressible, is_movie, ratio):
    # Count copies the writer actually creates, including independent groups for high-fanout objects.
    disk = 0
    for sha, rels in places.items():
        if not rels:
            continue
        size = setup.size[sha]
        count = len(rels)
        if share(setup, size, rels):
            count = (count + BATCH - 1) // BATCH
        elif size > 8 << 20 and all(is_movie(p) for p in rels):
            count = 1
        disk += size * count * (ratio if size >= 8192 and compressible(rels[0]) else 1)
    return round(disk)
