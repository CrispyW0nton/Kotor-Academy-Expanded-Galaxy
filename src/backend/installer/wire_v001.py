"""Canonical ASCII/LF session and one-shot bytes; no file access or process start."""
import re
FT_EPOCH=116444736000000000
WINDOW=1200000000
SESSION_NAME='kja_campaign_session_v001.ini'
ACTION_NAME='kja_campaign_action_v002.request'
SESSION_RE=re.compile(rb'\[kja\]\ncampaign_folder=(k1|k2)\ncampaign_other_ready=([01])\n'
    rb'other_menu_slot=([1-5])\nlauncher_start_ft=([1-9][0-9]{0,19})\n'
    rb'launch_ft=([1-9][0-9]{0,19})\nnonce=([0-9a-f]{32})\n')
LEGACY_RE=re.compile(rb'\[kja\]\ncampaign_folder=(k1|k2)\ncampaign_other_ready=([01])\n')
ACTION_RE=re.compile(rb'target=(k1|k2)\naction=(new|load)\n'
    rb'launcher_start_ft=([1-9][0-9]{0,19})\nlaunch_ft=([1-9][0-9]{0,19})\nnonce=([0-9a-f]{32})\n')
def canonical_stamp(start,launch,nonce):
    if any(type(v) is not int or not 0<v<2**64 for v in (start,launch)) or launch<start:
        raise ValueError('invalid launch timestamps')
    if type(nonce) is not str or not re.fullmatch('[0-9a-f]{32}',nonce):raise ValueError('invalid nonce')
    return f'launcher_start_ft={start}\nlaunch_ft={launch}\nnonce={nonce}\n'
def session_bytes(campaign,ready,slot,start,launch,nonce):
    if campaign not in ('k1','k2') or type(ready) is not bool or type(slot) is not int or slot not in range(1,6):
        raise ValueError('invalid session identity/readiness/slot')
    return (f'[kja]\ncampaign_folder={campaign}\ncampaign_other_ready={int(ready)}\nother_menu_slot={slot}\n'+
            canonical_stamp(start,launch,nonce)).encode('ascii')
def parse_session(raw):
    if type(raw) is not bytes or not 1<=len(raw)<=512:return None
    m=SESSION_RE.fullmatch(raw)
    if not m:return None
    campaign,ready,slot,start,launch,nonce=m.groups();start=int(start);launch=int(launch)
    if not 0<start<=launch<2**64:return None
    return dict(campaign=campaign.decode(),ready=ready==b'1',slot=int(slot),start=start,launch=launch,nonce=nonce.decode())
def action_bytes(campaign,action,start,launch,nonce):
    if campaign not in ('k1','k2') or action not in ('new','load'):raise ValueError('invalid action identity')
    return (f'target={campaign}\naction={action}\n'+canonical_stamp(start,launch,nonce)).encode('ascii')
def parse_action_shape(raw):
    if type(raw) is not bytes or not 1<=len(raw)<=256:return None
    m=ACTION_RE.fullmatch(raw)
    if not m:return None
    target,action,start,launch,nonce=m.groups();start=int(start);launch=int(launch)
    if not 0<start<=launch<2**64:return None
    return dict(target=target.decode(),action=action.decode(),start=start,launch=launch,nonce=nonce.decode())
def read_action(raw,session,now,written):
    a=parse_action_shape(raw)
    if not a or not session:return None
    if (a['target']!=session['campaign'] or a['start']!=session['start'] or a['launch']!=session['launch'] or
        a['nonce']!=session['nonce'] or not session['start']<=session['launch']<=now or
        now-session['launch']>=WINDOW or written<session['launch']):return None
    return a['action']
def slot_from_text(value):
    # Retail atoi -> unsigned byte -> switch 0..4. Missing/malformed -> 0 -> 01.
    m=re.match(r'\s*([+-]?[0-9]+)',value) if type(value) is str else None
    if not m:return 1
    number=int(m[1])
    if not -2**31<=number<2**31:return 1
    byte=number&255
    return byte+1 if byte<5 else 1
