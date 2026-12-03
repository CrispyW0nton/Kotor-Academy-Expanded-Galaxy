"""Exact beta admission; the director decision is not rights-holder permission."""
from functools import lru_cache
from pathlib import Path

from installer.common_v1 import Refused, read_json

DISPOSITION = 'SWTOR_GATED_DIRECTOR'
DECISION = 'director-swtor-beta-2026-11-16'


@lru_cache(maxsize=1)
def register():
    return read_json(Path(__file__).parent / 'data/swtor_content_v001.json')


def validate_row(row, spec):
    """Return whether this is gated content; fail closed on altered entries."""
    entries = register()['files']
    by_target = {r['target'].casefold(): r for r in entries}
    known = by_target.get(row['target'].casefold())
    if not (known or row.get('disposition') == DISPOSITION or
            row.get('origin') == 'swtor_derived' or
            row.get('classification') == 'third_party_swtor_gated' or
            row['sha256'] in {r['sha256'] for r in entries}):
        return False
    if not known or any(row.get(k) != known[k] for k in ('target', 'sha256', 'bytes')):
        raise Refused('SWTOR derivative is outside the exact beta hash/size/target register: ' + row['target'])
    if (row.get('disposition') != DISPOSITION or row.get('origin') != 'swtor_derived' or
            row.get('classification') != 'third_party_swtor_gated' or
            row.get('director_decision') != DECISION or spec.get('director_decision') != DECISION or
            spec.get('requirements', {}).get('swtor_installed') is not True):
        raise Refused('SWTOR derivative requires the explicit director decision and SWTOR install gate')
    return True
