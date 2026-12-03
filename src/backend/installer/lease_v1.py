"""One native mutex for installer, verification, recovery and session lifetime."""
import contextlib
import os
import tempfile
from pathlib import Path

from installer.common_v1 import Refused, no_links, object_digest


@contextlib.contextmanager
def lease(root, *, recovery=False):
    identity = object_digest(str(no_links(root).resolve()).casefold())
    if os.name == 'nt':
        import ctypes
        from ctypes import wintypes as w
        k = ctypes.WinDLL('kernel32', use_last_error=True)
        k.CreateMutexW.argtypes = [w.LPVOID, w.BOOL, w.LPCWSTR]
        k.CreateMutexW.restype = w.HANDLE
        k.WaitForSingleObject.argtypes = [w.HANDLE, w.DWORD]
        k.WaitForSingleObject.restype = w.DWORD
        k.ReleaseMutex.argtypes = [w.HANDLE]
        k.CloseHandle.argtypes = [w.HANDLE]
        # Global namespace coordinates different Windows sessions for this install.
        handle = k.CreateMutexW(None, False, 'Global\\KotorAcademy-' + identity)
        if not handle:
            raise Refused('Cannot acquire the installation mutex: ' + str(ctypes.WinError(ctypes.get_last_error())))
        acquired = False
        try:
            result = k.WaitForSingleObject(handle, 0)
            acquired = result in (0, 0x80)
            if not acquired:
                raise Refused('Kotor Academy is in use by another setup/launcher/session')
            if result == 0x80 and not recovery:
                raise Refused('A prior operation abandoned its mutex; run Recover explicitly')
            yield
        finally:
            if acquired:
                k.ReleaseMutex(handle)
            k.CloseHandle(handle)
    else:
        import fcntl
        # Test portability only; the shipping profile is Windows.
        path = Path(tempfile.gettempdir()) / ('kja-' + identity + '.lease')
        with path.open('a+b') as stream:
            try:
                fcntl.flock(stream, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError as e:
                raise Refused('Installation is in use') from e
            try:
                yield
            finally:
                fcntl.flock(stream, fcntl.LOCK_UN)
