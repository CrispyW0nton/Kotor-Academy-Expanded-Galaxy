"""Windows file metadata and named-stream preservation for backup/restore.

File IDs are recorded as evidence, not promised across an atomic replacement.
No ACL privilege is silently dropped: a failed copy/restore leaves the marker.
"""
import base64
import hashlib
import os
from pathlib import Path
import stat
import struct

from installer.common_v1 import Refused, no_links


def _windows():
    import ctypes as c
    from ctypes import wintypes as w
    return c, w, c.WinDLL('kernel32', use_last_error=True), c.WinDLL('advapi32', use_last_error=True)


def security(path):
    c, w, _, a = _windows()
    a.GetFileSecurityW.argtypes = [w.LPCWSTR, w.DWORD, w.LPVOID, w.DWORD, c.POINTER(w.DWORD)]
    needed = w.DWORD()
    a.GetFileSecurityW(str(path), 7, None, 0, c.byref(needed))
    if not 1 <= needed.value <= 1024 * 1024:
        raise Refused('Cannot read owner/group/DACL for backup')
    buf = c.create_string_buffer(needed.value)
    if not a.GetFileSecurityW(str(path), 7, buf, needed, c.byref(needed)):
        raise c.WinError(c.get_last_error())
    return base64.b64encode(buf.raw).decode('ascii')


def streams(path):
    c, w, k, _ = _windows()
    class Stream(c.Structure):
        _fields_ = [('size', c.c_longlong), ('name', w.WCHAR * 296)]
    k.FindFirstStreamW.argtypes = [w.LPCWSTR, w.DWORD, c.POINTER(Stream), w.DWORD]
    k.FindFirstStreamW.restype = w.HANDLE
    k.FindNextStreamW.argtypes = [w.HANDLE, c.POINTER(Stream)]
    k.FindClose.argtypes = [w.HANDLE]
    entry = Stream()
    handle = k.FindFirstStreamW(str(path), 0, c.byref(entry), 0)
    if handle == w.HANDLE(-1).value:
        if c.get_last_error() == 38:
            return {}
        raise c.WinError(c.get_last_error())
    result = {}
    try:
        while True:
            if entry.name != '::$DATA':
                if len(result) >= 256 or not entry.name.endswith(':$DATA'):
                    raise Refused('Unsupported named stream set')
                h = hashlib.sha256()
                with open(str(path) + entry.name, 'rb') as source:
                    for block in iter(lambda: source.read(1024 * 1024), b''):
                        h.update(block)
                result[entry.name] = {'bytes': entry.size, 'sha256': h.hexdigest()}
            if not k.FindNextStreamW(handle, c.byref(entry)):
                if c.get_last_error() != 38:
                    raise c.WinError(c.get_last_error())
                break
    finally:
        k.FindClose(handle)
    return result


def canonical_security(raw):
    descriptor = bytearray(raw)
    # Windows clears auto-inheritance bookkeeping on a copied file ACL.
    # Compare owner/group/ACE bytes and protection; ignore only leaf-file history.
    control = struct.unpack_from('<H', descriptor, 2)[0]
    struct.pack_into('<H', descriptor, 2, control & ~0x500)
    return bytes(descriptor)


def capture(path):
    path = no_links(path)
    if not path.exists():
        return None
    st = path.stat()
    result = {'mtime_ns': st.st_mtime_ns, 'mode': stat.S_IMODE(st.st_mode)}
    if os.name == 'nt':
        # CPython synthesizes execute bits from the filename extension on Windows.
        # A hash-named object renamed to .exe does not change its NTFS permissions.
        # The actual DACL is compared separately, so retain only real mode bits.
        result['mode'] &= 0o666
        descriptor = canonical_security(base64.b64decode(security(path)))
        result.update(attributes=st.st_file_attributes,
                      birthtime_ns=st.st_birthtime_ns,
                      security=base64.b64encode(descriptor).decode('ascii'), streams=streams(path))
    return result


def preserve(source, destination):
    """Apply metadata that CopyFile/copy2 may not preserve across directories."""
    source, destination = Path(source), Path(destination)
    st = source.stat()
    if os.name != 'nt':
        os.chmod(destination, stat.S_IMODE(st.st_mode))
        os.utime(destination, ns=(st.st_atime_ns, st.st_mtime_ns))
        return
    c, w, k, a = _windows()
    raw = base64.b64decode(security(source))
    descriptor = c.create_string_buffer(raw)
    a.SetFileSecurityW.argtypes = [w.LPCWSTR, w.DWORD, w.LPVOID]
    protected = bool(struct.unpack_from('<H', raw, 2)[0] & 0x1000)
    # CopyFileW often already preserves the complete effective descriptor. Avoid
    # requesting WRITE_OWNER/WRITE_DAC when nothing needs to change. A differing
    # descriptor still requires an exact successful setter and equality check.
    if canonical_security(raw) != canonical_security(base64.b64decode(security(destination))):
        if not a.SetFileSecurityW(str(destination), 7 | (0x80000000 if protected else 0x20000000), descriptor):
            raise c.WinError(c.get_last_error())
    k.CreateFileW.argtypes = [w.LPCWSTR, w.DWORD, w.DWORD, w.LPVOID, w.DWORD, w.DWORD, w.HANDLE]
    k.CreateFileW.restype = w.HANDLE
    k.SetFileTime.argtypes = [w.HANDLE, c.POINTER(w.FILETIME), c.POINTER(w.FILETIME), c.POINTER(w.FILETIME)]
    k.CloseHandle.argtypes = [w.HANDLE]
    k.SetFileAttributesW.argtypes = [w.LPCWSTR, w.DWORD]
    handle = k.CreateFileW(str(destination), 0x100, 7, None, 3, 0, None)
    if handle == w.HANDLE(-1).value:
        raise c.WinError(c.get_last_error())
    def ft(ns):
        value = ns // 100 + 116444736000000000
        return w.FILETIME(value & 0xffffffff, value >> 32)
    birth, access, modified = ft(st.st_birthtime_ns), ft(st.st_atime_ns), ft(st.st_mtime_ns)
    try:
        if not k.SetFileTime(handle, c.byref(birth), c.byref(access), c.byref(modified)):
            raise c.WinError(c.get_last_error())
    finally:
        k.CloseHandle(handle)
    if not k.SetFileAttributesW(str(destination), st.st_file_attributes):
        raise c.WinError(c.get_last_error())
