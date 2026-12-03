"""Thin Windows adapters. Loaded only for coordinator-run --apply; offline fixtures use policy separately."""
from __future__ import annotations
import contextlib
import ctypes as C
from ctypes import wintypes as W
from datetime import datetime, timezone
import os
from pathlib import Path
import re
import time
from installer.common_v1 import Refused, no_links

REQUEST = 'kja_campaign_switch_v001.request'
SIDECAR = 'kja_campaign_session_v003.ini'

def api():
    k = C.WinDLL('kernel32', use_last_error=True)
    declarations = {
        'CreateFileW': (W.HANDLE, [W.LPCWSTR,W.DWORD,W.DWORD,C.c_void_p,W.DWORD,W.DWORD,W.HANDLE]),
        'CloseHandle': (W.BOOL,[W.HANDLE]),
        'ReadFile': (W.BOOL,[W.HANDLE,C.c_void_p,W.DWORD,C.POINTER(W.DWORD),C.c_void_p]),
        'WriteFile': (W.BOOL,[W.HANDLE,C.c_void_p,W.DWORD,C.POINTER(W.DWORD),C.c_void_p]),
        'FlushFileBuffers': (W.BOOL,[W.HANDLE]),
        'GetFileInformationByHandle': (W.BOOL,[W.HANDLE,C.c_void_p]),
        'SetFileInformationByHandle': (W.BOOL,[W.HANDLE,C.c_int,C.c_void_p,W.DWORD]),
        'OpenProcess': (W.HANDLE,[W.DWORD,W.BOOL,W.DWORD]),
        'GetProcessTimes': (W.BOOL,[W.HANDLE,C.POINTER(W.FILETIME),C.POINTER(W.FILETIME),C.POINTER(W.FILETIME),C.POINTER(W.FILETIME)]),
        'QueryFullProcessImageNameW': (W.BOOL,[W.HANDLE,W.DWORD,W.LPWSTR,C.POINTER(W.DWORD)]),
        'WaitForSingleObject': (W.DWORD,[W.HANDLE,W.DWORD]),
        'GetExitCodeProcess': (W.BOOL,[W.HANDLE,C.POINTER(W.DWORD)]),
        'TerminateProcess': (W.BOOL,[W.HANDLE,W.UINT]),
    }
    for name,(ret,args) in declarations.items():
        f=getattr(k,name); f.restype=ret; f.argtypes=args
    return k

class Info(C.Structure):
    _fields_=[('attrs',W.DWORD),('created',W.FILETIME),('access',W.FILETIME),('write',W.FILETIME),
              ('volume',W.DWORD),('hi',W.DWORD),('lo',W.DWORD),('links',W.DWORD),('indexhi',W.DWORD),('indexlo',W.DWORD)]

def fail(message):
    raise Refused(message + ' (Windows error ' + str(C.get_last_error()) + ')')

def open_file(k,path,access,disposition=3,share=0,directory=False,missing=False):
    h=k.CreateFileW(str(path),access,share,None,disposition,0x00200000 | (0x02000000 if directory else 0),None)
    if h in (None, C.c_void_p(-1).value):
        if missing and C.get_last_error() in (2,3): return None
        fail('Cannot exclusively open ' + str(path))
    info=Info()
    if not k.GetFileInformationByHandle(h,C.byref(info)):
        k.CloseHandle(h); fail('File identity unavailable')
    if info.attrs & 0x400 or bool(info.attrs & 0x10) != directory or (not directory and info.links != 1):
        k.CloseHandle(h); raise Refused('Reparse/type/hardlink refused: ' + str(path))
    return h, info

@contextlib.contextmanager
def pinned_directory(folder):
    """Deny rename/delete of all ancestors for this operation, then inspect final handles."""
    no_links(folder)
    k=api(); handles=[]
    try:
        for p in reversed([Path(folder),*Path(folder).parents]):
            h,_=open_file(k,p,0,share=3,directory=True)
            handles.append(h)
        yield k
    finally:
        for h in reversed(handles): k.CloseHandle(h)

def dispose(k,h):
    delete=W.BOOL(True)
    if not k.SetFileInformationByHandle(h,4,C.byref(delete),C.sizeof(delete)):
        fail('Safe consumption failed; request is quarantined, restart refused')

def consume(root, *, before_start=False, expected_source=None):
    """Read <=192 bytes and delete the very same regular file through its exclusive handle."""
    p=Path(root)/'patches'/REQUEST
    with pinned_directory(p.parent) as k:
        opened=open_file(k,p,0x80000000|0x10000,missing=True)
        if opened is None: return b''
        h,info=opened
        try:
            size=info.hi*2**32+info.lo
            buf=C.create_string_buffer(193); count=W.DWORD()
            if not k.ReadFile(h,buf,193,C.byref(count),None): fail('Request read failed')
            raw=buf.raw[:count.value]
            if before_start:
                match=re.fullmatch(rb'target=(k1|k2)\nsource=(k1|k2)\npid=([1-9][0-9]{0,9})\n'
                                   rb'utc=([0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z)\n',raw)
                if (size>192 or not match or expected_source not in ('k1','k2') or
                        match[2].decode('ascii')!=expected_source or match[1]==match[2]):
                    raise Refused('Unexpected leftover request identity; preserve for coordinator: '+str(p))
            dispose(k,h)
            return raw if size<=192 else b'oversized-request'
        finally:
            k.CloseHandle(h)

def session_bytes(campaign, other_ready):
    if campaign not in ('k1','k2') or type(other_ready) is not bool:
        raise Refused('Invalid session metadata')
    return f'[kja]\ncampaign_folder={campaign}\ncampaign_other_ready={int(other_ready)}\n'.encode('ascii')

def write_session(root,campaign,other_ready):
    """Coordinator runtime only: closed game, admitted side-file bridge; never edits pinned INI."""
    data=session_bytes(campaign,other_ready)
    p=Path(root)/'patches'/SIDECAR
    with pinned_directory(p.parent) as k:
        old=open_file(k,p,0x80000000|0x10000,missing=True)
        if old:
            h,info=old
            try:
                if info.hi or info.lo>256: raise Refused('Unexpected oversized session side file')
                dispose(k,h)
            finally: k.CloseHandle(h)
        h,_=open_file(k,p,0xC0000000|0x10000,disposition=1)
        try:
            count=W.DWORD()
            if (not k.WriteFile(h,data,len(data),C.byref(count),None) or count.value!=len(data)
                    or not k.FlushFileBuffers(h)):
                dispose(k,h); fail('Session metadata write/flush failed; no game start')
        finally: k.CloseHandle(h)
    return data

class OwnedProcess:
    """Retained kernel handle; PID lookup is used only once to admit Steam's new child."""
    def __init__(self,handle,pid,*,close=False):
        self.k=api(); self.handle=int(handle); self.pid=pid; self.close_handle=close
        a,b,c,d=W.FILETIME(),W.FILETIME(),W.FILETIME(),W.FILETIME()
        if not self.k.GetProcessTimes(self.handle,C.byref(a),C.byref(b),C.byref(c),C.byref(d)):
            fail('Cannot read owned process creation time')
        self.created=(a.dwHighDateTime*2**32+a.dwLowDateTime)/1e7-11644473600
        self.started_at=datetime.fromtimestamp(self.created,timezone.utc)
        n=W.DWORD(32768); buf=C.create_unicode_buffer(n.value)
        if not self.k.QueryFullProcessImageNameW(self.handle,0,buf,C.byref(n)):
            fail('Cannot read owned process image')
        self.exe=Path(buf.value)

    @classmethod
    def from_popen(cls,p): return cls(p._handle,p.pid)

    @classmethod
    def adopt(cls,ident,expected):
        k=api(); h=k.OpenProcess(0x100000|0x1000|0x0400|0x10|0x1,False,ident['pid'])
        if not h: fail('Could not retain process handle')
        try:
            owned=cls(h,ident['pid'],close=True)
            if abs(owned.created-ident['create_time'])>.01 or os.path.normcase(str(owned.exe))!=os.path.normcase(str(expected)):
                raise Refused('Process identity changed during handle admission')
            return owned
        except BaseException:
            k.CloseHandle(h); raise

    def poll(self):
        status=self.k.WaitForSingleObject(self.handle,0)
        if status==258: return None
        if status!=0: fail('Owned process wait failed')
        code=W.DWORD()
        if not self.k.GetExitCodeProcess(self.handle,C.byref(code)): fail('Owned exit code unavailable')
        return code.value  # STILL_ACTIVE (259) is a legal exit code once the handle is signalled.

    def stop(self):
        if self.poll() is None:
            if not self.k.TerminateProcess(self.handle,1): fail('Cannot stop owned process')
            if self.k.WaitForSingleObject(self.handle,15000)!=0: fail('Owned process did not stop')

    def close(self):
        if self.close_handle:
            self.k.CloseHandle(self.handle); self.close_handle=False

class SessionJob:
    """Private unnamed K1 job: retained handles only, cleanup also on launcher termination."""
    def __init__(self):
        class Basic(C.Structure):
            _fields_=[('process_time',C.c_int64),('job_time',C.c_int64),('flags',W.DWORD),
                      ('minimum',C.c_size_t),('maximum',C.c_size_t),('active',W.DWORD),
                      ('affinity',C.c_size_t),('priority',W.DWORD),('scheduling',W.DWORD)]
        class IO(C.Structure):
            _fields_=[(name,C.c_uint64) for name in ('read_ops','write_ops','other_ops','read_bytes','write_bytes','other_bytes')]
        class Extended(C.Structure):
            _fields_=[('basic',Basic),('io',IO),('process_memory',C.c_size_t),('job_memory',C.c_size_t),
                      ('peak_process',C.c_size_t),('peak_job',C.c_size_t)]
        self.k=api()
        self.k.CreateJobObjectW.restype=W.HANDLE; self.k.CreateJobObjectW.argtypes=[C.c_void_p,W.LPCWSTR]
        self.k.SetInformationJobObject.argtypes=[W.HANDLE,C.c_int,C.c_void_p,W.DWORD]
        self.k.AssignProcessToJobObject.argtypes=[W.HANDLE,W.HANDLE]
        self.handle=self.k.CreateJobObjectW(None,None)
        if not self.handle: fail('Cannot create private K1 session job')
        limits=Extended(); limits.basic.flags=0x2000  # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        if not self.k.SetInformationJobObject(self.handle,9,C.byref(limits),C.sizeof(limits)):
            self.close(); fail('Cannot configure private K1 session job')
    def add(self,process):
        if not self.k.AssignProcessToJobObject(self.handle,int(process._handle)):
            raise Refused('Cannot retain process in private K1 session job; no continuation')
    def close(self):
        if self.handle:
            self.k.CloseHandle(self.handle); self.handle=None
