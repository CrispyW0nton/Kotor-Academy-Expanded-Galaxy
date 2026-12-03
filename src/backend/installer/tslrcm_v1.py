"""Read-only, bounded TSLRCM footprint check in the selected KOTOR II folder.

This recognizes the observed local 1.8.6 footprint, not a complete mod inventory.
Workshop-only and other language/version footprints need separate qualification.
"""
from installer.common_v1 import Refused, contained, digest

URL = 'https://deadlystream.com/files/file/578-tsl-restored-content-mod/'
MARKERS = [
    {'path': 'Override/tslrcm16_heal.ncs', 'bytes': 145,
     'sha256': '37df5fba57ebb3693e9dec0d83cd9c6ae8fa4f1c475ed631269a2472b2c0545d'},
    {'path': 'Override/tslrcm18_heal.ncs', 'bytes': 160,
     'sha256': 'f0e21798f842a80023aa9da3ed70e4a170ce86f95c1348e52209658f2b9494ae'},
]


def require_installation(game):
    try:
        readme = contained(game, 'readme.rtf')
        if not readme.is_file() or readme.stat().st_size > 256 * 1024:
            raise Refused('Missing/oversized readme.rtf')
        text = readme.read_bytes().lower()
        if b'the sith lords restored content mod' not in text or b'tslrcm' not in text:
            raise Refused('readme.rtf does not identify TSLRCM')
        for row in MARKERS:
            p = contained(game, row['path'])
            if not p.is_file() or p.stat().st_size != row['bytes'] or digest(p) != row['sha256']:
                raise Refused('Missing or unsupported TSLRCM script: ' + row['path'])
    except (OSError, Refused) as e:
        raise Refused('Kotor Academy requires TSLRCM installed in the selected KOTOR II folder. '
                      'Install TSLRCM yourself, then select that folder again. '
                      + URL + ' (Supported local footprint not found: ' + str(e) + ')') from e
    return {'status': 'TSLRCM_FOOTPRINT_PRESENT', 'bundled': False,
            'detection': 'readme.rtf title plus two exact script hashes',
            'markers': MARKERS, 'complete_mod_verification': False}


def reject_payload(row):
    name = row['target'].casefold()
    if (row['sha256'] in {r['sha256'] for r in MARKERS} or
            name in {'game/' + r['path'].casefold() for r in MARKERS} or
            row.get('origin') == 'tslrcm' or row.get('classification') == 'tslrcm_excluded' or
            name in ('game/readme.rtf', 'game/unins000.dat', 'game/unins000.exe')):
        raise Refused('TSLRCM files/installer artifacts are never bundled: ' + row['target'])
