"""Installed dual Play route, using the managed updater and existing campaign wire."""
import argparse
import configparser
from contextlib import ExitStack, redirect_stderr, redirect_stdout
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import secrets
import subprocess
import sys
import time
import uuid

from installer import delta_update_v002 as delta, launch_service_v1 as service, public_update_v1 as update
from installer import profile_setup_v001 as retail, swtor_v1, transaction_v1 as tx
from installer.common_v1 import Refused, no_links
from installer.launch_native_v1 import WindowsHost
from installer.launch_protocol_v1 import Progress
from installer.lease_v1 import lease
from installer.portable_profile_v001 import (
    BUILD, HOSTS, frozen_owner, load_selected, physical, read_authority, require, under, verify_host,
)
from installer import launch_switch_io_v001 as sidecar, launch_switch_rules_v001 as rules
from installer import space_publish_v001 as space, switch_answer_v001 as answers, switch_notice_v001 as notice
from installer.wire_v001 import FT_EPOCH

ERRORS = (OSError, RuntimeError, ValueError, KeyError, TypeError, AttributeError)
READY = "@portable-window-ready"


def peer(game):
    config = configparser.ConfigParser(interpolation=None, strict=True)
    path = under(game, "patches/kja_handoff.ini")
    require(path.stat().st_size <= 65536, "Peer configuration exceeds the bound.")
    config.read_string(path.read_text(encoding="utf-8-sig"))
    require(config.has_section("peer") and config.get("peer", "peer_autorestart", fallback="0").strip() == "0"
            and not any(config.get("peer", key, fallback="").strip()
                        for key in ("exe", "cwd", "basepath", "homepath", "pidfile")),
            "Setup must install a service-owned peer configuration without machine-specific process paths.")
    module = config.get("peer", "modules_ini", fallback="").strip().replace("\\", "/")
    valid = ("", "patches/kja_modules.ini", "patches/kja_modules_k1.ini")
    require(module in valid, "Setup must install the campaign module table as a relative path.")
    return under(game, module or "patches/kja_modules.ini")


def host_check(job, name, roots, selected, *, deep, strict=True, log=lambda _: None, memo=False):
    # Keep unstructured stock checker output away from the backend JSON pipe.
    result = verify_host(job, name, roots, selected["catalogs"][name], deep=deep, strict=strict, log=log, memo=memo)
    peer(roots["game"])
    return result


def locators(selected):
    paths = selected["paths"]
    output = {}
    for role in ("jka", "swtor"):
        try:
            root = physical(paths[role])
            if role == "jka":
                retail.markers(root, role)
            else:
                swtor_v1.require_installation(root)
            output[role] = str(root)
        except ERRORS:
            output[role] = None
    return output


def readback(job, roots, selected, *, deep, memo=False):
    hosts = {}
    for name in HOSTS:
        bound = roots[name]
        record = {"game": str(bound["game"]), "base_path": str(bound["base"]), "home": str(bound["home"])}
        try:
            check = host_check(job, name, bound, selected, deep=deep, memo=memo)
            record["status"] = "READY_" + name.upper() if deep else "AVAILABLE"
            if check is not None:
                record["required_rows"] = check.get("approved_rows", 0)
                record["catalog_sha256"] = selected["catalogs"][name]
        except ERRORS as error:
            record.update(status="REFUSED", reason=str(error))
        hosts[name] = record
    return {"schema": "kja.portable-launch-probe.v1", "authority_sha256": BUILD["authority_sha256"],
            "trust_sha256": BUILD["trust_sha256"], "hosts": hosts, **locators(selected)}


def prepare_peer(job, name, roots, verdict):
    if name == "k1":
        import check_modules_k1_v004 as checker
    else:
        import check_modules_MODRT01_v002 as checker
    game, base, home = (roots[key] for key in ("game", "base", "home"))
    modules = peer(game)
    binding = BUILD["runtime"][name]
    engine = under(job, binding["engine"])
    compiler = under(job, binding["compiler"])
    keymap, settings = under(game, "patches/kja_keymap.ini"), under(game, "swkotor2.ini")
    binds = subprocess.run([str(compiler), str(keymap), str(settings), "binds"], capture_output=True,
                           timeout=10, creationflags=0x08000000, check=False)
    require(binds.returncode == 0 and len(binds.stdout) <= 1024 * 1024,
            "The installed controls compiler could not compile the current bindings.")
    generated = no_links(home / "base/kja_binds.cfg", writable=True)
    scratch = generated.with_name("kja_binds-" + uuid.uuid4().hex + ".tmp")
    try:
        with no_links(scratch, writable=True).open("xb") as output:
            output.write(binds.stdout.decode("ascii").encode("ascii"))
        os.replace(scratch, generated)
    finally:
        scratch.unlink(missing_ok=True)
    no_links(home / "base/kja_modules_launch.cfg", writable=True)
    no_links(home / "base/kja_modules_launch.cfg.tmp", writable=True)
    no_links(home / "modrt01_launch", writable=True)
    status = checker.write_status(verdict, home, modules)
    return engine, [
        str(engine), "+set", "fs_basepath", str(base), "+set", "fs_homepath", str(home),
        "+set", "kja_enable", "1", "+set", "kja_hidden", "1", "+set", "logfile", "2",
        "+set", "r_fullscreen", "0", "+set", "r_mode", "-1", "+set", "r_customwidth", "320",
        "+set", "r_customheight", "240", "+set", "r_swapInterval", "0", "+set", "com_introPlayed", "1",
        "+set", "kja_startup", "1", "+exec", "kja.cfg", "+devmap", binding["map"],
        "+set", "kja_modules_status", str(status), "+set", "kja_modules_ini", str(modules),
        *binding.get("extra", []), "+exec", "kja_binds.cfg",
    ]


def crash_noted(patches, since):
    """A crash note written since the game started, except one for an error the game itself handled."""
    for dump in patches.glob("kja_k2_crash_*.dmp"):
        if no_links(dump).stat().st_mtime < since:
            continue
        stem = dump.stem[:-5] if dump.stem.endswith("_full") else dump.stem
        try:
            with no_links(dump.with_name(stem + ".txt")).open("rb") as note:
                text = note.read(8192)
        except OSError:
            return True
        if b"dispatch=first_chance" not in text or b"dispatch=top_level" in text:
            return True
    return False


class CampaignChain:
    def __init__(self, job, roots, selected):
        self.job, self.roots, self.selected = job, roots, selected
        self.start_ft = time.time_ns() // 100 + FT_EPOCH
        self.count = 0
        self.action = None
        self.session = None
        self.banner = None
        self.owned = None
        self.peer_pid = None

    def before(self, name):
        game = self.roots[name]["game"]
        other = "k2" if name == "k1" else "k1"
        other_ready = True
        try:
            host_check(self.job, other, self.roots[other], self.selected, deep=False)
        except ERRORS:
            other_ready = False
        slot = 1
        if other_ready and other == "k2":
            import ctypes as c
            from installer.wire_v001 import slot_from_text
            profile_string = c.WinDLL("kernel32", use_last_error=True).GetPrivateProfileStringW
            profile_string.argtypes = [c.c_wchar_p, c.c_wchar_p, c.c_wchar_p, c.c_wchar_p, c.c_uint, c.c_wchar_p]
            profile_string.restype = c.c_uint
            buf = c.create_unicode_buffer(64)
            path = under(self.roots["k2"]["game"], "swkotor2.ini")
            if profile_string("Game Options", "CurSithLord", "0", buf, len(buf), str(path)) < len(buf) - 1:
                slot = slot_from_text(buf.value)
        sidecar.consume(game, before_start=True, expected_source=name)
        answers.sweep(game / "patches")
        self.session = {"other_ready": other_ready, "other_slot": slot, "start_ft": self.start_ft,
                        "nonce": secrets.token_hex(16), "action": self.action}
        self.stamp(name)
        self.action = None

    def stamp(self, name):
        """Write the session file; repeated just before the game starts, because Jedi Academy may take long to start
        and the game only accepts a recent stamp. Windows may record a process start up to one clock tick early,
        so the stamp is set slightly back, never before the launcher start."""
        row = dict(self.session)
        ready, slot = row.pop("other_ready"), row.pop("other_slot")
        launch_ft = max(self.start_ft, time.time_ns() // 100 + FT_EPOCH - 500000)
        sidecar.write_session(self.roots[name]["game"], name, ready, other_slot=slot, launch_ft=launch_ft, **row)

    def admit(self, target):
        """The checks Play makes for the other campaign, without starting anything."""
        if target == "k1":
            owner = self.roots["k2"]["game"]
            require(not delta.trial_pending(owner, tx.admission_record(owner)),
                    "Play KOTOR II first to complete the signed update check.")
        require(not os.path.lexists(self.roots[target]["game"] / "patches/k2_session_lock.json"),
                "A previous session still holds this host.")
        host_check(self.job, target, self.roots[target], self.selected, deep=True, strict=False, memo=True)
        require(self.memory_after_exit() >= 6 * 2**30, "Free at least 6 GiB memory before Play.")

    def memory_after_exit(self):
        """Free memory now plus what the running game and its Jedi Academy give back when they close."""
        import psutil
        total = psutil.virtual_memory().available
        for pid in (self.owned.pid if self.owned else None, self.peer_pid):
            try:
                if pid:
                    total += psutil.Process(pid).memory_info().rss
            except psutil.Error:
                pass
        return total

    def status(self, text):
        if self.banner:
            self.banner.text(text)

    def visible(self, hwnd):
        """The started game has a window: the status window goes, and after a switch the game comes to the front."""
        if self.banner:
            self.banner.close()
            self.banner = None
            notice.to_front(hwnd)

    def released(self, native, name, limit=90):
        """After a switch: wait until the first game, its Jedi Academy and the memory are gone. Same limits as Play."""
        end = time.monotonic() + limit
        while True:
            try:
                native.games_closed()
                require(native.psutil.virtual_memory().available >= 6 * 2**30, "Free at least 6 GiB memory before Play.")
                return
            except ERRORS:
                if time.monotonic() >= end:
                    raise
            self.status("Waiting for the first game to close…")
            time.sleep(.5)

    def answerer(self, name, owned):
        return answers.Answerer(self.roots[name]["game"], name, self.session["nonce"], owned, self.admit,
                                switches=self.count, say=lambda line: print(line, flush=True)).start()

    def after(self, name, owned):
        game = self.roots[name]["game"]
        if owned is None or owned.poll() is None:
            return None
        raw = sidecar.consume(game)
        crash = crash_noted(no_links(game / "patches"), owned.created)
        decision = rules.decide(raw, source=name, owned_pid=owned.pid, started_at=owned.started_at,
                                exited=True, exit_code=owned.poll(), now=datetime.now(timezone.utc),
                                switches=self.count, cancelled=False, crash_dump=crash)
        self.action = decision.action
        print("@progress Campaign switch: " + (decision.reason if raw else "none asked"), flush=True)
        if raw and not decision.target:  # asked for, so the player is told why it did not happen
            FAILED.append(("k2" if name == "k1" else "k1", "Switch stopped: " + decision.reason))
        return decision.target


class PlayHost(WindowsHost):
    """Keep the exact Steam child handle for the existing switch policy."""
    def __init__(self, root):
        super().__init__()
        self.root, self.owned, self.ambiguous, self.visible = root, None, False, False

    def inventory(self, root, since):
        from installer.delayed_injection_v001 import main_window
        rows = super().inventory(root, since)
        games = [row for row in rows if row["name"].casefold() == "swkotor2.exe" and row["create_time"] >= since]
        admitted = {row["pid"] for row in games}
        if any((row.info["name"] or "").casefold() == "swkotor2.exe" and row.pid not in admitted
               for row in self.psutil.process_iter(["pid", "name"])):
            raise Refused("Steam started a different or pre-existing KOTOR process. Close it normally before trying again.")
        if len(games) > 1 or (self.owned and games and games[0]["pid"] != self.owned.pid):
            self.ambiguous = True
        if len(games) == 1 and not self.owned and not self.ambiguous:
            self.owned = sidecar.OwnedProcess.adopt(games[0], root / "swkotor2.exe")
        if self.owned and not self.ambiguous and not self.visible and self.owned.poll() is None and main_window(self.owned.pid):
            self.visible = True
            print(READY, flush=True)
        return rows

    def close(self):
        if self.owned:
            self.owned.close()


def k1_play(game, loader_job, spawned=lambda owned: None, shown=lambda hwnd: None):
    from installer.delayed_injection_v001 import inject, main_window
    binary = under(game, "swkotor2.exe")
    child = loader_job.spawn([str(binary)], game, hidden=False)
    owned = sidecar.OwnedProcess(child.handle, child.pid)
    require(owned.exe == binary, "The hosted game process image differs.")
    spawned(owned)
    deadline, visible = time.monotonic() + 90, None
    while owned.poll() is None and time.monotonic() < deadline:
        window = main_window(owned.pid) if visible is None else None
        if window:
            visible = time.monotonic()
            shown(window)
        if visible is not None and time.monotonic() - visible >= 2:
            require(inject(owned.handle, under(game, "KotorPatcher.dll")),
                    "The hosted patch loader failed to start.")
            print(READY, flush=True)
            while owned.poll() is None:
                time.sleep(.1)
            return owned
        time.sleep(.1)
    raise Refused("The hosted game window did not reach the patch loader gate.")


def start_one(chain, name, progress):
    roots = chain.roots[name]
    game = roots["game"]
    native = PlayHost(game)
    try:
        if chain.banner:
            chain.released(native, name)
        chain.status("Checking " + notice.NAMES[name] + "…")
        native.games_closed()
        require(native.psutil.virtual_memory().available >= 6 * 2**30, "Free at least 6 GiB memory before Play.")
        require(not os.path.lexists(game / "patches/k2_session_lock.json"), "A previous session still holds this host.")
        result = host_check(chain.job, name, roots, chain.selected, deep=True, strict=False,
                            log=lambda line: progress.say(line), memo=True)
        with native.mapping_lease(), ExitStack() as cleanup:
            heartbeat = native.heartbeat(under(chain.job, BUILD["runtime"][name]["engine"]))
            require(heartbeat.sample() is None, "Jedi Academy already owns this session.")
            job = native.job()
            cleanup.callback(job.close)
            chain.before(name)
            space.publish(chain.roots["k2"]["game"], game, chain.session["nonce"], BUILD.get("space"),
                          lambda line: print("@progress " + line, flush=True))
            engine, command = prepare_peer(chain.job, name, roots, result)
            native.games_closed()
            since = heartbeat.now()
            chain.status("Starting Jedi Academy…")
            peer_process = job.spawn(command, engine.parent)
            chain.peer_pid = peer_process.pid
            heartbeat.wait(peer_process, since, progress, 90)
            host_check(chain.job, name, roots, chain.selected, deep=False)
            if BUILD.get("delayed_attach", {}).get(name, name == "k1"):
                chain.status("Starting " + notice.NAMES[name] + "…")
                chain.stamp(name)

                def started(child):
                    chain.owned = child
                    cleanup.callback(chain.answerer(name, child).close)

                owned = k1_play(game, job, started, chain.visible)
                return {"status": "CLOSED", "next_campaign": chain.after(name, owned)}
            native.patch_baseline = (service.stamp(game / "patches/kja_bridge.log"),
                                     service.stamp(game / "Basilisk-launch-error.txt"))
            started = time.time()
            loader = native.loader(game)
            report = service.watch(game, native, loader, progress, plain=False, grace=25, start_timeout=180,
                                   patch_timeout=90, launched_wall=started, ja_child=peer_process)
            report["status"] = "CLOSED"
            safe = not (native.ambiguous or report["unpatched_start_detected"] or report["hidden_ja_stopped_during_play"])
            report["next_campaign"] = chain.after(name, native.owned) if safe else None
            return report
    finally:
        native.close()


def play(job, roots, selected, initial):
    owner = roots["k2"]["game"]
    chain = CampaignChain(job, roots, selected)
    progress = Progress(lambda line: print(line, flush=True))
    campaign = initial
    while campaign:
        began = time.monotonic()
        try:
            if campaign == "k2":
                # The update guard wants every game closed before it runs its own checks.
                if chain.banner:
                    settling = PlayHost(owner)
                    try:
                        chain.released(settling, campaign)
                    finally:
                        settling.close()
                result = delta.guarded_launch(owner, progress, lambda: start_one(chain, "k2", progress))
            else:
                require(not delta.trial_pending(owner, tx.admission_record(owner)),
                        "Play KOTOR II first to complete the signed update check.")
                result = start_one(chain, "k1", progress)
        except ERRORS as error:
            if chain.banner:  # the launcher window is closed, so the player is told here
                FAILED.append((campaign, str(error)))
            raise
        finally:
            if chain.banner:
                chain.banner.close()
                chain.banner = None
        if result["status"] != "CLOSED":
            return result
        campaign = result.get("next_campaign")
        # A loop guard: only switches within a minute of the start add up.
        chain.count = chain.count + 1 if time.monotonic() - began < 60 else 1
        if campaign:
            chain.banner = notice.Banner("Switching to " + notice.NAMES[campaign] + "…")
    return result


FAILED = []


class DetachedLog:
    """A closed WPF pipe can never abort keeper cleanup or the running session."""
    def __init__(self, stream, log):
        self.stream, self.log = stream, log

    def write(self, value):
        for sink in (self.stream, self.log):
            try:
                if sink is not None:
                    sink.write(value)
            except OSError:
                pass
        return len(value)

    def flush(self):
        for sink in (self.stream, self.log):
            try:
                if sink is not None:
                    sink.flush()
            except OSError:
                pass


def live_session(job, roots, selected, campaign):
    game = roots["k2"]["game"]
    logs = no_links(game / ".kja/state/portable-sessions", writable=True)
    logs.mkdir(parents=True, exist_ok=True)
    path = no_links(logs / (uuid.uuid4().hex + ".log"), writable=True)
    with path.open("x", encoding="utf-8", buffering=1) as output:
        with redirect_stdout(DetachedLog(sys.stdout, output)), redirect_stderr(DetachedLog(sys.stderr, output)):
            print("@progress Session log: " + path.name, flush=True)
            try:
                result = play(job, roots, selected, campaign)
            except ERRORS as error:
                print("Kotor Academy refused: " + str(error), file=sys.stderr, flush=True)
                return 3
            print(json.dumps(result), flush=True)
            return {"UPDATE_ROLLED_BACK": 24, "CHOICE_REQUIRED": 4}.get(result.get("status"), 0)


def main(argv):
    parser = argparse.ArgumentParser(prog="KotorAcademy portable Play")
    parser.add_argument("operation", choices=("portable-probe", "portable-readback", "portable-play", "portable-verify"))
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--authority-sha256", required=True)
    parser.add_argument("--campaign", choices=HOSTS, default="k2")
    args = parser.parse_args(argv)
    try:
        args.game = physical(args.game)
        frozen_owner(args.game)
        job, _, roots = read_authority(args.game, args.authority_sha256)
        with lease(args.game, recovery=args.operation == "portable-play"):
            if args.operation == "portable-play":
                update.require_idle(args.game)
                delta.recover_interrupted(args.game)
            selected = load_selected(args.game, job)
            if args.operation == "portable-play":
                # K2 owns the paired update lease. A missing K1 is handled by
                # the K1 host gate and must not prevent ordinary K2 play.
                code = live_session(job, roots, selected, args.campaign)
            elif args.operation == "portable-verify":
                result = readback(job, roots, selected, deep=True)
                print(json.dumps(result), flush=True)
                return 0 if all(result["hosts"][host]["status"] == "READY_" + host.upper() for host in HOSTS) else 4
            else:
                result = readback(job, roots, selected, deep=args.operation == "portable-readback", memo=True)
        if args.operation == "portable-play":
            for target, reason in FAILED:
                notice.failure(target, reason)
            return code
        print(json.dumps(result), flush=True)
        return {"UPDATE_ROLLED_BACK": 24, "CHOICE_REQUIRED": 4}.get(result.get("status"), 0)
    except ERRORS as error:
        print("Kotor Academy refused: " + str(error), file=sys.stderr, flush=True)
        return 3
