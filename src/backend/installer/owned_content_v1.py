"""Exact shipped derivative admission under the November 16 director ruling."""
from functools import lru_cache
from pathlib import Path

from installer.common_v1 import Refused, read_json

DISPOSITION = 'PLAYER_OWNED_DERIVATIVE_DIRECTOR'
DECISION = 'director-player-owned-beta-2026-11-16'


@lru_cache(maxsize=1)
def register():
    return read_json(Path(__file__).parent / 'data/owned_content_v001.json')


def validate_row(row, spec):
    entries = register()['files']
    known = {r['target'].casefold(): r for r in entries}.get(row['target'].casefold())
    if not (known or row.get('disposition') == DISPOSITION or
            row.get('classification') == 'player_owned_derivative_shipped' or
            row['sha256'] in {r['sha256'] for r in entries}):
        return False
    if not known or any(row.get(k) != known[k] for k in ('target', 'sha256', 'bytes')):
        raise Refused('Player-owned derivative is outside the exact beta hash/size/target register: ' + row['target'])
    if (row.get('disposition') != DISPOSITION or
            row.get('classification') != 'player_owned_derivative_shipped' or
            row.get('director_decision') != DECISION or spec.get('owned_content_decision') != DECISION or
            any(spec.get('requirements', {}).get(k) is not True for k in ('kotor2_owned', 'jka_owned', 'tslrcm_installed'))):
        raise Refused('Player-owned derivatives require the director decision and owned-game/TSLRCM requirements')
    return True
