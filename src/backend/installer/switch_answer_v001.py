"""Answer the running game's main-menu campaign switch request (SWITCH13 ask / reply files).

The game writes patches/sw13_<nonce>_<n>.ask holding "<its pid> <k1|k2>" and polls 30 s for the matching .reply.
"ok" is given only when the other campaign passes the checks Play makes, the pid is the exact game this session started
and the nonce is this session's; every other answer is an immediate "no" so the player is not left waiting.
The other campaign is checked in the background shortly after the game starts; that pass fills the checker's own
size / time record, so the check made for a request only re-reads what changed. A request that comes before the first pass
has finished is answered "wt" (keep waiting) and the same reply file becomes ok or no when the pass ends; an older game
treats "wt" as a plain refusal. "no" is only given for a finished refusal; sw13_<nonce>_<n>.why beside it (written first)
holds one plain sentence for the player. The switch itself still happens only after the game has exited, through the existing request policy."""
import os
import re
import stat
import threading
import time
from pathlib import Path

from installer.common_v1 import Refused, no_links
from installer import switch_notice_v001 as notice

ASK = re.compile(rb"([1-9][0-9]{0,9}) (k1|k2)\n")
OURS = re.compile(r"sw13_[0-9a-f]{32}_[1-9][0-9]{0,9}\.(ask|reply|pending|why)")
ERRORS = (OSError, RuntimeError, ValueError, KeyError, TypeError, AttributeError)
SHARING = (32, 33)
WARM_DELAY = 20.0  # leave the disk to the game while it starts


def parse_ask(raw, source):
    """(pid, target) of a well-formed request for the other campaign, else None."""
    match = ASK.fullmatch(raw) if type(raw) is bytes else None
    if match is None or int(match[1]) > 0xFFFFFFFF:
        return None
    target = match[2].decode()
    return None if target == source else (int(match[1]), target)


def plain_file(path):
    info = os.lstat(path)
    return (stat.S_ISREG(info.st_mode) and info.st_nlink == 1
            and not getattr(info, "st_file_attributes", 0) & 0x400)


def sweep(directory, nonce=None):
    """Remove finished sessions' request files (exact name shape, regular single-link files only)."""
    removed = 0
    for leaf in Path(directory).glob("sw13_*"):
        if OURS.fullmatch(leaf.name) and (nonce is None or leaf.name.startswith("sw13_" + nonce + "_")):
            try:
                if plain_file(leaf):
                    leaf.unlink()
                    removed += 1
            except OSError:
                pass
    return removed


class Answerer:
    def __init__(self, game, source, nonce, owned, admit, *, switches, say=print):
        if not re.fullmatch(r"[0-9a-f]{32}", nonce):
            raise Refused("The session identity for the campaign switch is invalid.")
        self.directory = no_links(Path(game) / "patches")
        self.source, self.nonce, self.owned, self.admit = source, nonce, owned, admit
        self.switches, self.say = switches, say
        self.sequence, self.answered = 1, 0
        self.waiting = {}
        self.stop = threading.Event()
        self.thread = threading.Thread(target=self.watch, name="campaign switch answerer", daemon=True)
        self.ready = None  # None: not finished, "": passed, text: why the other campaign was refused
        self.warm_delay = WARM_DELAY
        self.warm = threading.Thread(target=self.check_other, name="other campaign check", daemon=True)

    def path(self, extension, sequence=None):
        return self.directory / f"sw13_{self.nonce}_{self.sequence if sequence is None else sequence}.{extension}"

    def start(self):
        self.warm.start()
        self.thread.start()
        return self

    def check_other(self):
        if self.stop.wait(self.warm_delay):
            return
        try:
            self.admit("k2" if self.source == "k1" else "k1")
            self.ready = ""
        except ERRORS as error:
            self.ready = " ".join(str(error).split())[:300] or type(error).__name__

    def decide(self, raw):
        """(answer, reason) for one request; answer None means still checking."""
        parsed = parse_ask(raw, self.source)
        if parsed is None:
            return False, "the request is malformed or names this campaign"
        pid, target = parsed
        if self.switches >= 8:
            return False, "the switch limit of this session is reached"
        if pid != self.owned.pid or self.owned.poll() is not None:
            return False, "the request does not come from the running game"
        if self.ready is None:
            return None, "the other campaign is still being checked"
        if self.ready:
            return False, self.ready
        try:
            self.admit(target)
        except ERRORS as error:
            return False, " ".join(str(error).split())[:300] or type(error).__name__
        if self.owned.poll() is not None or self.stop.is_set():
            return False, "the game ended while the other campaign was checked"
        return True, target

    def read(self, path):
        """The request bytes, or None while the game still holds the file."""
        if not plain_file(path):
            return b""
        try:
            with open(path, "rb") as stream:
                return stream.read(65)
        except PermissionError as error:
            if getattr(error, "winerror", None) in SHARING or error.errno == 13:
                return None
            raise

    def reply(self, answer, reason="", sequence=None, again=False):
        pending, final = self.path("pending", sequence), self.path("reply", sequence)
        if answer is False:
            try:
                with open(self.path("why", sequence), "xb") as stream:
                    stream.write(notice.plain(reason, "k2" if self.source == "k1" else "k1").encode("ascii", "replace")[:240] + b"\n")
            except OSError:
                pass
        if again and os.path.lexists(pending):
            os.unlink(pending)  # ours: a second answer could not be put in place a moment ago
        with open(pending, "xb") as stream:
            stream.write(b"wt\n" if answer is None else b"ok\n" if answer else b"no\n")
            stream.flush()
            os.fsync(stream.fileno())
        if again:
            os.replace(pending, final)  # over our own "wt"; retried while the game has it open
        else:
            os.rename(pending, final)  # refuses an existing reply on Windows

    def settle(self):
        """Turn "wt" answers into ok / no once the background check has ended."""
        for sequence, raw in list(self.waiting.items()):
            answer, reason = self.decide(raw)
            if answer is None or self.stop.is_set():
                return
            self.reply(answer, reason, sequence, again=True)
            del self.waiting[sequence]
            self.say("@progress Campaign switch " + ("allowed to " + reason if answer else "refused: " + reason))

    def skip_gap(self):
        later = []
        for leaf in self.directory.glob(f"sw13_{self.nonce}_*.ask"):
            token = leaf.stem.rsplit("_", 1)[1]
            if token.isascii() and token.isdecimal() and len(token) <= 10 and int(token) > self.sequence:
                later.append(int(token))
        if later:
            self.sequence = min(later)

    def watch(self):
        gap = 0.0
        while not self.stop.wait(.1):
            if self.waiting and self.ready is not None:
                try:
                    self.settle()
                except OSError:
                    pass  # the game is reading the reply at this moment; tried again
            try:
                ask = self.path("ask")
                if not os.path.lexists(ask):
                    if time.monotonic() >= gap:
                        gap = time.monotonic() + 1
                        self.skip_gap()
                    continue
                raw = self.read(ask)
                if raw is None:
                    continue
                answer, reason = self.decide(raw)
                if self.stop.is_set():
                    return
                self.reply(answer, reason)
                self.answered += 1
                if answer is None:
                    self.waiting[self.sequence] = raw
                self.say("@progress Campaign switch " + ("waiting: " if answer is None else "allowed to " if answer else "refused: ") + reason)
            except ERRORS as error:
                self.say("@progress Campaign switch reply unavailable: " + " ".join(str(error).split())[:200])
            self.sequence += 1

    def close(self):
        self.stop.set()
        if self.thread.ident is not None:
            self.thread.join(10)
        if not self.thread.is_alive():
            sweep(self.directory, self.nonce)
