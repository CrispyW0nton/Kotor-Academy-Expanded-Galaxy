"""Delayed 64-bit-Python -> 32-bit-game injection, adapted from coordinator source. No capture/input."""
import ctypes
from ctypes import wintypes as W
from pathlib import Path
import struct
import os
u=ctypes.WinDLL('user32',use_last_error=True)
k=ctypes.WinDLL('kernel32',use_last_error=True)
ps=ctypes.WinDLL('psapi',use_last_error=True)

def main_window(pid):
    found = []

    @ctypes.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
    def cb(h, _):
        p = W.DWORD()
        u.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u.IsWindowVisible(h):
            r = W.RECT()
            u.GetClientRect(h, ctypes.byref(r))
            if r.right >= 320 and r.bottom >= 200:
                found.append(h)
        return True
    u.EnumWindows(cb, 0)
    return found[0] if found else None

def export_rva(dll, name):
    """RVA of an exported function in a 32-bit PE file on disk."""
    d = Path(dll).read_bytes()
    pe = struct.unpack_from('<I', d, 0x3C)[0]
    nsec, optsize = struct.unpack_from('<H', d, pe + 6)[0], struct.unpack_from('<H', d, pe + 20)[0]
    opt = pe + 24
    if struct.unpack_from('<H', d, opt)[0] != 0x10B:
        raise ValueError('not a 32-bit PE: ' + str(dll))
    exp_rva = struct.unpack_from('<I', d, opt + 96)[0]
    secs = [struct.unpack_from('<IIII', d, opt + optsize + i * 40 + 8) for i in range(nsec)]  # vsize, va, rawsize, rawptr

    def off(rva):
        for vsize, va, rawsize, rawptr in secs:
            if va <= rva < va + max(vsize, rawsize):
                return rva - va + rawptr
        raise ValueError('rva outside sections')
    exp_size = struct.unpack_from('<I', d, opt + 100)[0]
    e = off(exp_rva)
    nnames = struct.unpack_from('<I', d, e + 24)[0]
    funcs, names, ords = (off(x) for x in struct.unpack_from('<III', d, e + 28))
    want = name.encode()
    for i in range(nnames):
        s = off(struct.unpack_from('<I', d, names + 4 * i)[0])
        if d[s:d.index(b'\0', s)] == want:
            rva = struct.unpack_from('<I', d, funcs + 4 * struct.unpack_from('<H', d, ords + 2 * i)[0])[0]
            if exp_rva <= rva < exp_rva + exp_size:
                raise ValueError('Forwarded export refused; coordinator must qualify the target')
            return rva
    raise ValueError('export not found: ' + name)


def module_base32(handle, wanted):
    arr = (ctypes.c_void_p * 1024)()
    need = W.DWORD()
    ps.EnumProcessModulesEx.argtypes = [W.HANDLE, ctypes.c_void_p, W.DWORD, ctypes.POINTER(W.DWORD), W.DWORD]
    if not ps.EnumProcessModulesEx(handle, arr, ctypes.sizeof(arr), ctypes.byref(need), 1):  # LIST_MODULES_32BIT
        raise OSError('EnumProcessModulesEx failed %d' % ctypes.get_last_error())
    ps.GetModuleBaseNameW.argtypes = [W.HANDLE, ctypes.c_void_p, W.LPWSTR, W.DWORD]
    buf = ctypes.create_unicode_buffer(260)
    for i in range(min(1024, need.value // ctypes.sizeof(ctypes.c_void_p))):
        if ps.GetModuleBaseNameW(handle, ctypes.c_void_p(arr[i]), buf, 260) and buf.value.lower() == wanted:
            return arr[i]
    raise OSError(wanted + ' not loaded in the game process')


def inject(handle, dll_path):
    """LoadLibraryW(dll_path) on a remote thread of our own 32-bit game process. Returns the 32-bit module handle (0 = failed)."""
    path = str(dll_path).replace('/', '\\').encode('utf-16-le') + b'\0\0'
    target = module_base32(handle, 'kernel32.dll') + export_rva(Path(os.environ['SystemRoot']) / 'SysWOW64/kernel32.dll', 'LoadLibraryW')
    k.VirtualAllocEx.restype = ctypes.c_void_p
    k.VirtualAllocEx.argtypes = [W.HANDLE, ctypes.c_void_p, ctypes.c_size_t, W.DWORD, W.DWORD]
    k.WriteProcessMemory.argtypes = [W.HANDLE, ctypes.c_void_p, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_void_p]
    k.CreateRemoteThread.restype = W.HANDLE
    k.CreateRemoteThread.argtypes = [W.HANDLE, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_void_p, W.DWORD, ctypes.c_void_p]
    k.WaitForSingleObject.argtypes = [W.HANDLE, W.DWORD]
    k.GetExitCodeThread.argtypes = [W.HANDLE, ctypes.POINTER(W.DWORD)]
    k.CloseHandle.argtypes = [W.HANDLE]
    mem = k.VirtualAllocEx(handle, None, len(path), 0x3000, 0x04)
    if not mem or not k.WriteProcessMemory(handle, ctypes.c_void_p(mem), path, len(path), None):
        raise OSError('could not write the DLL path into the game process (%d)' % ctypes.get_last_error())
    th = k.CreateRemoteThread(handle, None, 0, ctypes.c_void_p(target), ctypes.c_void_p(mem), 0, None)
    if not th:
        raise OSError('CreateRemoteThread failed %d' % ctypes.get_last_error())
    try:
        if k.WaitForSingleObject(th, 30000) != 0:
            raise TimeoutError('LoadLibraryW thread did not complete; no retry')
        code = W.DWORD()
        if not k.GetExitCodeThread(th, ctypes.byref(code)):
            raise OSError('GetExitCodeThread failed')
        k.VirtualFreeEx.argtypes = [W.HANDLE, ctypes.c_void_p, ctypes.c_size_t, W.DWORD]
        if not k.VirtualFreeEx(handle, ctypes.c_void_p(mem), 0, 0x8000):
            raise OSError('VirtualFreeEx failed')
        return code.value
    finally:
        k.CloseHandle(th)

# Explicit HWND signatures preserve handles on 64-bit Python.
u.GetWindowThreadProcessId.argtypes=[W.HWND,ctypes.POINTER(W.DWORD)]
u.GetClientRect.argtypes=[W.HWND,ctypes.POINTER(W.RECT)]
u.IsWindowVisible.argtypes=[W.HWND]
