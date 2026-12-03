"""Installed launch API; director keeper is deliberately independent."""
from pathlib import Path
from installer.common_v1 import Refused, read_json
from installer.launch_service_v1 import (admission, seed, verify_files, repair_check, _admission, MAX_CRITICAL_FILES, MAX_CRITICAL_BYTES)


def director_quick(receipt):
    path = Path(receipt)
    if not path.is_file():
        raise Refused('No keeper-issued unchanged-candidate receipt. Run the director full stage/verify workflow first.')
    read_json(path)
    raise Refused('The current keeper has no shared quick-session admission/lease protocol. A copied receipt cannot bypass keeper guards; integration remains required in the owning playtest lane.')
