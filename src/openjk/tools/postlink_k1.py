"""KOTOR I side only: after linking, two model paths in the KOTOR I jagamex86_64.dll are changed from the "reborn" player model to the
"ajunta" player model (same length, 12 bytes in total). This is the only difference between the link output and the shipped file.
    python tools/postlink_k1.py jagame/out/k1/jagamex86_64.dll"""
import hashlib, sys
from pathlib import Path
p = Path(sys.argv[1]); b = bytearray(p.read_bytes())
for old in (b"models/players/reborn/model.glm\x00", b"models/players/reborn/model_kjfd_spirit.skin\x00"):
    i = b.find(old); assert i >= 0 and b.find(old, i + 1) < 0, old
    new = old.replace(b"reborn", b"ajunta"); b[i:i + len(old)] = new
p.write_bytes(bytes(b)); print(p, hashlib.sha256(b).hexdigest())
