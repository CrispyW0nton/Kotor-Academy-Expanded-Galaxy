"""Handle-based v2 adapter; no I/O occurs at import. Runtime calls are coordinator-only."""
import ctypes as C
from ctypes import wintypes as W
from pathlib import Path
import sys
from installer import launch_switch_win_v001 as old
from installer.launch_switch_rules_v001 import parse_request
from installer.wire_v001 import (SESSION_NAME,ACTION_NAME,LEGACY_RE,session_bytes,parse_session,
                       action_bytes,parse_action_shape)
Refused=old.Refused
api=old.api
OwnedProcess=old.OwnedProcess
SessionJob=old.SessionJob
REQUEST='kja_campaign_switch_v001.request'
SIDECAR=SESSION_NAME  # Fix LAUNCHK1_02's v003 filename vs bridge's v001 filename.
def consume(root,*,before_start=False,expected_source=None):
    p=Path(root)/'patches'/REQUEST
    with old.pinned_directory(p.parent) as k:
        opened=old.open_file(k,p,0x80000000|0x10000,missing=True)
        if opened is None:return b''
        h,info=opened
        try:
            size=info.hi*2**32+info.lo
            buf=C.create_string_buffer(193);count=W.DWORD()
            if not k.ReadFile(h,buf,193,C.byref(count),None):old.fail('Request read failed')
            raw=buf.raw[:count.value]
            if before_start:
                parsed=parse_request(raw)
                if (size>192 or count.value!=size or not parsed or expected_source not in ('k1','k2') or
                    parsed['source']!=expected_source or parsed['target']==expected_source):
                    raise Refused('Unexpected leftover request identity; preserved: '+str(p))
            old.dispose(k,h)
            return raw if size<=192 and count.value==size else b'oversized-or-short-request'
        finally:k.CloseHandle(h)
def _read_open(k,p,limit):
    opened=old.open_file(k,p,0x80000000|0x10000,missing=True)
    if opened is None:return None
    h,info=opened
    try:
        if info.hi or info.lo>limit:raise Refused('Oversized side file: '+str(p))
        buf=C.create_string_buffer(limit+1);count=W.DWORD()
        if not k.ReadFile(h,buf,limit+1,C.byref(count),None) or count.value!=info.lo:
            old.fail('Side-file read failed')
        return h,buf.raw[:count.value]
    except BaseException:k.CloseHandle(h);raise
def _new(k,p,data):
    h,_=old.open_file(k,p,0xC0000000|0x10000,disposition=1)
    try:
        count=W.DWORD()
        if (not k.WriteFile(h,data,len(data),C.byref(count),None) or count.value!=len(data) or not k.FlushFileBuffers(h)):
            old.dispose(k,h);old.fail('Side-file write/flush failed; no game start')
    finally:k.CloseHandle(h)
def write_session(root,campaign,other_ready,*,other_slot,start_ft,launch_ft,nonce,action=None):
    data=session_bytes(campaign,other_ready,other_slot,start_ft,launch_ft,nonce)
    one=action_bytes(campaign,action,start_ft,launch_ft,nonce) if action is not None else None
    directory=Path(root)/'patches'
    with old.pinned_directory(directory) as k:
        prior=_read_open(k,directory/ACTION_NAME,256)
        if prior:
            h,raw=prior
            try:
                parsed=parse_action_shape(raw)
                if not parsed or parsed['target']!=campaign:raise Refused('Unknown leftover action; preserved')
                old.dispose(k,h)
            finally:k.CloseHandle(h)
        prior=_read_open(k,directory/SIDECAR,512)
        if prior:
            h,raw=prior
            try:
                parsed=parse_session(raw);legacy=LEGACY_RE.fullmatch(raw)
                if not ((parsed and parsed['campaign']==campaign) or (legacy and legacy[1].decode()==campaign)):
                    raise Refused('Unknown existing session metadata; preserved')
                old.dispose(k,h)
            finally:k.CloseHandle(h)
        _new(k,directory/SIDECAR,data)
        if one:_new(k,directory/ACTION_NAME,one)
    return data
