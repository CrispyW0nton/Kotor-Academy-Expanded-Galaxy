"""First-install checks and recovery for the isolated BETAPKG02 profile."""
import os
from pathlib import Path
import platform
import re
import shutil
import tempfile
import uuid
from http.client import HTTPException
from zipfile import ZIP_DEFLATED, ZipFile
import json

from installer import metadata_v1, profile_setup_v001 as profiles, profile_v1
from installer import shortcuts_v1, transaction_v1 as tx
from installer.common_v1 import Refused, contained, digest, no_links, object_digest, read_json, write_json


BACKUP = ".kja/installrisk-backup-v002"
SEAL = ".kja/installrisk-copy-v002.json"
STAGE = ".kja/installrisk-stage-v002.json"
PENDING = ".kja/installrisk-pending-v002"
BASE = ".kja/isolated-base.json"
SNAPSHOT_DIRS = ("Override", "modules", "saves", "cloudsaves")
NOTE = ("Windows or your antivirus may flag unsigned software. Check the official package hashes and contact "
        "support if a file is blocked. Keep Windows and your antivirus protection enabled.")
ACTIONS = frozenset(("review", "fetch", "install", "verify", "repair", "recover", "uninstall"))


def local_absolute(value, label):
    path = Path(value)
    if not path.is_absolute():
        raise Refused(f"Choose a full local path for {label}.")
    return no_links(path).resolve()


def nearest_dir(path):
    candidate = no_links(path, writable=True)
    while not candidate.exists():
        if candidate.parent == candidate:
            raise Refused("The selected drive is unavailable.")
        candidate = candidate.parent
    if not candidate.is_dir():
        raise Refused("Choose a folder. A file is already using part of the selected path.")
    return candidate


def write_probe(path, label):
    try:
        with tempfile.NamedTemporaryFile(prefix="KJA-write-check-", dir=nearest_dir(path)) as stream:
            stream.write(b"KJA")
            stream.flush()
            os.fsync(stream.fileno())
    except (OSError, Refused) as error:
        raise Refused(f"Setup cannot write to {label}. Choose a local folder your Windows account owns.") from error


def runtime_probes():
    if os.name != "nt" or platform.machine().casefold() not in ("amd64", "x86_64"):
        raise Refused("Use a 64-bit Windows 10 or 11 PC for this beta. Steam Deck and Proton are unqualified.")
    import sys
    if sys.getwindowsversion().build < 10240:
        raise Refused("This beta requires Windows 10 or 11.")
    system32 = Path(os.environ["SystemRoot"]) / ("Sysnative" if os.environ.get("PROCESSOR_ARCHITEW6432") else "System32")
    x86 = Path(os.environ["SystemRoot"]) / "SysWOW64"
    warnings = []
    if not all((x86 / name).is_file() for name in ("vcruntime140.dll", "msvcp140.dll")):
        warnings.append("The system x86 Visual C++ runtime was not detected. Confirm the packaged closure or install the supported Microsoft runtime before Play.")
    if not all((system32 / name).is_file() for name in ("vcruntime140.dll", "msvcp140.dll", "vcruntime140_1.dll")):
        warnings.append("The system x64 Visual C++ runtime was not detected. The packaged runtime copies still need to pass Verify.")
    homes = {Path(value) / "dotnet/shared/Microsoft.WindowsDesktop.App"
             for key in ("ProgramW6432", "ProgramFiles") if (value := os.environ.get(key))}
    if value := os.environ.get("DOTNET_ROOT_X64"):
        homes.add(Path(value) / "shared/Microsoft.WindowsDesktop.App")
    if not any((directory / "Microsoft.WindowsDesktop.App.deps.json").is_file()
               for home in homes for directory in home.glob("9.*")):
        warnings.append("The .NET 9 Windows Desktop Runtime was not detected in common x64 locations. A framework-dependent launcher needs the approved runtime.")
    if not all((system32 / name).is_file() for name in ("dxgi.dll", "d3d12.dll")):
        warnings.append("Windows DirectX 12 files were not detected. Close Setup and check Windows and your graphics driver before using the custom renderer.")
    return warnings


def preflight(kit, args, owned, k1_root, profile, scratch, author_folder):
    warnings = runtime_probes()
    profile_v1.require_games_closed()
    for location, label in [(profile, "the beta folder"), (scratch, "the work folder"),
                            (kit.folder, "the release-parts folder")]:
        if label == "the release-parts folder" and not kit.missing_downloads():
            continue
        write_probe(location, label)
    if args.shortcuts and kit.spec.get("shortcuts", {}).get("enabled"):
        scopes = ("STARTMENU", "DESKTOP") if kit.spec["shortcuts"].get("desktop", True) else ("STARTMENU",)
        for scope in scopes:
            try:
                write_probe(shortcuts_v1.known_folder(scope), scope.lower())
            except (OSError, Refused) as error:
                raise Refused("Setup cannot write your shortcuts. Turn off shortcuts or choose a writable Windows shell folder.") from error
    folders = (profile, scratch, kit.folder, author_folder, k1_root, *(owned[k] for k in ("k1", "k2", "jka", "swtor")))
    cloud = [Path(os.environ[key]).resolve() for key in ("OneDrive", "OneDriveConsumer", "OneDriveCommercial")
             if os.environ.get(key)]
    if any(path.is_relative_to(parent) for path in folders for parent in cloud):
        warnings.append("A selected folder is synced by OneDrive. Prefer fully local folders and keep the original saves in place.")
    if any(len(str(path)) > 160 for path in (profile, scratch)):
        warnings.append("Long path selected. A shorter local folder can help older game tools and Windows shortcuts.")
    return warnings + [NOTE]


def read_part(downloader, asset, url, directory):
    try:
        return downloader(asset, url, directory)
    except HTTPException as error:
        raise Refused("The transfer stopped. Keep the partial file and choose Get release parts again.") from error


def snapshot_rows(source):
    """Local K2 input snapshot. Include saved-game trees excluded by the source clone."""
    rows = []
    for name in SNAPSHOT_DIRS:
        directory = no_links(source / name)
        if not directory.exists():
            continue
        if not directory.is_dir():
            raise Refused("Expected a folder in the KOTOR II source: " + name)
        rows.append((directory.relative_to(source).as_posix() + "/", 0, 0, 0))

        def on_error(error):
            raise error

        for parent, dirs, files in os.walk(directory, followlinks=False, onerror=on_error):
            parent = Path(parent)
            dirs.sort()
            for leaf in dirs:
                path = no_links(parent / leaf)
                rows.append((path.relative_to(source).as_posix() + "/", 0, 0, 0))
            for leaf in sorted(files):
                path = no_links(parent / leaf)
                if not path.is_file():
                    raise Refused("Expected an ordinary local file in the backup folders.")
                stamp = path.stat()
                streams = sum(x["bytes"] for x in metadata_v1.streams(path).values()) if os.name == "nt" else 0
                rows.append((path.relative_to(source).as_posix(), stamp.st_size + streams, stamp.st_size, stamp.st_mtime_ns))
    return rows


def copy_rows(source, destination, rows, pending, checkpoint):
    hashes = {}
    for name, _, size, modified in rows:
        if name.endswith("/"):
            path = no_links(destination / name)
            path.mkdir(parents=True, exist_ok=True)
            continue
        original, new = contained(source, name), contained(destination, name, writable=True)
        stamp = original.stat()
        if (stamp.st_size, stamp.st_mtime_ns) != (size, modified):
            raise Refused("A source file changed while Setup was preparing the copy: " + name)
        new.parent.mkdir(parents=True, exist_ok=True)
        expected = digest(original)
        original_meta = metadata_v1.capture(original)
        if new.exists():
            if digest(new) != expected or metadata_v1.capture(new) != original_meta:
                raise Refused("A completed file in the work-in-progress copy changed. Choose a new beta folder: " + name)
        else:
            pending = no_links(pending, writable=True)
            if pending.exists() and (digest(pending) != expected or metadata_v1.capture(pending) != original_meta):
                # Only the single installer-owned in-flight leaf is replaceable.
                pending.unlink()
            if not pending.exists():
                tx.copy_checked(original, pending, expected)
            publish_exclusive(pending, new)
        if digest(original) != expected:
            raise Refused("A source file changed while Setup was copying it: " + name)
        hashes[name] = expected
        if checkpoint is not None:
            checkpoint(name)
    return hashes


def publish_exclusive(source, target):
    if os.name != "nt":
        raise Refused("The beta profile requires Windows.")
    import ctypes
    api = ctypes.WinDLL("kernel32", use_last_error=True).MoveFileExW
    api.argtypes = [ctypes.c_wchar_p, ctypes.c_wchar_p, ctypes.c_uint32]
    api.restype = ctypes.c_int
    if not api(str(source), str(target), 0x8):  # WRITE_THROUGH, no REPLACE_EXISTING or COPY_ALLOWED
        raise ctypes.WinError(ctypes.get_last_error())


def binding(source, root, kit, baseline, snapshot):
    return {"schema": 2, "root": str(root), "source": str(source), "candidate": kit.spec["build"],
            "index_sha256": kit.index_sha, "baseline": object_digest(baseline), "snapshot": object_digest(snapshot)}


def inspect_copy(root, identity):
    if not root.exists():
        return None
    seal = contained(root, SEAL)
    if not seal.is_file():
        raise Refused("This beta folder already exists. Choose a new folder or open the existing installation.")
    data = read_json(seal)
    if not isinstance(data, dict) or data.get("identity") != identity:
        raise Refused("The retained beta copy belongs to another package, path or source state. Choose a new folder.")
    profiles.require_owned_copy(root)
    if (root / ".kja/update.json").exists():
        raise Refused("Setup stopped during a file change. Close the games and choose Recover, then review again.")
    if tx.current(root) is not None:
        raise Refused("This profile has already been installed or removed. Use Verify, Repair or Uninstall, or choose a new beta folder.")
    return data


def verify_copy(source, root, data, baseline, snapshot):
    # The profile is isolated and unpublished to the launcher. Preserve any extra data.
    live_names = {row[0].casefold() for row in profiles.baseline_rows(root)}
    if live_names != {row[0].casefold() for row in baseline}:
        raise Refused("Files were added to or removed from the retained beta copy. Choose a new beta folder.")
    backup = no_links(root / BACKUP)
    names = {row[0].casefold() for row in snapshot}
    current = set()
    for path in backup.rglob("*"):
        no_links(path)
        relative = path.relative_to(backup).as_posix()
        current.add((relative + ("/" if path.is_dir() else "")).casefold())
    if current != names:
        raise Refused("The retained snapshot has extra or missing entries. Choose a new beta folder.")
    for rows, hashes, destination in [(baseline, data["files"], root),
                                      (snapshot, data["backup"], root / BACKUP)]:
        for name, _, _, _ in rows:
            if name.endswith("/"):
                if not no_links(destination / name).is_dir():
                    raise Refused("A backup folder is missing. Choose a new beta folder.")
                continue
            original, saved = contained(source, name), contained(destination, name)
            if (digest(original) != hashes[name] or digest(saved) != hashes[name] or
                    metadata_v1.capture(original) != metadata_v1.capture(saved)):
                raise Refused("A retained copy or its source has changed. Choose a new beta folder: " + name)


def stage_path(root):
    token = object_digest(str(root).casefold())[:20]
    return no_links(root.parent / (".KJA-copy-v002-" + token), writable=True)


def inspect_stage(root, identity):
    stage = stage_path(root)
    if not stage.exists():
        return None
    marker = contained(stage, STAGE)
    if not marker.is_file() or read_json(marker, 16384) != identity:
        raise Refused("An unfinished beta copy belongs to different inputs. Keep it for support and choose a new beta folder.")
    return stage


def remaining_copy_bytes(stage, baseline, snapshot):
    if stage is None:
        return sum(row[1] for row in baseline + snapshot)
    remaining = 0
    for root, rows in ((stage, baseline), (stage / BACKUP, snapshot)):
        for name, total, size, _ in rows:
            if name.endswith("/"):
                continue
            current = contained(root, name)
            if not current.exists() or current.stat().st_size != size:
                remaining += total
    return remaining


def clear_marker_temps(control):
    # write_json creates precisely these files before its durable rename.
    pattern = re.compile(r"(?:isolated-base\.json|installrisk-copy-v002\.json)\.[0-9a-f]{32}\.tmp")
    for leaf in control.iterdir():
        if pattern.fullmatch(leaf.name):
            temp = no_links(leaf, writable=True)
            if not temp.is_file():
                raise Refused("The unfinished copy has an unexpected marker temporary file.")
            temp.unlink()


def ensure_copy(source, root, identity, baseline, snapshot, *, checkpoint=None):
    """Caller holds the final-root lease. Only a verified, complete copy becomes visible."""
    existing = inspect_copy(root, identity)
    if existing is not None:
        verify_copy(source, root, existing, baseline, snapshot)
        return
    root.parent.mkdir(parents=True, exist_ok=True)
    stage = inspect_stage(root, identity)
    if stage is None:
        stage = stage_path(root)
        initial = root.parent / (".KJA-copy-init-v002-" + uuid.uuid4().hex)
        initial.mkdir()
        (initial / ".kja").mkdir()
        write_json(initial / STAGE, identity)
        publish_exclusive(initial, stage)
    pending = stage / PENDING
    files = copy_rows(source, stage, baseline, pending, checkpoint)
    backup = no_links(stage / BACKUP, writable=True)
    backup.mkdir(parents=True, exist_ok=True)
    saved = copy_rows(source, backup, snapshot, pending, checkpoint)
    if list(profiles.baseline_rows(source)) != baseline or snapshot_rows(source) != snapshot:
        raise Refused("The source folders changed while copying. Keep the games closed and review again.")
    if any(entry.name.casefold() in ("saves", "cloudsaves") for entry in stage.iterdir()):
        raise Refused("Unexpected live saves in the unfinished copy. Keep both folders and choose a new beta folder.")
    control = no_links(stage / ".kja")
    clear_marker_temps(control)
    if {entry.name for entry in control.iterdir()} - {Path(p).name for p in (STAGE, BACKUP, SEAL, BASE)}:
        raise Refused("Files were added to the unfinished copy. Keep it for support and choose a new beta folder.")
    seal = {"identity": identity, "files": files, "backup": saved}
    verify_copy(source, stage, seal, baseline, snapshot)
    base = {"schema": 1, "root": str(root), "source": str(source),
            "candidate": identity["candidate"], "files": len(files)}
    for name, data in ((BASE, base), (SEAL, seal)):
        marker = contained(stage, name, writable=True)
        if marker.exists():
            if read_json(marker) != data:
                raise Refused("The unfinished copy seal changed. Keep the copy for support.")
        else:
            write_json(marker, data, replace=True)
    profile_v1.require_games_closed()
    publish_exclusive(stage, root)


def apply_with_recovery(root, apply):
    """Reuse the parent's journal and its external-edit refusal."""
    try:
        return apply()
    except Exception as failure:
        marker = no_links(root / ".kja/update.json")
        if not marker.is_file():
            receipt = tx.current(root)
            if receipt and receipt["status"] == "COMMITTED":
                raise Refused("The beta has a committed transaction. Run Verify before Play.") from failure
            raise
        try:
            profile_v1.require_games_closed()
            outcome = tx.recover(root)["status"]
        except Exception as recovery:
            raise Refused("Setup could not recover automatically. Keep the folders and backups, close all games, and choose Recover or contact support. "
                          + str(recovery)) from failure
        if outcome == "COMMIT_FINISHED":
            raise Refused("Setup recovered a committed install. Run Verify before Play.") from failure
        raise Refused("Setup stopped and restored the beta copy. Keep the verified parts and work folder. "
                      + str(failure)) from failure


def missing_downloads(kit):
    assets = kit.spec["assets"] + kit.doc.get("packaged_assets", [])
    names = [asset["name"].casefold() for asset in assets]
    if len(names) != len(set(names)):
        raise Refused("The release lists duplicate download names.")
    return [asset for asset in assets if not contained(kit.folder, asset["name"]).is_file()]


def check_extras_space(kit, report):
    """Add absent auxiliary download bytes and keep one forecast per volume."""
    extra_names = {asset["name"].casefold() for asset in kit.doc.get("packaged_assets", [])}
    count = 0
    for asset in kit.missing_downloads():
        if asset["name"].casefold() not in extra_names:
            continue
        part = contained(kit.folder, asset["name"] + "." + asset["sha256"] + ".partial")
        present = part.stat().st_size if part.is_file() else 0
        if present > asset["bytes"]:
            raise Refused("A retained download is too large. Keep it for support and choose a fresh folder.")
        count += asset["bytes"] - present
    if count or any(not contained(kit.folder, a["name"]).is_file() for a in kit.spec["assets"]):
        volume = str(profiles.existing_volume(kit.folder))
        row = next((item for item in report if item["volume"] == volume), None)
        if row is None:
            row = {"volume": volume, "free_bytes": shutil.disk_usage(volume).free, "required_bytes": 0}
            report.append(row)
        row["required_bytes"] += count + tx.MARGIN
        row["pass"] = row["free_bytes"] >= row["required_bytes"]


def save_support(last_action, failed, review=None):
    """Write only allowlisted setup outcomes. Never attach paths, archives, saves or free-form logs."""
    appdata = os.environ.get("LOCALAPPDATA")
    if not appdata:
        raise Refused("Windows Local AppData is unavailable. Contact support with the message on screen.")
    root = local_absolute(appdata, "Local AppData") / "KotorAcademy" / "Reports"
    no_links(root, writable=True).mkdir(exist_ok=True, parents=True)
    data = {"schema": 1, "tool": "KJA Setup", "action": last_action if last_action in ACTIONS else "setup",
            "action_failed": failed is True, "windows_build": platform.version()}
    if review is not None:
        data["review_ready"] = review["status"] == "PLAN_READY"
        data["backup_files"] = review["backup_files"]
        data["volumes"] = [{key: row[key] for key in ("required_bytes", "free_bytes", "pass")}
                           for row in review["volumes"]]
    path = root / ("kja-setup-" + uuid.uuid4().hex + ".zip")
    with ZipFile(path, mode="x", compression=ZIP_DEFLATED) as archive:
        archive.writestr("setup-summary.json", json.dumps(data, indent=2))
    return path
