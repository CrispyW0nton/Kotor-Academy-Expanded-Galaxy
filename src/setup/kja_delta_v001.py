"""Kotor Academy binary delta (v0.2.2). make(base, target) -> delta; apply(base, delta) -> target (SHA-256 checked).
A delta holds only the target's bytes that are not found in the base, plus copy instructions into the base, so a file built
from another author's file the player downloaded ships as our changes only. Pure Python, deterministic, no extra licences.
Format: b'KJD1' + sha256(base) + sha256(target) + zlib(varint(target size) + ops); ops: b'C' varint(offset) varint(length)
(copy from base) or b'L' varint(length) bytes (literal)."""
import hashlib, zlib

MAGIC, B, STEP = b'KJD1', 32, 4096


def _v(n):
    out = bytearray()
    while True:
        b, n = n & 0x7f, n >> 7
        if n: out.append(b | 0x80)
        else:
            out.append(b); return bytes(out)


def _rv(b, i):
    n = s = 0
    while True:
        c = b[i]; i += 1; n |= (c & 0x7f) << s; s += 7
        if c < 0x80: return n, i


def _ext(base, p, target, j):
    nb, nt, n = len(base), len(target), 0
    while p + n + STEP <= nb and j + n + STEP <= nt and base[p + n:p + n + STEP] == target[j + n:j + n + STEP]: n += STEP
    while p + n < nb and j + n < nt and base[p + n] == target[j + n]: n += 1
    return n


def make(base, target):
    idx = {}
    for p in range(0, len(base) - B + 1, B): idx.setdefault(base[p:p + B], p)
    ops, lit, j, n = bytearray(), bytearray(), 0, len(target)
    while j < n:
        p = idx.get(target[j:j + B]) if j + B <= n else None
        if p is None:
            lit.append(target[j]); j += 1; continue
        back = 0
        while back < len(lit) and p - back > 0 and base[p - back - 1] == lit[-1 - back]: back += 1
        if back: del lit[len(lit) - back:]; p -= back; j -= back
        length = _ext(base, p, target, j)
        if lit: ops += b'L' + _v(len(lit)) + lit; lit.clear()
        ops += b'C' + _v(p) + _v(length); j += length
    if lit: ops += b'L' + _v(len(lit)) + lit
    return MAGIC + hashlib.sha256(base).digest() + hashlib.sha256(target).digest() + zlib.compress(_v(n) + bytes(ops), 9)


def apply(base, delta):
    if delta[:4] != MAGIC: raise ValueError('not a Kotor Academy delta')
    if hashlib.sha256(base).digest() != delta[4:36]: raise ValueError('delta base differs')
    body = zlib.decompress(delta[68:]); size, i = _rv(body, 0); out = bytearray()
    while i < len(body):
        op = body[i]; i += 1
        if op == 0x43:
            p, i = _rv(body, i); length, i = _rv(body, i); out += base[p:p + length]
        else:
            length, i = _rv(body, i); out += body[i:i + length]; i += length
    if len(out) != size or hashlib.sha256(out).digest() != delta[36:68]: raise ValueError('delta result differs')
    return bytes(out)


def literal_bytes(delta):
    """How many target bytes the delta carries itself (not copied from the base)."""
    body = zlib.decompress(delta[68:]); _, i = _rv(body, 0); lit = 0
    while i < len(body):
        op = body[i]; i += 1
        if op == 0x43:
            _, i = _rv(body, i); _, i = _rv(body, i)
        else:
            length, i = _rv(body, i); lit += length; i += length
    return lit
