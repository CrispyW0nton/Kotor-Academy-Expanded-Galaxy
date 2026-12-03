"""Batched Windows file identity enumeration; no USN privileges or volume writes.

FILE_ID_EXTD_DIR_INFO / FileIdExtdDirectory{Restart}Info are declared in the
installed Windows SDK 10.0.26100.0 um/winbase.h and minwinbase.h. File IDs are
128-bit, as in Python 3.12+ Windows stat. A filesystem/API failure falls back to
individual stat calls, never to a guessed unchanged verdict.
"""
import ctypes as C
from ctypes import wintypes as W
from pathlib import Path
import struct
import stat

from installer.common_v1 import Refused, no_links

EPOCH = 116444736000000000


def directory_identities(paths):
    k = C.WinDLL('kernel32', use_last_error=True)
    create = k.CreateFileW
    create.argtypes = [W.LPCWSTR,W.DWORD,W.DWORD,C.c_void_p,W.DWORD,W.DWORD,W.HANDLE]
    create.restype = W.HANDLE
    query = k.GetFileInformationByHandleEx
    query.argtypes = [W.HANDLE,C.c_int,C.c_void_p,W.DWORD]
    query.restype = W.BOOL
    close = k.CloseHandle
    close.argtypes = [W.HANDLE]
    grouped = {}
    for p in paths:
        grouped.setdefault(p.parent,[]).append(p)
    result = {}
    checked = set()
    for parent, requested in grouped.items():
        # The same root/ancestors serve thousands of files. Recheck each exact
        # ancestor once in THIS scan, using one lstat rather than lexists+lstat+
        # islink. This keeps all the no_links UNC/reparse rules for read inputs.
        if str(parent).startswith('\\\\'):
            raise Refused('UNC/network verification roots are unsupported')
        for ancestor in (parent,*parent.parents):
            if ancestor in checked:
                continue
            try:
                st = ancestor.lstat()
            except FileNotFoundError:
                continue
            if stat.S_ISLNK(st.st_mode) or getattr(st,'st_file_attributes',0) & 0x400:
                raise Refused('Linked/reparse verification ancestor')
            checked.add(ancestor)
        try:
            volume = parent.stat().st_dev
        except FileNotFoundError:
            result.update({p:None for p in requested})
            continue
        handle = create(str(parent),0x81,7,None,3,0x02000000 | 0x00200000,None)
        if handle == W.HANDLE(-1).value:
            raise C.WinError(C.get_last_error())
        found = {}
        try:
            # Confirm the opened directory itself is not a reparse point.
            tag = (W.DWORD * 2)()
            if not query(handle,9,C.byref(tag),C.sizeof(tag)):
                raise C.WinError(C.get_last_error())
            if tag[0] & 0x400:
                raise Refused('Reparse directory is not a verification input')
            buffer = C.create_string_buffer(65536)
            info_class = 20  # FileIdExtdDirectoryRestartInfo; subsequent queries use 19
            while True:
                if not query(handle,info_class,buffer,C.sizeof(buffer)):
                    error = C.get_last_error()
                    if error == 18:  # ERROR_NO_MORE_FILES
                        break
                    raise C.WinError(error)
                info_class = 19
                raw = buffer.raw
                offset = 0
                while True:
                    if offset + 88 > len(raw):
                        raise Refused('Malformed native directory identity record')
                    (nxt,_index,_created,_access,wrote,_change,size,_alloc,attrs,namebytes,
                     _ea,_tag,fileid) = struct.unpack_from('<IIqqqqqqIIII16s',raw,offset)
                    if namebytes % 2 or offset+88+namebytes > len(raw):
                        raise Refused('Malformed native filename length')
                    name = raw[offset+88:offset+88+namebytes].decode('utf-16-le').casefold()
                    if name not in ('.','..'):
                        if name in found:
                            raise Refused('Ambiguous case-colliding native directory')
                        found[name] = (None if attrs & (0x10 | 0x400) else
                                       [size,(wrote-EPOCH)*100,int.from_bytes(fileid,'little'),volume])
                    if nxt == 0:
                        break
                    if nxt < 88 or nxt % 8:
                        raise Refused('Malformed native directory record stride')
                    offset += nxt
        finally:
            close(handle)
        result.update({p:found.get(p.name.casefold()) for p in requested})
    return result
