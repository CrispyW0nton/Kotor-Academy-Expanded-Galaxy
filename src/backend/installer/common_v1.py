"""Shared hashes, contained paths and durable receipt I/O. No network access."""
import hashlib
import json
import os
from pathlib import Path
import re
import uuid


class Refused(RuntimeError):
    """An actionable refusal, reported without automatic repair or deletion."""


def digest(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for block in iter(lambda: stream.read(4 * 1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def object_digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True, separators=(',', ':'),
                                     ensure_ascii=True).encode('utf-8')).hexdigest()


def hash_value(value):
    if not isinstance(value, str) or not re.fullmatch('[0-9a-f]{64}', value):
        raise Refused('Malformed SHA256')
    return value


def no_links(path, *, writable=False):
    path = Path(path).absolute()
    if str(path).startswith('\\\\'):
        raise Refused('UNC/network paths are unsupported for this tester profile')
    for parent in (path, *path.parents):
        if os.path.lexists(parent):
            st = parent.lstat()
            if parent.is_symlink() or getattr(st, 'st_file_attributes', 0) & 0x400:
                raise Refused('Linked/reparse path is unsupported: ' + str(parent))
    if writable and path.is_file() and path.stat().st_nlink != 1:
        raise Refused('A destination has multiple hard links: ' + str(path))
    return path


def relative(value):
    reserved = {'CON', 'PRN', 'AUX', 'NUL', 'CONIN$', 'CONOUT$',
                *(f'COM{i}' for i in '123456789¹²³'), *(f'LPT{i}' for i in '123456789¹²³')}
    if not isinstance(value, str) or not value or len(value) > 220:
        raise Refused('Invalid relative path')
    parts = value.split('/')
    if any(not p or p in ('.', '..') or p.endswith((' ', '.')) or
           any(ord(c) < 32 or c in '\\:<>"|?*' for c in p) or
           p.split('.')[0].upper() in reserved for p in parts):
        raise Refused('Unsafe relative path: ' + value)
    return parts


def contained(root, value, *, writable=False):
    root = no_links(root).resolve()
    path = no_links(root.joinpath(*relative(value)), writable=writable)
    if not path.is_relative_to(root):
        raise Refused('Path escapes its root')
    if path.exists() and not path.is_file():
        raise Refused('Expected an ordinary file: ' + value)
    return path


def target(root, value):
    parts = relative(value)
    if len(parts) == 2 and parts[0] in ('DESKTOP', 'STARTMENU'):
        from installer.shortcuts_v1 import destination
        return destination(value)
    if len(parts) < 2 or parts[0] not in ('GAME', 'RUNTIME'):
        raise Refused('Target must use GAME/ or RUNTIME/')
    lower = [p.casefold() for p in parts]
    if parts[0] == 'GAME' and (lower[1] in ('saves', 'cloudsaves', '.kja', 'swkotor2.exe') or
                               lower[1].startswith('steam_')):
        raise Refused('Protected retail/user/control target: ' + value)
    base = Path(root) if parts[0] == 'GAME' else Path(root) / '.kja/runtime'
    return contained(base, '/'.join(parts[1:]), writable=True)


def state(path):
    path = no_links(path)
    if not path.exists():
        return 'absent'
    if not path.is_file():
        raise Refused('Expected an ordinary file: ' + str(path))
    return digest(path)


def read_json(path, limit=32 * 1024 * 1024):
    path = no_links(path)
    if path.stat().st_size > limit:
        raise Refused('JSON exceeds size budget')
    def pairs(items):
        result = {}
        for key, value in items:
            if key in result:
                raise Refused('Duplicate JSON key: ' + key)
            result[key] = value
        return result
    try:
        return json.loads(path.read_text(encoding='utf-8-sig'), object_pairs_hook=pairs)
    except (ValueError, UnicodeError) as e:
        raise Refused('Malformed JSON: ' + path.name) from e


def write_json(path, value, *, replace=False):
    path = no_links(path, writable=True)
    data = (json.dumps(value, sort_keys=True, indent=2, ensure_ascii=True) + '\n').encode('utf-8')
    temp = path.with_name(path.name + '.' + uuid.uuid4().hex + '.tmp') if replace else path
    with temp.open('xb') as stream:
        stream.write(data)
        stream.flush()
        os.fsync(stream.fileno())
    if replace:
        durable_replace(temp, path)


def durable_replace(source, destination):
    # WRITE_THROUGH requests that Windows flush the move before returning. Power-loss
    # behavior of the filesystem, controller and AV still requires native acceptance.
    if os.name == 'nt':
        import ctypes
        move = ctypes.WinDLL('kernel32', use_last_error=True).MoveFileExW
        move.argtypes = [ctypes.c_wchar_p, ctypes.c_wchar_p, ctypes.c_uint32]
        move.restype = ctypes.c_int
        if not move(str(source), str(destination), 0x1 | 0x8):
            raise ctypes.WinError(ctypes.get_last_error())
    else:
        os.replace(source, destination)
