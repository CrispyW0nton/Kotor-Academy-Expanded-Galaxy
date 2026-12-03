"""Launch authority for direct-installed builds. File pins come from the installed data file."""
import json
import sys
from pathlib import Path

BUILD = {'authority_sha256': '072e3de8faa977ba9ba048617f3d21faea850dc1a600d1500b4a00e8c025eb07',
 'candidate': 'unpinned',
 'delayed_attach': {'k1': True, 'k2': True},
 'host_files': {'k1': {}, 'k2': {}},
 'k2': 'game',
 'launcher': 'game/.kja/runtime/launcher',
 'modules': {'k1': None, 'k2': None},
 'runtime': {'k1': {'compiler': 'ja_k1/bin/kja_keys_INPUT01.exe',
                    'engine': 'ja_k1/bin/openjk_sp.x86_64.exe',
                    'extra': [],
                    'map': 'kja_idle'},
             'k2': {'compiler': 'ja_dist/kja_keys_INPUT01.exe',
                    'engine': 'ja_dist/openjk_sp.x86_64.exe',
                    'extra': [],
                    'map': 'kja_idle'}},
 'trust_sha256': 'fc239d1b38457c80aa1bf4602ccbc07378db4b2c96eac63e5428ceb1d44e1a65'}

PINS = "installer/data/direct_pins_v001.json"


def _load():
    base = getattr(sys, "_MEIPASS", None)
    if not base:
        return
    path = Path(base) / PINS
    if not path.is_file() or path.stat().st_size > 4 * 1024 * 1024:
        return
    data = json.loads(path.read_text(encoding="utf-8"))
    if data.get("schema") != "kja.direct.pins.v1":
        return
    for host in ("k1", "k2"):
        BUILD["host_files"][host] = dict(data["host_files"][host])
        BUILD["modules"][host] = data.get("modules", {}).get(host)
        BUILD["runtime"][host]["extra"] = list(data.get("peer_extra", {}).get(host, []))
    BUILD["candidate"] = data.get("candidate", "unpinned")
    BUILD["space"] = data.get("space")


_load()
