"""Reference policy for the coordinator's retained-process launcher adapter.
No launch, polling, file I/O, process lookup or crash retry lives in this module.
"""
from dataclasses import dataclass
from datetime import datetime, timezone, timedelta
import re

@dataclass(frozen=True)
class Decision:
    target: str | None
    reason: str

def decide(raw: bytes, *, source: str, owned_pid: int, started_at: datetime,
           exited: bool, exit_code: int | None, now: datetime,
           switches: int, cancelled: bool = False, crash_dump: bool = False) -> Decision:
    """Caller MUST supply observations from its exact retained process handle.
    Caller consumes/deletes a request after exit regardless of this decision,
    and increments switches before an accepted start. Never infer exit from PID.
    """
    if cancelled:
        return Decision(None, 'cancelled')
    if not exited:
        return Decision(None, 'process-still-alive')
    if exit_code is None:
        return Decision(None, 'unclean-exit')
    # Normalize signed/native DWORD representations before classifying status.
    status = exit_code & 0xffffffff
    if (0xc0000000 <= status <= 0xc000ffff or
            0x80000001 <= status <= 0x80000004 or status == 0xe06d7363):
        return Decision(None, 'crash-exit')
    if crash_dump:
        return Decision(None, 'crash-dump')
    if switches < 0 or switches >= 8:
        return Decision(None, 'session-switch-limit')
    if source not in ('k1', 'k2') or not 0 < owned_pid <= 0xffffffff:
        return Decision(None, 'owner-identity')
    if (now.tzinfo is None or started_at.tzinfo is None or
            now.utcoffset() != timedelta(0) or started_at.utcoffset() != timedelta(0)):
        return Decision(None, 'utc-clock-required')
    if not isinstance(raw, bytes) or not 1 <= len(raw) <= 192:
        return Decision(None, 'request-size')
    try:
        text = raw.decode('ascii')
    except UnicodeDecodeError:
        return Decision(None, 'request-encoding')
    match = re.fullmatch(r'target=(k1|k2)\nsource=(k1|k2)\npid=([1-9][0-9]{0,9})\n'
                         r'utc=([0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z)\n', text)
    if not match:
        return Decision(None, 'request-format')
    target, origin, pid_text, utc = match.groups()
    if origin != source or int(pid_text) != owned_pid or target == source:
        return Decision(None, 'request-identity')
    try:
        stamp = datetime.strptime(utc, '%Y-%m-%dT%H:%M:%SZ').replace(tzinfo=timezone.utc)
    except ValueError:
        return Decision(None, 'request-time')
    age = (now - stamp).total_seconds()
    if not 0 <= age < 30:
        return Decision(None, 'request-age')
    # Bridge UTC has whole-second precision; allow only that rounding interval.
    if stamp < started_at - timedelta(seconds=1):
        return Decision(None, 'request-predates-owned-process')
    return Decision(target, 'switch')
