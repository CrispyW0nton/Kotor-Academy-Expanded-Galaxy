"""Tell the game which verified space-mission program this session may use (patches/kja_space_runtime_v001).

The record carries this session's nonce, the component identity the game was built for, and the hashes of the three
files the game pins. It is written only when the installed files have exactly those hashes; otherwise the game finds no
record for its session and plays the classic scene. Both campaigns share the one program under KOTOR II."""
import re
from pathlib import Path

from installer import launch_switch_io_v001 as sidecar
from installer.common_v1 import Refused, digest, no_links
from installer.portable_profile_v001 import require, under

LEAF = "kja_space_runtime_v001"
ROOT = ".kja/runtime/space"
FILES = ("kja_dxun_flight.exe", "content/dxun/manifest.json", "content/dxun/LOCAL_INPUTS_v001.json")
PIN = re.compile(r"[0-9a-f]{64}")
PRIOR = re.compile(rb"SPACEINST1 [0-9a-f]{32}(?: [0-9a-f]{64}){4}\r?\n[^\r\n\0]+\r?\n")
ERRORS = (OSError, Refused, RuntimeError, ValueError, KeyError, TypeError)


def record(owner, nonce, pins):
    require(re.fullmatch(r"[0-9a-f]{32}", nonce) and PIN.fullmatch(pins["component"]), "The space component identity is malformed.")
    root = under(owner, ROOT, directory=True)
    found = []
    for leaf in FILES:
        require(digest(under(owner, ROOT + "/" + leaf)) == pins["files"][leaf], "A space mission file differs: " + leaf)
        found.append(pins["files"][leaf])
    text = str(root)
    require(len(text) <= 1024 and not any(c in text for c in "\r\n\0"), "The space mission folder cannot be used.")
    return f"SPACEINST1 {nonce} {pins['component']} {' '.join(found)}\n{text}\n".encode("utf-8")


def publish(owner, game, nonce, pins, say):
    """True when the record for this session is in place."""
    if not pins:
        return False
    try:
        data = record(owner, nonce, pins)
        path = no_links(Path(game) / "patches") / LEAF
        with sidecar.old.pinned_directory(path.parent) as kernel:
            prior = sidecar._read_open(kernel, path, 4096)
            if prior:
                handle, raw = prior
                try:
                    require(PRIOR.fullmatch(raw), "Unknown space record; preserved.")
                    sidecar.old.dispose(kernel, handle)
                finally:
                    kernel.CloseHandle(handle)
            sidecar._new(kernel, path, data)
        say("Space missions: ready")
        return True
    except ERRORS as error:
        say("Space missions: not available (" + " ".join(str(error).split())[:160] + ")")
        return False
