"""Windows adapters. Native operations are exercised only with fixture children.

No game memory writes, injection, simulated input, registry or shell changes.
"""
import contextlib
import ctypes as C
from ctypes import wintypes as W
import os
from pathlib import Path
import subprocess
import time

from installer.common_v1 import Refused

MAPPING = r'Local\KotorJABridge.v1'
if os.name == 'nt':
    K = C.WinDLL('kernel32', use_last_error=True)


def api(name, args, restype=W.BOOL):
    f = getattr(K, name)
    f.argtypes, f.restype = args, restype
    return f


def ok(value):
    if not value:
        raise C.WinError(C.get_last_error())
    return value


class Startup(C.Structure):
    _fields_ = [('cb', W.DWORD), ('reserved', W.LPWSTR), ('desktop', W.LPWSTR),
                ('title', W.LPWSTR), ('x', W.DWORD), ('y', W.DWORD),
                ('cx', W.DWORD), ('cy', W.DWORD), ('charsx', W.DWORD),
                ('charsy', W.DWORD), ('fill', W.DWORD), ('flags', W.DWORD),
                ('show', W.WORD), ('reserved2size', W.WORD), ('reserved2', C.c_void_p),
                ('stdin', W.HANDLE), ('stdout', W.HANDLE), ('stderr', W.HANDLE)]


class ProcessInfo(C.Structure):
    _fields_ = [('process', W.HANDLE), ('thread', W.HANDLE), ('pid', W.DWORD), ('tid', W.DWORD)]


class BasicLimits(C.Structure):
    _fields_ = [('perprocess', C.c_int64), ('perjob', C.c_int64), ('flags', W.DWORD),
                ('minws', C.c_size_t), ('maxws', C.c_size_t), ('active', W.DWORD),
                ('affinity', C.c_size_t), ('priority', W.DWORD), ('scheduling', W.DWORD)]


class ExtendedLimits(C.Structure):
    _fields_ = [('basic', BasicLimits), ('io', C.c_uint64 * 6),
                ('processmem', C.c_size_t), ('jobmem', C.c_size_t),
                ('peakprocess', C.c_size_t), ('peakjob', C.c_size_t)]


class Child:
    def __init__(self, handle, pid):
        self.handle, self.pid = handle, pid

    def poll(self):
        if api('WaitForSingleObject', [W.HANDLE, W.DWORD], W.DWORD)(self.handle, 0) == 258:
            return None
        code = W.DWORD()
        ok(api('GetExitCodeProcess', [W.HANDLE, C.POINTER(W.DWORD)])(self.handle, C.byref(code)))
        return code.value

    def close(self):
        if self.handle:
            api('CloseHandle', [W.HANDLE])(self.handle)
            self.handle = None


class Job:
    def __init__(self):
        if os.name != 'nt':
            raise Refused('The installed launcher requires Windows job objects')
        self.handle = ok(api('CreateJobObjectW', [C.c_void_p, W.LPCWSTR], W.HANDLE)(None, None))
        self.children = []
        info = ExtendedLimits()
        info.basic.flags = 0x2000  # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; NO breakaway
        try:
            ok(api('SetInformationJobObject', [W.HANDLE, C.c_int, C.c_void_p, W.DWORD])(
                self.handle, 9, C.byref(info), C.sizeof(info)))
        except BaseException:
            self.close()
            raise

    def spawn(self, args, cwd, *, hidden=True):
        si, pi = Startup(), ProcessInfo()
        si.cb, si.flags, si.show = C.sizeof(si), 1, 0 if hidden else 4
        cmd = C.create_unicode_buffer(subprocess.list2cmdline([str(x) for x in args]))
        create = api('CreateProcessW', [W.LPCWSTR, W.LPWSTR, C.c_void_p, C.c_void_p, W.BOOL,
                                       W.DWORD, C.c_void_p, W.LPCWSTR, C.POINTER(Startup),
                                       C.POINTER(ProcessInfo)])
        ok(create(str(args[0]), cmd, None, None, False, 0x4 | (0x08000000 if hidden else 0),
                  None, str(cwd), C.byref(si), C.byref(pi)))
        try:
            # Suspended creation prevents the first-instruction orphan race.
            ok(api('AssignProcessToJobObject', [W.HANDLE, W.HANDLE])(self.handle, pi.process))
            if api('ResumeThread', [W.HANDLE], W.DWORD)(pi.thread) == 0xFFFFFFFF:
                raise C.WinError(C.get_last_error())
            child = Child(pi.process, pi.pid)
            self.children.append(child)
            return child
        except BaseException:
            api('TerminateProcess', [W.HANDLE, W.UINT])(pi.process, 3)
            api('WaitForSingleObject', [W.HANDLE, W.DWORD], W.DWORD)(pi.process, 5000)
            api('CloseHandle', [W.HANDLE])(pi.process)
            raise
        finally:
            api('CloseHandle', [W.HANDLE])(pi.thread)

    def close(self):
        if getattr(self, 'handle', None):
            ok(api('TerminateJobObject', [W.HANDLE, W.UINT])(self.handle, 0))
            api('CloseHandle', [W.HANDLE])(self.handle)
            self.handle = None
            for child in self.children:
                wait = api('WaitForSingleObject', [W.HANDLE, W.DWORD], W.DWORD)(child.handle, 5000)
                if wait != 0:
                    raise Refused('A hidden child has not exited; retain session and do not run writes')
                child.close()


def bridge_name(engine):
    """The installed engine names its own shared block (private builds add a prefix); follow the engine."""
    import re
    try:
        with open(engine, 'rb') as stream:
            data = stream.read()
    except OSError:
        return MAPPING
    pattern = (b'Local' + re.escape(chr(92).encode()) + b'[!-~]{0,48}?KotorJABridge'
               + re.escape(b'.v1') + bytes(1))
    found = re.search(pattern, data)
    return found.group(0)[:-1].decode('ascii') if found else MAPPING


class Heartbeat:
    """Read only the existing 2832-byte ABI. Require two post-spawn advances."""
    def __init__(self, name=MAPPING):
        self.name = name
        n = C.c_int64()
        ok(api('QueryPerformanceFrequency', [C.POINTER(C.c_int64)])(C.byref(n)))
        self.frequency = n.value

    def now(self):
        n = C.c_int64()
        ok(api('QueryPerformanceCounter', [C.POINTER(C.c_int64)])(C.byref(n)))
        return n.value

    def sample(self):
        handle = api('OpenFileMappingW', [W.DWORD, W.BOOL, W.LPCWSTR], W.HANDLE)(4, False, self.name)
        if not handle:
            if C.get_last_error() == 2:
                return None
            raise C.WinError(C.get_last_error())
        address = None
        try:
            address = ok(api('MapViewOfFile', [W.HANDLE, W.DWORD, W.DWORD, W.DWORD, C.c_size_t],
                             C.c_void_p)(handle, 4, 0, 0, 2832))
            head = (C.c_uint32 * 3).from_buffer_copy(C.string_at(address, 12))
            if list(head) != [0x314A414B, 1, 2832]:
                raise Refused('Jedi Academy bridge ABI mismatch; start plain or Repair')
            for _ in range(16):
                seq = C.c_uint32.from_address(address + 64).value
                if seq & 1:
                    continue
                api('FlushProcessWriteBuffers', [], None)()
                raw = C.string_at(address + 64, 24)
                api('FlushProcessWriteBuffers', [], None)()
                if seq == C.c_uint32.from_address(address + 64).value:
                    import struct
                    s, frame, stamp, flags, _ack = struct.unpack('<IIQII', raw)
                    if flags & 1 and 0 <= self.now() - stamp < self.frequency / 4:
                        return dict(seq=s, frame=frame, qpc=stamp)
                    return None
            return None
        finally:
            if address:
                api('UnmapViewOfFile', [C.c_void_p])(address)
            api('CloseHandle', [W.HANDLE])(handle)

    def wait(self, child, since, progress, timeout):
        end, prior = time.monotonic() + timeout, None
        while time.monotonic() < end:
            progress.check()
            if child.poll() is not None:
                raise Refused('Hidden Jedi Academy exited before it was ready. Start plain KOTOR II or Repair.')
            block = self.sample()
            if block and block['qpc'] >= since:
                if prior and block['qpc'] > prior['qpc'] and block['frame'] != prior['frame']:
                    return block
                prior = block
            progress.detail = f'Jedi Academy PID {child.pid}; waiting for two fresh heartbeat frames'
            time.sleep(.05)
        raise Refused('Jedi Academy did not become ready in time. Start plain KOTOR II or Repair.')


@contextlib.contextmanager
def mapping_lease():
    # The actual bridge ABI has a session-global mapping, even with two game roots.
    name = r'Local\KotorAcademy-JAOwner-v1'
    h = ok(api('CreateMutexW', [C.c_void_p, W.BOOL, W.LPCWSTR], W.HANDLE)(None, False, name))
    acquired = False
    try:
        rc = api('WaitForSingleObject', [W.HANDLE, W.DWORD], W.DWORD)(h, 0)
        acquired = rc in (0, 0x80)
        if not acquired:
            raise Refused('Another Kotor Academy session owns Jedi Academy; start plain or close that session')
        yield
    finally:
        if acquired:
            api('ReleaseMutex', [W.HANDLE])(h)
        api('CloseHandle', [W.HANDLE])(h)


class WindowsHost:
    def __init__(self):
        import psutil
        self.psutil = psutil

    def games_closed(self):
        # Preserve the installer's conservative global games-closed policy.
        from installer.profile_v1 import require_games_closed
        require_games_closed()

    def inventory(self, root, since):
        found = []
        expected = {os.path.normcase(str(Path(root) / n)) for n in ('swkotor2.exe', 'BasiliskLauncher.exe')}
        for p in self.psutil.process_iter(['pid', 'name', 'exe', 'create_time']):
            try:
                info = p.info
                if (info['name'] or '').casefold() not in ('swkotor2.exe', 'basilisklauncher.exe'):
                    continue
                if info['exe'] is None:
                    raise Refused('Cannot identify a running KOTOR/loader process; wait for it to close')
                if os.path.normcase(info['exe']) in expected and info['create_time'] >= since - 1:
                    found.append(info)
            except self.psutil.NoSuchProcess:
                continue
            except self.psutil.AccessDenied as e:
                raise Refused('Cannot inspect KOTOR process ownership') from e
        return found

    def loader(self, root, plain=False):
        # Plain skips Basilisk and never starts JA. Existing third-party proxies
        # or mods remain installed; do not promise an unmodified retail game.
        exe = Path(root) / ('swkotor2.exe' if plain else 'BasiliskLauncher.exe')
        return subprocess.Popen([str(exe)], cwd=root, creationflags=0x08000000)

    def job(self):
        return Job()

    def heartbeat(self, engine=None):
        return Heartbeat(bridge_name(engine) if engine else MAPPING)

    def mapping_lease(self):
        return mapping_lease()
