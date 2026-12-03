"""v1/v2 request policy. All LAUNCHK1_02 exact-handle/crash/age gates remain."""
from dataclasses import dataclass
import re
from installer import launch_switch_legacy_v001 as legacy
REQUEST_RE=re.compile(rb'target=(k1|k2)\nsource=(k1|k2)\npid=([1-9][0-9]{0,9})\n'
                      rb'utc=([0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z)\n'
                      rb'(?:action=(new|load)\n)?')
@dataclass(frozen=True)
class Decision:
    target:str|None
    reason:str
    action:str|None=None
def parse_request(raw):
    if type(raw) is not bytes or not 1<=len(raw)<=192:return None
    m=REQUEST_RE.fullmatch(raw)
    if not m:return None
    target,source,pid,utc,action=m.groups()
    if int(pid)>0xffffffff:return None
    return dict(target=target.decode(),source=source.decode(),pid=int(pid),utc=utc.decode(),
                action=action.decode() if action else None)
def decide(raw,**observed):
    parsed=parse_request(raw)
    if parsed and parsed['action']:
        suffix=b'action='+parsed['action'].encode()+b'\n'
        original=raw[:-len(suffix)]
    else:original=raw
    result=legacy.decide(original,**observed)
    if result.target and not parsed:return Decision(None,'request-format')
    return Decision(result.target,result.reason,parsed['action'] if result.target else None)
