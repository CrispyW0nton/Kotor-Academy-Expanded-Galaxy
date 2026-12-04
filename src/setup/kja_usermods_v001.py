from __future__ import annotations

import argparse
import configparser
import contextlib
import ctypes
import gzip
import hashlib
import io
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import threading
import uuid
import zipfile

from dataclasses import dataclass, field
from datetime import datetime, timezone
from pathlib import Path, PurePosixPath


CAMPAIGNS = {"k2": "game", "k1": "k1game"}
FOLDERS = {name.lower(): name for name in (
    "Override", "Modules", "StreamMusic", "StreamSounds", "StreamVoice", "Movies", "lips",
)}
TEXTURES = {".tga", ".tpc", ".txi", ".dds"}
AUDIO = {".wav", ".mp3"}
MOVIES = {".bik", ".bik2"}
CAPSULES = {".mod", ".erf", ".rim"}
GFF = {".gff", ".utc", ".utp", ".uti", ".utd", ".ute", ".utm", ".utw", ".uts",
       ".utt", ".dlg", ".jrl", ".ifo", ".are", ".git", ".fac", ".gui", ".itp", ".pth"}
PROTECTED = GFF | CAPSULES | {".2da", ".tlk", ".ncs", ".ssf"}
RESOURCES = TEXTURES | AUDIO | MOVIES | PROTECTED | {
    ".mdl", ".mdx", ".lyt", ".vis", ".lip", ".wok", ".pwk", ".dwk",
}
DOCS = {".txt", ".rtf", ".md", ".pdf", ".jpg", ".jpeg", ".png", ".gif", ".html", ".url"}
BASE_TLK = {"dialog.tlk", "dialogf.tlk"}
SHA = re.compile(r"[0-9a-f]{64}")
REQUIRED = re.compile(r"required[0-9]*")
STORE = ".kja-mods"
MANIFEST = ".kja-setup/manifest.json.gz"
RECEIPT = ".kja-setup/installed.json"
SELECTION = ".kja-setup/selection.json"
LAUNCHER_MARKER = "game/.kja/state/mods_aware.json"
LAUNCHER_EXE = "game/.kja/runtime/launcher/KotorAcademyExpandedGalaxy.exe"
ACTIVE = "journal/pending.json"
GAME_EXES = {"swkotor2.exe", "openjk_sp.x86_64.exe"}


class Blocked(RuntimeError):
    pass


def sha256(path: Path) -> str:
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def relative(value: str, *, dot: bool = False) -> str:
    name = str(value).replace("\\", "/")
    if dot and name == ".":
        return name
    for part in name.split("/"):
        if (not part or part in {".", ".."} or part.endswith((" ", "."))
                or any(c in '<>:"|?*' or ord(c) < 32 for c in part)
                or part.partition(".")[0].rstrip().upper() in {
                    "CON", "PRN", "AUX", "NUL", "CONIN$", "CONOUT$",
                    *(f"{device}{n}" for device in ("COM", "LPT") for n in "123456789¹²³"),
                }):
            raise Blocked(f"Unsafe file path {value!r}.")
    return name


def filename(value: str) -> str:
    name = relative(value)
    if "/" in name:
        raise Blocked(f"Expected a file name, found {value!r}.")
    return name


def checked(path: Path):
    try:
        info = path.lstat()
    except FileNotFoundError:
        return None
    if stat.S_ISLNK(info.st_mode) or getattr(info, "st_file_attributes", 0) & 0x400:
        raise Blocked(f"Linked or redirected path {path}.")
    if not (stat.S_ISDIR(info.st_mode) or stat.S_ISREG(info.st_mode)):
        raise Blocked(f"Unsupported filesystem object {path}.")
    return info


def inside(root: Path, name: str) -> Path:
    path = root
    for part in relative(name).split("/"):
        path /= part
        checked(path)
    return path


def install_location(root: Path, retail_roots=()) -> Path:
    supplied = Path(os.path.abspath(root))
    for part in (*reversed(supplied.parents), supplied):
        checked(part)
    if any(part.casefold() in {"steamapps", "gog games", "gog galaxy"}
           for part in supplied.parts):
        raise Blocked("Select the separate Kotor Academy portable install.")
    for value in retail_roots:
        if value:
            retail = Path(os.path.abspath(value)).resolve()
            if supplied.is_relative_to(retail) or retail.is_relative_to(supplied):
                raise Blocked("The selected folder overlaps a retail game folder.")
    return supplied


def digest(path: Path) -> str | None:
    info = checked(path)
    if info is None:
        return None
    if not stat.S_ISREG(info.st_mode):
        raise Blocked(f"Expected a file at {path}.")
    return sha256(path)


def atomic(path: Path, writer, *, scratch_dir: Path | None = None):
    path.parent.mkdir(parents=True, exist_ok=True)
    # Only manager-owned temporary names are written. Replacing a hardlink does not mutate its peer.
    scratch = (scratch_dir or path.parent) / f".kja-mods-{uuid.uuid4().hex}.tmp"
    try:
        with scratch.open("xb") as stream:
            writer(stream)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(scratch, path)
    finally:
        scratch.unlink(missing_ok=True)


def copy_file(source: Path, target: Path, *, scratch_dir: Path | None = None):
    with source.open("rb") as stream:
        atomic(target, lambda out: shutil.copyfileobj(stream, out), scratch_dir=scratch_dir)


def json_bytes(value) -> bytes:
    return (json.dumps(value, indent=2, ensure_ascii=False) + "\n").encode("utf-8")


def write_json(path: Path, value):
    atomic(path, lambda stream: stream.write(json_bytes(value)))


def read_json(path: Path, default=None):
    if checked(path) is None:
        return default
    return json.loads(path.read_text(encoding="utf-8-sig"))


def file_tree(root: Path):
    if checked(root) is None:
        return
    for item in sorted(root.iterdir(), key=lambda path: path.name.casefold()):
        info = checked(item)
        if stat.S_ISDIR(info.st_mode):
            yield from file_tree(item)
        else:
            yield item


def size(path: Path) -> int:
    info = checked(path)
    return info.st_size if info else 0


def ensure_space(path: Path, needed: int):
    free = shutil.disk_usage(path).free
    if needed > free:
        raise Blocked(f"Need {needed:,} bytes of free space for this operation. {free:,} bytes are available.")


def utc_id() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%d_%H%M%S_%fZ")


def running_game(root: Path) -> str | None:
    if os.name != "nt":
        proc = Path("/proc")
        if proc.is_dir():
            for item in proc.iterdir():
                if item.name.isdigit():
                    with contextlib.suppress(OSError):
                        exe = (item / "exe").resolve(strict=True)
                        if exe.name.casefold() in GAME_EXES and exe.is_relative_to(root):
                            return exe.name
        return None

    from ctypes import wintypes as w

    class Entry(ctypes.Structure):
        _fields_ = [("dwSize", w.DWORD), ("cntUsage", w.DWORD), ("th32ProcessID", w.DWORD),
                    ("th32DefaultHeapID", ctypes.c_size_t), ("th32ModuleID", w.DWORD),
                    ("cntThreads", w.DWORD), ("th32ParentProcessID", w.DWORD),
                    ("pcPriClassBase", w.LONG), ("dwFlags", w.DWORD), ("szExeFile", w.WCHAR * 260)]

    api = ctypes.WinDLL("kernel32", use_last_error=True)
    functions = [
        ("CreateToolhelp32Snapshot", [w.DWORD, w.DWORD], w.HANDLE),
        ("Process32FirstW", [w.HANDLE, ctypes.POINTER(Entry)], w.BOOL),
        ("Process32NextW", [w.HANDLE, ctypes.POINTER(Entry)], w.BOOL),
        ("OpenProcess", [w.DWORD, w.BOOL, w.DWORD], w.HANDLE),
        ("QueryFullProcessImageNameW", [w.HANDLE, w.DWORD, w.LPWSTR, ctypes.POINTER(w.DWORD)], w.BOOL),
        ("CloseHandle", [w.HANDLE], w.BOOL),
    ]
    for name, args, result in functions:
        function = getattr(api, name)
        function.argtypes, function.restype = args, result
    snapshot = api.CreateToolhelp32Snapshot(2, 0)
    if snapshot in (None, ctypes.c_void_p(-1).value):
        raise Blocked("Could not check for running games.")
    try:
        entry = Entry()
        entry.dwSize = ctypes.sizeof(entry)
        found = api.Process32FirstW(snapshot, ctypes.byref(entry))
        while found:
            if entry.szExeFile.casefold() in GAME_EXES:
                handle = api.OpenProcess(0x1000, False, entry.th32ProcessID)
                if not handle:
                    if ctypes.get_last_error() != 87:  # process exited after the snapshot
                        raise Blocked(f"Could not identify a running {entry.szExeFile}. Close it and try again.")
                else:
                    try:
                        buffer = ctypes.create_unicode_buffer(32768)
                        length = w.DWORD(len(buffer))
                        if not api.QueryFullProcessImageNameW(handle, 0, buffer, ctypes.byref(length)):
                            raise Blocked(f"Could not identify a running {entry.szExeFile}. Close it and try again.")
                        if Path(buffer.value).resolve().is_relative_to(root):
                            return entry.szExeFile
                    finally:
                        api.CloseHandle(handle)
            found = api.Process32NextW(snapshot, ctypes.byref(entry))
        if ctypes.get_last_error() != 18:  # ERROR_NO_MORE_FILES
            raise Blocked("Could not finish checking for running games.")
    finally:
        api.CloseHandle(snapshot)
    return None


@contextlib.contextmanager
def exclusive(path: Path):
    checked(path)
    with path.open("a+b") as file:
        file.seek(0)
        try:
            if os.name == "nt":
                import msvcrt
                msvcrt.locking(file.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(file, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError as exc:
            raise Blocked("Setup or another mod manager operation is already using this install.") from exc
        yield


@dataclass(frozen=True)
class ArchiveMember:
    name: str
    length: int
    original: str


def archive_format(path: Path) -> str:
    with path.open("rb") as stream:
        magic = stream.read(8)
    if magic.startswith((b"PK\x03\x04", b"PK\x05\x06")):
        return "zip"
    if magic.startswith(b"7z\xbc\xaf\x27\x1c"):
        return "7z"
    if magic.startswith(b"Rar!\x1a\x07"):
        return "rar"
    raise Blocked("Unsupported archive. Choose a ZIP, 7z, or RAR file.")


def seven_zip() -> str:
    # v026c: Setup keeps its own 7-Zip in <folder of KJA-Setup.exe>/tools (no 7-Zip install needed)
    own = Path(sys.executable if getattr(sys, "frozen", False) else __file__).resolve().parent / "tools" / "7z.exe"
    if own.is_file():
        return str(own)
    installed = Path(os.environ.get("ProgramFiles", r"C:\Program Files")) / "7-Zip" / "7z.exe"
    executable = str(installed) if installed.is_file() else shutil.which("7z.exe") or shutil.which("7z")
    if executable is None:
        raise Blocked("7-Zip is needed to read 7z and RAR archives.")
    return executable


def verify_members(members: list[ArchiveMember]):
    names = set()
    for member in members:
        key = member.name.casefold()
        if key in names or member.length < 0:
            raise Blocked(f"Duplicate or invalid archive member {member.name}.")
        names.add(key)
    for member in members:
        if any(str(parent).casefold() in names for parent in PurePosixPath(member.name).parents):
            raise Blocked(f"Archive uses a file as a folder at {member.name}.")


def stream_exact(stream, out, length: int):
    remaining = length
    while remaining:
        block = stream.read(min(remaining, 1024 * 1024))
        if not block:
            raise Blocked("Archive member ended before its declared size.")
        out.write(block)
        remaining -= len(block)
    if stream.read(1):
        raise Blocked("Archive member exceeds its declared size.")


def unpack(archive: Path, target: Path):
    # 7-Zip emits member bytes to stdout. It never chooses a filesystem write path.
    archive_type = archive_format(archive)
    if archive_type == "zip":
        with zipfile.ZipFile(archive) as package:
            members = []
            for info in package.infolist():
                name = relative(info.orig_filename.rstrip("/"))
                mode = stat.S_IFMT(info.external_attr >> 16)
                if mode not in (0, stat.S_IFREG, stat.S_IFDIR) or info.flag_bits & 1:
                    raise Blocked(f"Linked or encrypted archive member {name}.")
                if not info.is_dir():
                    members.append(ArchiveMember(name, info.file_size, info.filename))
            verify_members(members)
            ensure_space(target, sum(member.length for member in members))
            for member in members:
                with package.open(member.original) as stream:
                    atomic(inside(target, member.name), lambda out: stream_exact(stream, out, member.length))
        return

    prefix = [seven_zip(), "-sccUTF-8", "-y", "-spd"]
    listing = subprocess.run([*prefix, "l", "-slt", "-ba", "--", str(archive)],
                             stdin=subprocess.DEVNULL, capture_output=True, timeout=120)
    if listing.returncode != 0:
        raise Blocked(f"Could not list {archive_type.upper()} archive (7-Zip code {listing.returncode}).")
    members = []
    for record in listing.stdout.decode("utf-8").strip("\r\n").replace("\r\n", "\n").split("\n\n"):
        if not record:
            continue
        fields = {}
        for line in record.splitlines():
            key, sep, value = line.partition(" = ")
            if not sep or key in fields:
                raise Blocked("Ambiguous 7-Zip member listing.")
            fields[key] = value
        name = relative(fields["Path"].rstrip("/\\"))
        attributes = fields.get("Attributes", "")
        if (fields.get("Encrypted") != "-" or fields.get("Anti") == "+"
                or any("link" in key.casefold() for key in fields)
                or re.search(r"(?:^|\s)l[rwx-]{9}", attributes)):
            raise Blocked(f"Linked, encrypted, or unsupported archive member {name}.")
        if fields.get("Folder") == "+" or attributes.startswith("D"):
            continue
        members.append(ArchiveMember(name, int(fields["Size"]), fields["Path"]))
    verify_members(members)
    ensure_space(target, sum(member.length for member in members))
    for member in members:
        with subprocess.Popen([*prefix, "x", "-so", "--", str(archive), member.original],
                              stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                              stderr=subprocess.DEVNULL) as process:
            deadline = threading.Timer(120, process.kill)
            deadline.start()
            try:
                atomic(inside(target, member.name), lambda out: stream_exact(process.stdout, out, member.length))
                if process.wait(timeout=120):
                    raise Blocked(f"7-Zip could not extract {member.name}.")
            except BaseException:
                process.kill()
                raise
            finally:
                deadline.cancel()


def managed_path(name: str) -> bool:
    parts = relative(name).casefold().split("/")
    return parts[0] in CAMPAIGNS.values() and (
        (len(parts) >= 3 and parts[1] in FOLDERS)
        or (len(parts) == 2 and parts[1] in BASE_TLK)
    )


def loose_target(path: str) -> tuple[str, int] | None:
    parts = relative(path).split("/")
    leaf = parts[-1]
    ext = PurePosixPath(leaf).suffix.casefold()
    if parts[0] == "__MACOSX" or leaf.startswith(".") or ext in DOCS:
        return None
    if ext not in RESOURCES:
        raise Blocked(f"Unsupported loose file {path}.")
    for i, part in enumerate(parts[:-1]):
        if part.casefold() in FOLDERS:
            folder = FOLDERS[part.casefold()]
            tail = "/".join(parts[i + 1:])
            if folder == "Modules" and ext not in CAPSULES:
                raise Blocked(f"Unsupported loose module file {path}.")
            if folder in {"StreamMusic", "StreamSounds", "StreamVoice"} and ext not in AUDIO:
                raise Blocked(f"Unsupported streamed audio file {path}.")
            if folder == "Movies" and ext not in MOVIES or folder == "lips" and ext not in {".lip", ".mod"}:
                raise Blocked(f"Unsupported file for {folder}: {path}.")
            tier = 0 if ext in TEXTURES | AUDIO | MOVIES else 1
            return f"{folder}/{tail.lower()}", tier
    if ext in AUDIO:
        raise Blocked(f"Sound {path} needs an Override, StreamMusic, StreamSounds, or StreamVoice folder.")
    if ext == ".tlk":
        if leaf.casefold() not in BASE_TLK:
            raise Blocked(f"Unrecognized loose talk table {path}.")
        return leaf.lower(), 1
    folder = "Modules" if ext in CAPSULES else "Movies" if ext in MOVIES else "lips" if ext == ".lip" else "Override"
    return f"{folder}/{leaf.lower()}", 0 if ext in TEXTURES | MOVIES else 1


@dataclass
class Package:
    kind: str = "unknown"
    reason: str = ""
    tier: int = 1
    loose: dict[str, Path] = field(default_factory=dict)
    options: list[tuple[str, Path]] = field(default_factory=list)


def inspect_package(folder: Path, adopted: bool = False) -> Package:
    files = {p.relative_to(folder).as_posix(): p for p in file_tree(folder)}
    folded = {name.casefold(): file for name, file in files.items()}
    patch_data = {file.parent for name, file in files.items()
                  if name.casefold().endswith(("/tslpatchdata/changes.ini", "/tslpatchdata/namespaces.ini"))
                  or name.casefold() in {"tslpatchdata/changes.ini", "tslpatchdata/namespaces.ini"}}
    if len(patch_data) > 1 and not adopted:
        return Package(reason="Multiple TSLPatcher packages found. Add each package separately.")
    if patch_data and not adopted:
        try:
            from pykotor.tslpatcher.reader import NamespaceReader

            data = patch_data.pop()
            outside = [name for name, file in files.items()
                       if not file.is_relative_to(data) and file.suffix.casefold() in RESOURCES]
            if outside:
                raise Blocked(f"Manual install payload outside tslpatchdata at {outside[0]}. Add it separately.")
            base = data.relative_to(folder).as_posix().casefold()
            namespaces = folded.get(f"{base}/namespaces.ini")
            if namespaces is None:
                return Package("tslpatcher", tier=2, options=[("Default", folded[f"{base}/changes.ini"])])
            options = []
            for namespace in NamespaceReader.from_filepath(namespaces):
                config = filename(namespace.ini_filename)
                option_path = relative(str(namespace.data_folderpath), dot=True)
                relative_config = f"{base}/{config}" if option_path == "." else f"{base}/{option_path}/{config}"
                # HoloPatcher DataPath is relative to tslpatchdata.
                changes = folded.get(relative_config.casefold())
                if changes is None:
                    raise Blocked(f"Missing option configuration {relative_config}.")
                options.append((namespace.name or namespace.namespace_id, changes))
            if not options:
                raise Blocked("No install options are defined in namespaces.ini.")
            return Package("tslpatcher", tier=2, options=options)
        except Exception as exc:
            return Package(reason=f"Invalid TSLPatcher options. {exc}")

    try:
        loose, tier = {}, 0
        for name, file in files.items():
            mapped = (name, 0 if file.suffix.casefold() in TEXTURES | AUDIO | MOVIES else 1) if adopted else loose_target(name)
            if mapped:
                output, rank = mapped
                if output.casefold() in loose:
                    raise Blocked(f"Multiple archive members map to {output}.")
                loose[output.casefold()] = file
                tier = max(tier, rank)
        if loose:
            return Package("loose", tier=tier, loose=loose)
        return Package(reason="No supported game resources were found in the archive.")
    except Blocked as exc:
        return Package(reason=str(exc))


def patcher_config(changes: Path, campaign: str):
    from pykotor.tools.encoding import decode_bytes_with_fallbacks
    from pykotor.tools.path import CaseAwarePath
    from pykotor.tslpatcher.config import PatcherConfig
    from pykotor.tslpatcher.logger import PatchLogger

    source = decode_bytes_with_fallbacks(changes.read_bytes())
    ini = configparser.ConfigParser(interpolation=None, delimiters=("=",),
                                    inline_comment_prefixes=(";", "#"))
    ini.read_string(source)
    sections = {section.casefold(): section for section in ini.sections()}
    if ini.defaults() or len(sections) != len(ini.sections()):
        raise Blocked("Ambiguous INI sections or inherited defaults.")
    roots = {"settings", "installlist", "tlklist", "2dalist", "gfflist", "ssflist"}
    supported_settings = {"windowcaption", "confirmmessage", "saveprocessedscripts", "loglevel",
                          "lookupgamenumber", "ignoreextensions", "installername", "installerdate",
                          "installergame", "plaintextrtf"}
    settings = ini[sections["settings"]] if "settings" in sections else {}
    for option in settings:
        if option not in supported_settings and not re.fullmatch(r"required(?:msg)?[0-9]*", option):
            raise Blocked(f"Unsupported TSLPatcher setting {option}.")
    game_hint = settings.get("lookupgamenumber") or settings.get("installergame")
    if game_hint is not None and game_hint != campaign[-1]:
        raise Blocked(f"The archive targets KOTOR {game_hint}. Choose the matching campaign.")
    if settings.get("ignoreextensions") not in (None, "", "0") or settings.get("saveprocessedscripts", "0") != "0":
        raise Blocked("This patcher changes extension handling or saves processed scripts.")

    reached = roots & sections.keys()
    queue = list(reached)
    while queue:
        section = queue.pop()
        if section in {"settings", "tlklist", "2dalist", "gfflist", "ssflist"}:
            references = ini[sections[section]].values()
        elif section == "installlist":
            references = ini[sections[section]].keys()
        else:
            references = ini[sections[section]].values()
        for ref in references:
            key = ref.strip().casefold()
            if key in sections and key not in reached:
                reached.add(key)
                queue.append(key)
    unsupported = (sections.keys() - reached) | (sections.keys() & {
        "compilelist", "hacklist", "deletelist", "executelist", "runlist",
    })
    if unsupported:
        raise Blocked(f"Unsupported or unreferenced patcher section [{sections[min(unsupported)]}].")
    path_keys = {"!defaultdestination", "!destination", "!defaultsourcefolder", "!sourcefolder",
                 "!sourcefile", "!sourcefilef", "!saveas", "!filename"}
    for section in ini.sections():
        for key, value in ini[section].items():
            if key in path_keys:
                relative(value, dot=key.endswith(("destination", "folder")))
    config, logger, output = PatcherConfig(), PatchLogger(), io.StringIO()
    with contextlib.redirect_stdout(output), contextlib.redirect_stderr(output):
        config.load(source, CaseAwarePath(changes.parent), logger, CaseAwarePath(changes.parent))
    patcher_diagnostics(logger)
    if config.patches_ncs or config.patches_nss:
        raise Blocked("Script compile and binary hack operations require manual review.")
    return config


def patcher_diagnostics(logger):
    messages = [log.message.strip() for log in [*logger.errors, *logger.warnings]
                if log.message.strip() != "[Settings] section missing from ini."]
    if messages:
        raise Blocked("HoloPatcher reported: " + " ".join(messages[:4]))


@dataclass
class PreparedMod:
    row: dict
    package: Package
    changes: Path | None = None
    config: object | None = None
    writes: set[str] = field(default_factory=set)
    reads: set[str] = field(default_factory=set)
    required: set[str] = field(default_factory=set)

    @property
    def id(self):
        return self.row["id"]

    @property
    def campaign(self):
        return CAMPAIGNS[self.row["campaign"]]

    @property
    def name(self):
        return self.row["name"]


def patch_list(config):
    return [*config.install_list, *([config.patches_tlk] if config.patches_tlk.modifiers else []),
            *config.patches_2da, *config.patches_gff, *config.patches_ssf]


def patch_destination(campaign: str, patch) -> tuple[str, bool]:
    folder = relative(patch.destination, dot=True)
    target = filename(patch.saveas)
    is_capsule = PurePosixPath(folder).suffix.casefold() in CAPSULES
    local = folder if is_capsule else target if folder == "." else f"{folder}/{target}"
    destination = f"{campaign}/{local}".casefold()
    if not managed_path(destination) or PurePosixPath(local).suffix.casefold() not in RESOURCES:
        raise Blocked(f"Unsupported TSLPatcher destination {destination}.")
    return destination, is_capsule


@dataclass
class Release:
    index_sha256: str
    rows_sha256: str
    files: dict[str, tuple[str, int, str]]
    retail: dict[str, str]
    launcher_aware: bool

    @classmethod
    def load(cls, root: Path):
        receipt_path, manifest_path = inside(root, RECEIPT), inside(root, MANIFEST)
        receipt = read_json(receipt_path)
        if not isinstance(receipt, dict) or not receipt or checked(manifest_path) is None:
            raise Blocked(f"Choose a KJA portable install containing {RECEIPT} and {MANIFEST}.")
        marker_path = inside(root, LAUNCHER_MARKER)
        marker = read_json(marker_path, {})
        executable = inside(root, LAUNCHER_EXE)
        executable_info = checked(executable)
        if marker and (executable_info is None or marker_path.stat().st_mtime_ns < executable_info.st_mtime_ns):
            marker = {}
        return cls.from_manifest(manifest_path, receipt, marker)

    @classmethod
    def from_manifest(cls, manifest_path: Path, receipt=None, marker=None):
        with gzip.open(manifest_path, "rt", encoding="utf-8") as stream:
            manifest = json.load(stream)
        if (manifest.get("schema") != "kja.direct.manifest.v1" or manifest.get("layout") != "portable"
                or not isinstance(manifest.get("files"), list)):
            raise Blocked("The installed release requires a portable manifest with file rows.")
        files = {}
        for row in manifest["files"]:
            if isinstance(row, dict):
                name, length, checksum = row["path"], row["bytes"], row["sha256"]
            else:
                name, length, checksum = row
            name = relative(name)
            key = name.casefold()
            if key in files or type(length) is not int or length < 0 or not SHA.fullmatch(checksum):
                raise Blocked(f"Invalid or duplicate release file row {name}.")
            files[key] = (name, length, checksum)
        if not any(managed_path(name) for name in files):
            raise Blocked("The release manifest has no KJA campaign files.")
        rows = hashlib.sha256()
        for name, _, checksum in sorted(files.values()):
            rows.update(f"{name}\t{checksum}\n".encode())
        rows_sha = rows.hexdigest()
        index = manifest.get("release_index")
        if receipt is not None:
            index = receipt.get("index_sha256")
            if (not isinstance(index, str) or not SHA.fullmatch(index)
                    or receipt.get("manifest_sha256") != rows_sha
                    or receipt.get("candidate") != manifest.get("candidate")
                    or receipt.get("files") != len(files)
                    or manifest.get("release_index", index) != index):
                raise Blocked("The release manifest does not match the installed receipt. Finish Setup or Repair first.")
        if index is None:
            index = sha256(manifest_path)
        retail = {}
        for key, value in manifest.get("retail_sha256", {}).items():
            normalized = relative(key).casefold()
            if normalized not in files or normalized in retail or not SHA.fullmatch(value):
                raise Blocked(f"Invalid retail provenance for {key}.")
            retail[normalized] = value
        if not manifest.get("retail_sha256"):
            # v026d: R = the player's own retail file, M = a resource copied out of a retail container: retail by construction
            sources = manifest.get("sources") if isinstance(manifest.get("sources"), dict) else {}
            for key, (name, length, checksum) in files.items():
                kind = sources.get(checksum)
                if isinstance(kind, list) and kind and kind[0] in ("R", "M"):
                    retail[key] = checksum
        capability = (receipt or {}).get("mods_aware")
        marker_value = (marker or {}).get("mods_aware")
        marker_valid = ((marker or {}).get("index_sha256", index) == index
                        and type(marker_value) is int and marker_value >= 1)
        return cls(index, rows_sha, files, retail, marker_valid or type(capability) is int and capability >= 1)


class Manager:
    def __init__(self, root: Path, *, before_write=None):
        supplied = install_location(root)
        self.root = supplied.resolve(strict=True)
        self.store = inside(self.root, STORE)
        self.before_write = before_write
        retail_roots = read_json(inside(self.root, SELECTION), {})
        install_location(self.root, (retail_roots.get(key) for key in ("k1", "k2", "ja", "swtor")))

    def path(self, name: str) -> Path:
        return inside(self.root, name)

    def state(self, name: str) -> Path:
        return self.path(f"{STORE}/{name}")

    def stopped(self):
        process = running_game(self.root)
        if process:
            raise Blocked(f"Close {process} from this KJA install before changing its files.")

    def update_idle(self):
        if checked(self.path("game/.kja/update.json")) is not None:
            raise Blocked("Finish or recover the pending launcher update before changing player mods.")

    @contextlib.contextmanager
    def locked(self, *, initial_release: Release | None = None):
        if initial_release is None and checked(self.path(RECEIPT)) is None:
            raise Blocked(f"Choose a KJA portable install containing {RECEIPT} and {MANIFEST}.")
        self.store.mkdir(exist_ok=True)
        with exclusive(self.state("lock")):
            self.release = initial_release or Release.load(self.root)
            self.initial_release = initial_release is not None
            if self.state(ACTIVE).is_file():
                self.stopped()
                self.rollback()
            self.clean_scratch()
            self.mods = read_json(self.state("mods.json"), [])
            self.ledger = read_json(self.state("ledger.json"), {
                "release_index_sha256": self.release.index_sha256, "manifest_rows_sha256": self.release.rows_sha256,
                "paths": {}, "created_dirs": [],
            })
            self.validate_state()
            yield

    @contextlib.contextmanager
    def workspace(self):
        path = self.state(f"work-{uuid.uuid4().hex}")
        path.mkdir()
        try:
            write_json(path / ".manager-owned.json", {"kind": "mod-work-v001"})
            yield path
        finally:
            shutil.rmtree(path)

    def clean_scratch(self):
        for path in self.store.iterdir():
            if re.fullmatch(r"work-[0-9a-f]{32}", path.name) and checked(path) and path.is_dir():
                owner = inside(path, ".manager-owned.json")
                if read_json(owner) == {"kind": "mod-work-v001"}:
                    shutil.rmtree(path)

    def validate_state(self):
        ids = set()
        for row in self.mods:
            mod_id = row["id"]
            if (not re.fullmatch(r"[0-9a-f]{32}", mod_id) or mod_id in ids
                    or row["campaign"] not in CAMPAIGNS or not SHA.fullmatch(row["archive_sha256"])
                    or type(row["option"]) is not int or row["option"] < 1
                    or type(row["enabled"]) is not bool):
                raise Blocked("Invalid mod registry. Restore mods.json from the installation backup.")
            ids.add(mod_id)
        if not SHA.fullmatch(self.ledger["release_index_sha256"]):
            raise Blocked("The mod ledger has an invalid release index hash.")
        for key, entry in self.ledger["paths"].items():
            if (not managed_path(entry["path"]) or key != entry["path"].casefold()
                    or any(v is not None and not SHA.fullmatch(v)
                           for v in (entry["baseline_sha256"], entry["final_sha256"]))):
                raise Blocked("The mod ledger contains an invalid path or hash.")
        for directory in self.ledger["created_dirs"]:
            if not managed_path(f"{directory}/placeholder"):
                raise Blocked("The mod ledger lists a directory outside the managed folders.")

    def write_mods(self):
        write_json(self.state("mods.json"), self.mods)

    def _entry(self, name: str):
        return self.ledger["paths"].get(name.casefold())

    def display_path(self, key: str) -> str:
        if key in self.release.files:
            return self.release.files[key][0]
        if entry := self._entry(key):
            return entry["path"]
        parts = key.split("/")
        if len(parts) >= 3:
            parts[1] = FOLDERS[parts[1].casefold()]
        return "/".join(parts)

    def foreign(self, extra_names=()) -> list[dict]:
        rows = []
        seen = set()
        extras = set(extra_names)
        for campaign in CAMPAIGNS.values():
            root = self.path(campaign)
            if not root.is_dir():
                continue
            for child in root.iterdir():
                if child.name.casefold() in FOLDERS:
                    paths = file_tree(child)
                elif child.name.casefold() in BASE_TLK:
                    paths = (child,)
                else:
                    continue
                for file in paths:
                    name = relative(file.relative_to(self.root).as_posix())
                    key = name.casefold()
                    if key in seen:
                        raise Blocked(f"Case-insensitive game path collision at {name}.")
                    seen.add(key)
                    if key not in self.release.files and key not in self.ledger["paths"] and key not in extras:
                        rows.append({"path": name, "bytes": size(file)})
        return sorted(rows, key=lambda row: row["path"].casefold())

    def assert_release(self):
        if self.ledger["paths"] and (self.ledger["release_index_sha256"] != self.release.index_sha256
                                    or self.ledger.get("manifest_rows_sha256") != self.release.rows_sha256):
            raise Blocked("The launcher changed the release while player mods were applied. Restore the prior release before unapplying mods.")

    def inspect_all(self, work: Path, plan: dict) -> list[PreparedMod]:
        result = []
        for row in self.mods:
            if not row["enabled"]:
                continue
            folder = work / row["id"]
            folder.mkdir()
            try:
                archive = self.state(f"archives/{row['archive_sha256']}")
                if digest(archive) != row["archive_sha256"]:
                    raise Blocked("The stored archive is missing or its hash changed.")
                unpack(archive, folder)
                package = inspect_package(folder, row.get("adopted", False))
                if package.kind == "unknown":
                    raise Blocked(package.reason)
                item = PreparedMod(row, package)
                self.prepare_mod(item)
                result.append(item)
            except Exception as exc:
                plan["blocked"].append({"id": row["id"], "name": row["name"], "reason": str(exc)})
        return result

    def prepare_mod(self, item: PreparedMod):
        if item.package.kind == "loose":
            for path in item.package.loose:
                key = f"{item.campaign}/{path}".casefold()
                if not managed_path(key) or PurePosixPath(key).suffix.casefold() not in RESOURCES:
                    raise Blocked(f"Unsupported loose destination {key}.")
                self.guard_replacement(key)
                item.writes.add(key)
            return
        chosen = item.row["option"] - 1
        if chosen >= len(item.package.options):
            raise Blocked("Choose an available install option.")
        item.changes = item.package.options[chosen][1]
        item.config = patcher_config(item.changes, item.row["campaign"])
        config = item.config
        for group in config.required_files:
            for requirement in group:
                item.required.add(f"{item.campaign}/override/{filename(requirement).casefold()}")
        patches = patch_list(config)
        if not patches:
            raise Blocked("The selected option contains no supported patch operations.")
        for patch in patches:
            key, is_capsule = patch_destination(item.campaign, patch)
            relative(patch.sourcefolder, dot=True)
            filename(patch.sourcefile)
            item.writes.add(key)
            if patch.replace_file and not is_capsule:
                self.guard_replacement(key)
            if is_capsule:
                shadow = f"{item.campaign}/override/{patch.saveas.casefold()}"
                item.reads.add(shadow)
                if patch.override_type == "rename":
                    # Rename creates a variable new target. Validate that name against the observed stage after patching.
                    item.writes.add(shadow)
                    prefix = f"{item.campaign}/override/old_{PurePosixPath(patch.saveas).stem.casefold()}"
                    item.reads.update(name for name in (*self.release.files, *self.ledger["paths"])
                                      if name.startswith(prefix) and managed_path(name))
                if PurePosixPath(key).suffix == ".rim":
                    item.reads.add(f"{item.campaign}/modules/{PurePosixPath(key).stem}.mod")
            if patch.override_type not in {"rename", "ignore", "warn", ""}:
                raise Blocked(f"Unsupported Override handling for {patch.saveas}.")
        for patch in config.patches_tlk.modifiers:
            if patch.tlk_filepath is not None:
                if not Path(patch.tlk_filepath).resolve().is_relative_to(item.changes.parent.resolve()):
                    raise Blocked("A talk-table source points outside tslpatchdata.")
        if config.patches_tlk.modifiers:
            filename(config.patches_tlk.sourcefile_f)
            female = f"{item.campaign}/dialogf.tlk"
            item.reads.add(female)
            if female in self.release.files or self._entry(female):
                item.writes.add(female)

    def guard_replacement(self, key: str):
        if PurePosixPath(key).suffix not in PROTECTED:
            return
        row = self.release.files.get(key)
        if row is None:
            raise Blocked(f"Cannot verify whether {self.display_path(key)} would shadow Kotor Academy resources. Use a TSLPatcher version.")
        if row[2] != self.release.retail.get(key):
            name = row[0]
            if key in self.release.retail:
                raise Blocked(f"would discard Kotor Academy changes to {name}; use a TSLPatcher version")
            raise Blocked(f"Replacing {name} would discard Kotor Academy changes if it differs from retail. Retail provenance is unavailable. Use a TSLPatcher version.")

    def baseline(self, key: str) -> tuple[Path | None, str | None, str | None]:
        current = self.path(self.display_path(key))
        live_sha = digest(current)
        row = self.release.files.get(key)
        wanted = row[2] if row is not None else None
        entry = self._entry(key)
        if entry is None:
            if live_sha != wanted or row is not None and size(current) != row[1]:
                raise Blocked(f"{self.display_path(key)} does not match the release manifest. Run Repair before applying mods.")
            return (current if wanted else None), wanted, live_sha
        if entry["baseline_sha256"] != wanted:
            raise Blocked(f"The ledger baseline does not match the release for {entry['path']}.")
        if live_sha != entry["final_sha256"]:
            raise Blocked(f"{entry['path']} changed outside the mod manager. Restore the applied version before rebuilding.")
        if wanted is None:
            return None, None, live_sha
        original = self.state(f"baseline/{wanted}")
        if digest(original) != wanted or size(original) != row[1]:
            raise Blocked(f"The original copy of {entry['path']} is missing or damaged.")
        return original, wanted, live_sha

    def order(self, items: list[PreparedMod], plan: dict) -> list[PreparedMod]:
        pending = sorted(items, key=lambda item: item.package.tier)
        ready_paths = {key for key in self.release.files if managed_path(key)}
        result = []
        while pending:
            tier = pending[0].package.tier
            candidates = [item for item in pending if item.package.tier == tier]
            ready = next((item for item in candidates if item.required <= ready_paths), None)
            if ready is None:
                for item in candidates:
                    missing = ", ".join(sorted(item.required - ready_paths))
                    hints = " ".join(item.config.required_messages)
                    plan["blocked"].append({"id": item.id, "name": item.name,
                                            "reason": f"Required Override files are missing or have no earlier provider: {missing}. {hints}".strip()})
                    pending.remove(item)
                continue
            result.append(ready)
            ready_paths.update(ready.writes)
            pending.remove(ready)
        return result

    def stage_file(self, stage: Path, key: str, loaded: dict):
        if key in loaded:
            return
        source, wanted, live = self.baseline(key)
        if source is not None:
            ensure_space(self.root, size(source) * 2)
            copy_file(source, inside(stage, key))
        loaded[key] = (source, wanted, live)

    def patch(self, item: PreparedMod, stage: Path):
        from pykotor.common.misc import Game
        from pykotor.extract.capsule import Capsule
        from pykotor.extract.file import ResourceIdentifier
        from pykotor.tslpatcher.logger import PatchLogger
        from pykotor.tslpatcher.patcher import ModInstaller

        campaign = stage / item.campaign
        campaign.mkdir(exist_ok=True)
        for required in item.required:
            if not inside(stage, required).is_file():
                raise Blocked(f"Required file {required} is missing. {' '.join(item.config.required_messages)}")
        for patch in patch_list(item.config):
            key, is_capsule = patch_destination(item.campaign, patch)
            target = inside(stage, key)
            if is_capsule and not target.is_file():
                raise Blocked(f"Cannot verify the base module for {key}. This installer would build a new capsule.")
            if is_capsule and patch.replace_file:
                raise Blocked(f"Replacement of {patch.saveas} inside {key} has no verified retail predecessor.")
            if is_capsule and PurePosixPath(patch.saveas).suffix.casefold() in PROTECTED:
                member = ResourceIdentifier.from_path(patch.saveas)
                if not Capsule(target).contains(*member.unpack()):
                    raise Blocked(f"Cannot prove the base resource for {patch.saveas} inside {key}.")
            if patch in item.config.install_list and not is_capsule and not target.is_file():
                self.guard_replacement(key)
            if (patch not in item.config.install_list and not target.is_file()
                    and PurePosixPath(key).suffix in PROTECTED and not is_capsule):
                raise Blocked(f"Cannot prove which base resource the patch would edit at {key}.")
            if is_capsule:
                shadow = inside(stage, f"{item.campaign}/override/{patch.saveas.casefold()}")
                if shadow.is_file() and patch.override_type != "rename":
                    raise Blocked(f"{shadow.name} in Override would shadow the patch to {key}.")
                if shadow.is_file() and patch.override_type == "rename":
                    self.guard_replacement(f"{item.campaign}/override/{patch.saveas.casefold()}")
        log, output = PatchLogger(), io.StringIO()
        backup = item.changes.parent / f"manager-backup-{uuid.uuid4().hex}"
        writes = set()

        class StagedInstaller(ModInstaller):
            def backup(self):
                backup.mkdir(exist_ok=True)
                return type(self.mod_path)(backup), self._processed_backup_files

            def should_patch(self, patch, exists=False, capsule=None):
                allowed = super().should_patch(patch, exists, capsule)
                if allowed:
                    writes.add(patch_destination(item.campaign, patch)[0])
                return allowed

        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(output):
            installer = StagedInstaller(item.changes.parent, campaign, item.changes, log)
            installer.game = Game.K1 if item.row["campaign"] == "k1" else Game.K2
            installer._config = item.config
            installer.install()
        patcher_diagnostics(log)
        return writes

    def staged_hashes(self, stage: Path, candidates: set[str]) -> dict:
        return {key: digest(inside(stage, key)) for key in candidates}

    def stage_mod(self, item: PreparedMod, stage: Path, loaded: dict) -> dict:
        for key in sorted(item.writes | item.reads | item.required):
            self.stage_file(stage, key, loaded)
        candidates = item.writes | item.reads | item.required
        before = self.staged_hashes(stage, candidates)
        writes = item.writes
        if item.package.kind == "loose":
            for path, source in item.package.loose.items():
                key = f"{item.campaign}/{path}".casefold()
                ensure_space(self.root, size(source))
                copy_file(source, inside(stage, key))
        else:
            patch_candidates = {p.relative_to(stage).as_posix().casefold() for p in file_tree(stage / item.campaign)}
            patch_before = self.staged_hashes(stage, patch_candidates)
            writes = self.patch(item, stage)
            patch_after = {p.relative_to(stage).as_posix().casefold(): sha256(p)
                           for p in file_tree(stage / item.campaign)}
            for key in patch_before.keys() | patch_after.keys():
                if patch_before.get(key) == patch_after.get(key):
                    continue
                if key not in item.writes:
                    old_targets = {
                        f"{item.campaign}/override/old_{PurePosixPath(patch.saveas).stem.casefold()}"
                        for patch in patch_list(item.config) if patch.override_type == "rename"
                    }
                    output = str(PurePosixPath(key).with_suffix(""))
                    if before.get(key) is not None or not any(
                        re.fullmatch(re.escape(prefix) + r"(?: \([0-9]+\))?", output)
                        for prefix in old_targets
                    ):
                        raise Blocked(f"HoloPatcher changed an undeclared path {key}.")
                    if key in self.release.files or self._entry(key):
                        raise Blocked(f"HoloPatcher's renamed file conflicts with {key}.")
                    self.stage_file(stage, key, loaded)
                    before[key] = None
        observed = self.staged_hashes(stage, set(before))
        return {key: after for key, after in observed.items() if after != before[key] or key in writes}

    def build(self, work: Path, *, apply: bool = False, unapply: bool = False) -> dict:
        free = shutil.disk_usage(self.root).free
        plan = {"release_index_sha256": self.release.index_sha256, "order": [], "blocked": [],
                "conflicts": [], "changes": [], "archive_bytes": 0, "installed_delta_bytes": None,
                "free_bytes": free, "required_free_bytes": 0, "launcher_mods_aware": self.release.launcher_aware}
        plan["archive_bytes"] = sum(size(self.state(f"archives/{sha}")) for sha in
                                    {row["archive_sha256"] for row in self.mods if row["enabled"]})
        try:
            self.assert_release()
            if apply:
                self.stopped()
                self.update_idle()
            if not unapply:
                if not self.release.launcher_aware:
                    plan["blocked"].append({"reason": "Mods can be applied once Kotor Academy is updated to v0.2.5 or newer: open the launcher and press Check for Updates, then start the launcher once."})
                foreign = self.foreign()
                if foreign:
                    plan["blocked"].append({"reason": f"{len(foreign)} foreign file(s) found. Move them aside or adopt them before applying mods.",
                                            "paths": [row["path"] for row in foreign]})
            stage = work / "stage"
            stage.mkdir()
            loaded, owners = {}, {}
            for key in sorted(self.ledger["paths"]):
                self.stage_file(stage, key, loaded)
            if not unapply:
                items = self.inspect_all(work, plan)
                if not plan["blocked"]:
                    for campaign in sorted({item.campaign for item in items}):
                        key = f"{campaign}/dialog.tlk"
                        if key not in self.release.files:
                            raise Blocked(f"The release has no verified talk table for {campaign}.")
                        self.baseline(key)
                    for item in self.order(items, plan):
                        plan["order"].append(item.id)
                        try:
                            observed = self.stage_mod(item, stage, loaded)
                            for key, checksum in sorted(observed.items()):
                                chain = owners.setdefault(key, [])
                                if chain:
                                    plan["conflicts"].append({
                                        "path": self.display_path(key), "previous": chain[-1]["name"],
                                        "later": item.name,
                                        "resolution": "later file wins" if item.package.kind == "loose" else "HoloPatcher composes on the earlier result",
                                    })
                                chain.append({"id": item.id, "name": item.name, "sha256": checksum})
                        except Exception as exc:
                            plan["blocked"].append({"id": item.id, "name": item.name, "reason": str(exc)})
                            break
        except (Blocked, OSError, ValueError, KeyError) as exc:
            plan["blocked"].append({"reason": str(exc)})
        if plan["blocked"]:
            return plan

        files = {}
        needed = 0
        delta = 0
        writes = {}
        expected = {}
        new_dirs = set()
        baselines = {}
        for key, (original, base_sha, live_sha) in sorted(loaded.items()):
            staged = inside(stage, key)
            final_sha = digest(staged)
            path = self.display_path(key)
            chain = owners.get(key, [])
            if chain:
                files[key] = {"path": path, "baseline_sha256": base_sha, "owner_chain": chain,
                              "final_sha256": final_sha}
                if base_sha:
                    baselines[base_sha] = original
            baseline_size = size(original) if original is not None else 0
            delta += size(staged) - baseline_size
            if live_sha != final_sha:
                current = self.path(path)
                needed += size(current) + size(staged)
                writes[path] = staged if final_sha is not None else None
                expected[path] = live_sha
                plan["changes"].append({"path": path, "before": live_sha, "after": final_sha})
            if final_sha is not None:
                for parent in PurePosixPath(path).parents:
                    name = str(parent)
                    if name.casefold() in CAMPAIGNS.values() or name == ".":
                        break
                    if name in self.ledger["created_dirs"] or not self.path(name).exists():
                        new_dirs.add(name)

        retained_dirs = {directory for directory in new_dirs
                         if any(entry["path"].casefold().startswith(directory.casefold() + "/")
                                and entry["final_sha256"] is not None for entry in files.values())}
        next_ledger = {"release_index_sha256": self.release.index_sha256,
                       "manifest_rows_sha256": self.release.rows_sha256, "paths": files,
                       "created_dirs": sorted(retained_dirs)}
        needed += 2 * sum(size(source) for sha, source in baselines.items()
                          if checked(self.state(f"baseline/{sha}")) is None)
        needed += len(json_bytes(next_ledger)) + size(self.state("ledger.json"))
        plan["installed_delta_bytes"] = delta
        plan["required_free_bytes"] = needed
        plan["free_bytes_after_staging"] = shutil.disk_usage(self.root).free
        if needed > plan["free_bytes_after_staging"]:
            plan["blocked"].append({"reason": f"Need {needed:,} bytes for the staged commit and rollback. Free space is {plan['free_bytes_after_staging']:,} bytes."})
            return plan
        if apply:
            for sha, source in baselines.items():
                backup = self.state(f"baseline/{sha}")
                existing = digest(backup)
                if existing is None:
                    if digest(source) != sha:
                        raise Blocked("A release file changed while preparing its original copy.")
                    staged_seed = work / "seed" / sha
                    copy_file(source, staged_seed)
                    if digest(staged_seed) != sha:
                        raise Blocked("A release file changed while staging its original copy.")
                    writes[f"{STORE}/baseline/{sha}"] = staged_seed
                    expected[f"{STORE}/baseline/{sha}"] = None
                elif existing != sha:
                    raise Blocked("A stored baseline copy is damaged.")
            if self.ledger["release_index_sha256"] != self.release.index_sha256:
                self.prune_baseline()
            removable = set(self.ledger["created_dirs"]) - retained_dirs
            writes[f"{STORE}/ledger.json"] = json_bytes(next_ledger)
            self.transact(writes, expected, remove_dirs=removable)
            self.ledger = next_ledger
            plan["applied"] = not unapply
        return plan

    def prune_baseline(self):
        live_hashes = {row[2] for row in self.release.files.values()}
        if self.state("baseline").is_dir():
            for path in self.state("baseline").iterdir():
                if SHA.fullmatch(path.name) and path.name not in live_hashes:
                    checked(path)
                    path.unlink()

    def journal_target(self, name: str) -> Path:
        if not (managed_path(name) or name in {f"{STORE}/ledger.json", f"{STORE}/mods.json"}
                or name.startswith(f"{STORE}/baseline/") and SHA.fullmatch(name.rsplit("/", 1)[1])
                and name.count("/") == 2
                or name.startswith(f"{STORE}/aside/")):
            raise Blocked(f"Journal path is outside the managed scope: {name}.")
        return self.path(name)

    def journal_dir(self, name: str) -> Path:
        if not (managed_path(f"{name}/placeholder")
                or name == f"{STORE}/baseline"
                or name == f"{STORE}/aside" or name.startswith(f"{STORE}/aside/")):
            raise Blocked(f"Journal directory is outside the managed scope: {name}.")
        return self.path(name)

    def remove_empty(self, directories):
        for name in sorted(directories, key=lambda path: (-path.count("/"), path.casefold())):
            path = self.journal_dir(name)
            if path.is_dir() and not any(path.iterdir()):
                path.rmdir()

    def transact(self, writes: dict, expected: dict | None = None, *, remove_dirs=()):
        self.stopped()
        expected = expected or {}
        if not self.initial_release:
            current = Release.load(self.root)
            if (current.index_sha256, current.rows_sha256) != (self.release.index_sha256, self.release.rows_sha256):
                raise Blocked("The installed release changed during planning. Run the command again.")
        token = uuid.uuid4().hex
        blobs = self.state(f"journal/{token}")
        blobs.mkdir(parents=True)
        marker = self.state(ACTIVE)
        pending = {"id": token, "files": [], "created_dirs": [], "remove_dirs": []}
        try:
            new_dirs = set()
            for i, (name, src) in enumerate(writes.items()):
                path = self.journal_target(name)
                before = digest(path)
                if name in expected and before != expected[name]:
                    raise Blocked(f"{name} changed before the operation could start.")
                if before:
                    copy_file(path, blobs / str(i))
                    if digest(blobs / str(i)) != before:
                        raise Blocked(f"{name} changed while making its rollback copy.")
                after = (hashlib.sha256(src).hexdigest() if isinstance(src, bytes)
                         else digest(src) if src is not None else None)
                if src is not None and after is None:
                    raise Blocked(f"The staged write for {name} is missing.")
                pending["files"].append({"path": name, "before": before, "after": after})
                if src is not None:
                    for parent in PurePosixPath(name).parents:
                        if str(parent) in (".", STORE, *CAMPAIGNS.values()):
                            break
                        if not self.journal_dir(str(parent)).exists():
                            new_dirs.add(str(parent))
            pending["created_dirs"] = sorted(new_dirs)
            pending["remove_dirs"] = sorted(name for name in remove_dirs if self.journal_dir(name).is_dir())
            write_json(marker, pending)
            self.stopped()
            for index, (name, src) in enumerate(writes.items()):
                path = self.journal_target(name)
                if self.before_write is not None:
                    self.before_write(name, index)
                if digest(path) != pending["files"][index]["before"]:
                    raise Blocked(f"{name} changed during the operation.")
                if src is None:
                    path.unlink(missing_ok=True)
                elif isinstance(src, bytes):
                    atomic(path, lambda out: out.write(src), scratch_dir=blobs)
                else:
                    copy_file(src, path, scratch_dir=blobs)
                if digest(path) != pending["files"][index]["after"]:
                    raise Blocked(f"The committed bytes for {name} do not match the staged write.")
            self.remove_empty(pending["remove_dirs"])
            marker.unlink()
        except BaseException:
            if marker.is_file():
                self.rollback()
            raise
        finally:
            if not marker.exists() and blobs.is_dir():
                with contextlib.suppress(OSError):
                    shutil.rmtree(blobs)

    def rollback(self):
        marker = self.state(ACTIVE)
        pending = read_json(marker)
        token = pending["id"]
        if not re.fullmatch(r"[0-9a-f]{32}", token):
            raise Blocked("The rollback journal is invalid.")
        blobs = self.state(f"journal/{token}")
        for i, entry in enumerate(pending["files"]):
            current = digest(self.journal_target(entry["path"]))
            if current not in {entry["before"], entry["after"]}:
                raise Blocked(f"{entry['path']} changed outside the transaction. Restore its recorded bytes before recovery.")
            if entry["before"] is not None and digest(inside(blobs, str(i))) != entry["before"]:
                raise Blocked(f"Rollback backup for {entry['path']} is missing or damaged.")
        for i, entry in reversed(list(enumerate(pending["files"]))):
            target = self.journal_target(entry["path"])
            if entry["before"] is None:
                target.unlink(missing_ok=True)
            elif digest(target) != entry["before"]:
                copy_file(inside(blobs, str(i)), target, scratch_dir=blobs)
        for name in pending["remove_dirs"]:
            self.journal_dir(name).mkdir(parents=True, exist_ok=True)
        self.remove_empty(pending["created_dirs"])
        marker.unlink()
        with contextlib.suppress(OSError):
            shutil.rmtree(blobs)

    def save_archive(self, archive: Path) -> str:
        checksum = digest(archive)
        if checksum is None:
            raise Blocked(f"Archive does not exist at {archive}.")
        destination = self.state(f"archives/{checksum}")
        existing = digest(destination)
        if existing is not None and existing != checksum:
            raise Blocked("An archive in the store has been damaged.")
        if existing is None:
            ensure_space(self.root, size(archive))
            copy_file(archive, destination)
            if digest(destination) != checksum:
                destination.unlink()
                raise Blocked("The archive changed while it was being added.")
        return checksum

    def add(self, archive: Path, campaign: str, work: Path) -> dict:
        checksum = self.save_archive(archive)
        if any(row["archive_sha256"] == checksum and row["campaign"] == campaign for row in self.mods):
            raise Blocked("This archive is already in the selected campaign's mod list.")
        folder = work / "inspect"
        folder.mkdir()
        try:
            unpack(self.state(f"archives/{checksum}"), folder)
            package = inspect_package(folder)
        except (Blocked, OSError, ValueError, zipfile.BadZipFile, subprocess.SubprocessError) as exc:
            package = Package(reason=str(exc))
        row = {"id": uuid.uuid4().hex, "name": archive.stem, "archive_sha256": checksum,
               "kind": package.kind, "enabled": package.kind != "unknown", "option": 1,
               "options": [label for label, _ in package.options], "campaign": campaign,
               "reason": package.reason}
        self.mods.append(row)
        self.write_mods()
        return row

    def edit(self, command: str, mod_id: str, value=None) -> dict:
        index = next((i for i, row in enumerate(self.mods) if row["id"] == mod_id), None)
        if index is None:
            raise Blocked(f"No mod has ID {mod_id}.")
        row = self.mods[index]
        if command == "remove":
            del self.mods[index]
        elif command == "move":
            if not 1 <= value <= len(self.mods):
                raise Blocked("Position is outside the list. Use a one-based position.")
            self.mods.insert(value - 1, self.mods.pop(index))
        elif command == "option":
            if not 1 <= value <= len(row["options"]):
                raise Blocked("Choose an available one-based option.")
            row["option"] = value
        else:
            if command == "enable" and row["kind"] == "unknown":
                raise Blocked(row["reason"] or "The archive is unsupported.")
            row["enabled"] = command == "enable"
        self.write_mods()
        return row

    def quarantine(self, work: Path, *, adopt=False, campaign=None, extra_names=()) -> dict:
        self.assert_release()
        self.stopped()
        self.update_idle()
        rows = self.foreign(extra_names)
        if campaign is not None:
            rows = [row for row in rows if row["path"].split("/")[0].casefold() == CAMPAIGNS[campaign]]
        if not rows:
            return {"files": [], "aside": None}
        if adopt:
            campaigns = {row["path"].split("/")[0].casefold() for row in rows}
            if len(campaigns) != 1:
                raise Blocked("Found files in both campaigns. Use adopt --campaign k1 or --campaign k2.")
            campaign = next(key for key, folder in CAMPAIGNS.items() if folder in campaigns)
        stamp = utc_id()
        destination = f"{STORE}/aside/{stamp}"
        ensure_space(self.root, sum(row["bytes"] for row in rows) * (4 if adopt else 2) + 65536)
        writes, expected = {}, {}
        for index, row in enumerate(rows):
            name = row["path"]
            source = self.path(name)
            snapshot = work / str(index)
            expected[name] = digest(source)
            copy_file(source, snapshot)
            if digest(snapshot) != expected[name]:
                raise Blocked(f"Foreign file {name} changed while checking it.")
            writes[f"{destination}/{name}"] = snapshot
            expected[f"{destination}/{name}"] = None
            writes[name] = None
        writes[f"{destination}/LIST.txt"] = ("\n".join(row["path"] for row in rows) + "\n").encode()
        result = {"files": rows, "aside": destination}
        if adopt:
            archive = work / "found.zip"
            with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as package:
                for row in rows:
                    name = row["path"]
                    package.write(writes[f"{destination}/{name}"], name.split("/", 1)[1])
            checksum = self.save_archive(archive)
            supported = all(PurePosixPath(row["path"]).suffix.casefold() in RESOURCES for row in rows)
            new_row = {"id": uuid.uuid4().hex, "name": f"Found files {stamp}", "archive_sha256": checksum,
                       "kind": "loose" if supported else "unknown", "enabled": False, "option": 1,
                       "options": [], "campaign": campaign, "adopted": True,
                       "reason": "" if supported else "Found files include an unsupported resource type."}
            writes[f"{STORE}/mods.json"] = json_bytes([*self.mods, new_row])
            result["mod"] = new_row
        self.transact(writes, expected)
        if adopt:
            self.mods.append(new_row)
        return result

    def run(self, command: str, *args, campaign=None):
        with self.locked():
            if command in {"list", "status"}:
                rows = [{**row, "archive_bytes": size(self.state(f"archives/{row['archive_sha256']}"))}
                        for row in self.mods]
                return {"mods": rows, "launcher_mods_aware": self.release.launcher_aware,
                        "release_index_sha256": self.release.index_sha256,
                        "applied_release_index_sha256": self.ledger["release_index_sha256"],
                        "applied": bool(self.ledger["paths"]), "applied_paths": len(self.ledger["paths"]),
                        "free_bytes": shutil.disk_usage(self.root).free}
            if command == "scan":
                return {"files": self.foreign()}
            if command in {"remove", "enable", "disable", "move", "option"}:
                return {"mod": self.edit(command, *args)}
            with self.workspace() as work:
                if command == "add":
                    return {"mod": self.add(Path(args[0]).absolute(), campaign or "k2", work)}
                if command in {"aside", "adopt"}:
                    return self.quarantine(work, adopt=command == "adopt", campaign=campaign)
                if command in {"plan", "apply", "reapply", "unapply-all"}:
                    return self.build(work, apply=command != "plan", unapply=command == "unapply-all")
            raise Blocked(f"Unknown mod command {command}.")


def cli(argv=None, *, default_root=None) -> int:
    argv = list(sys.argv[1:] if argv is None else argv)
    if argv[:1] == ["mods"]:
        argv.pop(0)
    parser = argparse.ArgumentParser(prog="KJA-Setup mods")
    parser.add_argument("--install", type=Path, default=default_root)
    parser.add_argument("--json", action="store_true", dest="json_output")
    subparsers = parser.add_subparsers(dest="command", required=True)
    commands = ("list", "add", "remove", "enable", "disable", "move", "option", "plan",
                "apply", "unapply-all", "reapply", "scan", "aside", "adopt", "status")
    for command in commands:
        sub = subparsers.add_parser(command)
        sub.add_argument("--json", action="store_true", dest="json_output", default=argparse.SUPPRESS)
        sub.add_argument("--install", type=Path, default=argparse.SUPPRESS)
        if command == "add":
            sub.add_argument("archive")
        if command in {"add", "adopt", "aside"}:
            sub.add_argument("--campaign", choices=CAMPAIGNS)
        if command in {"remove", "enable", "disable", "move", "option"}:
            sub.add_argument("id")
        if command in {"move", "option"}:
            sub.add_argument("number", type=int)
    # Argparse normally emits plain text on invalid JSON-mode arguments.
    diagnostic = io.StringIO()
    try:
        with contextlib.redirect_stderr(diagnostic):
            options = parser.parse_args(argv)
    except SystemExit as exc:
        if exc.code and "--json" in argv:
            print(json.dumps({"ok": False, "error": diagnostic.getvalue().strip()}, ensure_ascii=True))
        elif exc.code:
            sys.stderr.write(diagnostic.getvalue())
        return int(exc.code)
    root = options.install or os.environ.get("KJA_INSTALL_ROOT")
    if root is None:
        root = Path(sys.executable).parent if getattr(sys, "frozen", False) else Path.cwd()
    arguments = [getattr(options, key) for key in ("archive", "id", "number") if hasattr(options, key)]
    try:
        result = Manager(Path(root)).run(options.command, *arguments, campaign=getattr(options, "campaign", None))
        success = not result.get("blocked")
        result = {"ok": success, **result}
    except Exception as exc:
        success = False
        result = {"ok": False, "error": str(exc)}
    print(json.dumps(result, ensure_ascii=True, indent=None if options.json_output else 2))
    return 0 if success else 2


if __name__ == "__main__":
    raise SystemExit(cli())
