"""Order and stage reviewed optional archives without writing game folders.

KOTOR-aware patch recipes must arrive as a separately qualified adapter. The
ship-capable adapter here copies only exact data members in an explicit map.
"""
from collections import defaultdict
from contextlib import ExitStack
import hashlib
from pathlib import Path
import os
import stat
import subprocess
import threading
from urllib.parse import urlsplit
import zipfile

from installer.common_v1 import Refused, contained, digest, hash_value, no_links, relative, state, target

ARCHIVE_MAX = 1_900_000_000
ENTRY_MAX = 96 * 1024 * 1024
LIST_MAX = 32 * 1024 * 1024
MEMBER_MAX = 50000
COPY_SUFFIXES = frozenset((".tga", ".tpc", ".txi", ".dds", ".mdl", ".mdx", ".wok", ".pwk", ".dwk",
                            ".wav", ".mp3", ".ogg", ".lip"))
IMAGE_SUFFIXES = frozenset((".tga", ".tpc", ".dds"))


def browser_url(url):
    address = urlsplit(url)
    if address.scheme != "https" or not address.hostname or address.username or address.password or address.port not in (None, 443):
        raise Refused("Use the supplied author page over HTTPS")
    return url


def signature(p):
    st = p.stat()
    return st.st_dev, st.st_ino, st.st_size, st.st_mtime_ns, st.st_ctime_ns


def exact_archive(folder, pin):
    name, size = pin["filename"], pin["bytes"]
    sha = hash_value(pin["sha256"])
    if len(relative(name)) != 1 or type(size) is not int or not 0 < size <= ARCHIVE_MAX:
        raise Refused("Invalid archive filename/size binding")
    p = contained(folder, name, writable=True)
    if not p.is_file():
        return p, "Waiting for " + name
    first = signature(p)
    if first[2] != size:
        return p, f"Waiting for the complete {name} ({first[2]} of {size} bytes)"
    calculated = digest(p)
    if first != signature(p):
        return p, "Archive is still changing: " + name
    if calculated != sha:
        return p, "Archive has the wrong SHA-256: " + name
    return p, None


def seven_stdout(exe, args, limit):
    flags = subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0
    with subprocess.Popen([str(exe), *args], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                          stderr=subprocess.DEVNULL, creationflags=flags) as process:
        timer = threading.Timer(30, process.kill)
        timer.start()
        try:
            out = process.stdout.read(limit + 1)
            if len(out) > limit:
                process.kill()
                raise Refused("Archive helper output exceeds its bound")
            if process.wait(timeout=2):
                raise Refused("The approved archive helper could not read this archive")
            return out
        finally:
            timer.cancel()
            if process.poll() is None:
                process.kill()


class Archive:
    def __init__(self, stack, source, sha, helper):
        self.source = source
        self.before = signature(source)
        if digest(source) != sha or signature(source) != self.before:
            raise Refused("Archive changed before staging")
        self.zip = None
        self.helper = helper
        if source.suffix.casefold() == ".zip":
            self.zip = stack.enter_context(zipfile.ZipFile(source))
            rows = [(z.filename, z.file_size, z.is_dir(),
                     stat.S_IFMT(z.external_attr >> 16) not in (0, stat.S_IFREG, stat.S_IFDIR) or bool(z.external_attr & 0x400),
                     bool(z.flag_bits & 1)) for z in self.zip.infolist()]
        elif source.suffix.casefold() in (".7z", ".rar") and helper:
            listing = seven_stdout(helper, ["l", "-slt", "-ba", "-sccUTF-8", "--", str(source)], LIST_MAX)
            rows = []
            for block in listing.decode("utf-8-sig").replace("\r\n", "\n").split("\n\n"):
                fields = dict(line.split(" = ", 1) for line in block.splitlines() if " = " in line)
                if "Path" in fields:
                    rows.append((fields["Path"].replace("\\", "/"), int(fields.get("Size", "0")),
                                 fields.get("Folder") == "+" or "D" in fields.get("Attributes", ""),
                                 bool(fields.get("Symbolic Link") or fields.get("Hard Link") or fields.get("Alternate Stream") == "+"),
                                 fields.get("Encrypted") == "+"))
        else:
            raise Refused("This archive needs the pinned ZIP/7-Zip data reader")
        if not rows or len(rows) > MEMBER_MAX:
            raise Refused("Empty archive or member count exceeds bound")
        chain, self.members = {}, {}
        for name, length, directory, link, encrypted in rows:
            name = name.removesuffix("/") if directory else name
            parts = relative(name)
            ident = name.casefold()
            if link or encrypted or ident in chain or length < 0:
                raise Refused("Archive contains an unsafe, duplicate or encrypted member")
            chain[ident] = directory
            if not directory:
                self.members[name] = length
        if any(chain.get("/".join(relative(name.casefold())[:count])) is False
               for name in self.members for count in range(1, len(relative(name)))):
            raise Refused("Archive file/directory name conflict")

    def read(self, member, length, sha):
        if not 0 <= length <= ENTRY_MAX or self.members.get(member) != length:
            raise Refused("Archive member missing or size differs: " + member)
        if self.zip:
            with self.zip.open(member) as source:
                data = source.read(length + 1)
        else:
            if any(piece.startswith("@") for piece in relative(member)):
                raise Refused("Archive helper member name is ambiguous")
            data = seven_stdout(self.helper, ["x", "-so", "-y", "-spd", "--", str(self.source), member], length)
        if len(data) != length or hashlib.sha256(data).hexdigest() != sha or signature(self.source) != self.before:
            raise Refused("Archive member or source changed: " + member)
        return data


def resource_key(path):
    plain = path.casefold()
    suffix = Path(plain).suffix
    return plain[:-len(suffix)] + ".texture" if suffix in IMAGE_SUFFIXES else plain


def optional_target(value):
    pieces = relative(value)
    if len(pieces) != 3 or pieces[:2] != ["GAME", "Override"] or Path(value).suffix.casefold() not in COPY_SUFFIXES:
        raise Refused("Loose recipe target is outside the approved Override data scope: " + value)
    return resource_key(value)


def game_override(game):
    directory = no_links(game / "Override")
    keys = defaultdict(list)
    if directory.exists():
        for p in directory.iterdir():
            keys[resource_key("GAME/Override/" + p.name)].append(p)
    return keys


def bind_context(catalog, bindings, candidate):
    if (catalog["candidate"] != candidate or
            any(bindings[k] != catalog[k] for k in ("candidate", "ledger_sha256", "manifest_sha256"))):
        raise Refused("Mod catalog/recipe bundle belongs to a different release")
    entries = catalog["entries"]
    by_id = {row["id"]: row for row in entries}
    if len(by_id) != len(entries):
        raise Refused("Duplicate catalog component ID")
    return by_id


def archive_pins(row, recipe, downloads, package):
    rec = row.get("recommendation")
    allowed = {a["slot"]: a for a in rec["archives"]} if rec else {}
    pins = recipe["archives"]
    slots = set()
    result = {}
    for pin in pins:
        slot = pin["slot"]
        if slot in slots:
            raise Refused("Ambiguous archive slot")
        slots.add(slot)
        if rec:
            wanted = allowed.get(slot)
            if (not wanted or pin["page"] != wanted["page"] or
                    (wanted["expected_build_filename"] and pin["filename"] != wanted["expected_build_filename"])):
                raise Refused("Captured file does not match the selected author page/variant")
        path, issue = exact_archive(package if row["route"] == "PACKAGED" else downloads, pin)
        if issue:
            raise Refused(issue)
        result[slot] = path, pin["sha256"]
    if not slots or (rec and slots != allowed.keys()):
        raise Refused("Recipe lacks all selected archive slots")
    return result


def stage(catalog, bindings, selected, game, game_code, spec, folder, package, *,
          store=None, helper=None, reject_conflicts=False):
    catalog_ids = bind_context(catalog, bindings, spec["build"])
    selected_ids = set(selected)
    unknown = selected_ids - catalog_ids.keys()
    if unknown:
        raise Refused("Unknown selected component: " + sorted(unknown)[0])
    core = {resource_key(r["target"]): r for r in spec["files"]}
    existing = game_override(game)
    order = sorted((catalog_ids[x] for x in selected_ids), key=lambda row: (row["game"], row["order"]))
    accepted, report, owners = [], [], {}
    ready = set(bindings.get("parent_eg_verified", []))
    for row in order:
        cid = row["id"]
        recipe = bindings["recipes"].get(cid)
        public = row.get("recommendation")
        record = {"id": cid, "title": row["title"], "route": row["route"], "targets": []}
        report.append(record)
        if row["game"] != game_code:
            record.update(status="HELD", message="Select the separately qualified campaign folder")
            continue
        if cid in catalog["known_incompatible"]:
            record.update(status="HELD", message=catalog["known_incompatible"][cid])
            continue
        if row["route"] == "PARENT_EG" and cid in ready:
            record.update(status="PARENT_EG", message="Provided by the reviewed parent Expanded Galaxy payload")
            continue
        if public and public["adapter"] == "PREREQUISITE":
            record.update(status="MANUAL_PREREQUISITE", message=public["choice"])
            continue
        if row["route"] not in ("PACKAGED", "PLAYER_DOWNLOAD") or (row["route"] == "PLAYER_DOWNLOAD" and not public):
            record.update(status="HELD", message="This component has no admitted installer route")
            continue
        if not recipe or recipe.get("status") != "TESTED" or recipe.get("adapter") != "LOOSE" or (public and public["adapter"] != "LOOSE"):
            record.update(status="HELD", message="Exact archive and tested copy or patch recipe are pending")
            continue
        try:
            if row["route"] == "PACKAGED" and not row.get("default_selected"):
                raise Refused("Packaged selection lacks a reviewed inclusion")
            hash_value(recipe["qualification_sha256"])
            if public and recipe.get("choice") != public["choice"]:
                raise Refused("Recipe choices differ from the reviewed build options")
            if not set(recipe.get("dependencies", [])) <= ready:
                raise Refused("A predecessor component is missing or held")
            paths = archive_pins(row, recipe, folder, package)
            adds, keys, conflicts = [], set(), []
            operations = recipe["operations"]
            if not operations or len(operations) > MEMBER_MAX:
                raise Refused("Missing or oversized approved operation map")
            with ExitStack() as stack:
                archives = {slot: Archive(stack, p, sha, helper) for slot, (p, sha) in paths.items()}
                for op in operations:
                    dst, member = op["target"], op["member"]
                    key = optional_target(dst)
                    if key in keys:
                        raise Refused("Duplicate resource within a component: " + dst)
                    keys.add(key)
                    size, payload_sha = op["bytes"], hash_value(op["sha256"])
                    if type(size) is not int or not 0 <= size <= ENTRY_MAX:
                        raise Refused("Invalid member byte count")
                    src = archives[op["slot"]]
                    if src.members.get(member) != size:
                        raise Refused("Approved archive member/size missing: " + member)
                    if key in core:
                        conflicts.append({"target": dst, "winner": "KJA", "reason": "Core release owns this resource"})
                        continue
                    if key in owners:
                        conflicts.append({"target": dst, "winner": owners[key], "reason": "Previous selected mod owns this resource"})
                        continue
                    if key in existing or state(target(game, dst)) != "absent":
                        conflicts.append({"target": dst, "winner": "Existing Override", "reason": "Existing player file is preserved"})
                        continue
                    adds.append((dst, key, payload_sha, size, src, member))
                if conflicts:
                    record["targets"].extend(conflicts)
                    raise Refused("Whole optional component held because its intended targets conflict")
                if store:
                    for _, _, payload_sha, size, src, member in adds:
                        out = contained(store, payload_sha, writable=True)
                        data = src.read(member, size, payload_sha)
                        if not out.exists():
                            with out.open("xb") as stream:
                                stream.write(data)
                        if digest(out) != payload_sha:
                            raise Refused("Optional-mod object failed readback")
            for dst, key, payload_sha, size, _, _ in adds:
                owners[key] = cid
                accepted.append({"target": dst, "sha256": payload_sha, "bytes": size, "before_sha256": "absent",
                                 "optional_component": cid})
                record["targets"].append({"target": dst, "winner": cid, "reason": "New qualified mod content"})
            ready.add(cid)
            record.update(status="READY", message="Exact archive matched and destination checks passed")
        except (Refused, OSError, ValueError, KeyError, zipfile.BadZipFile) as error:
            record.update(status="HELD", message=str(error))
    if reject_conflicts and any(r["status"] not in ("READY", "PARENT_EG") for r in report):
        failures = [r["id"] + ": " + r["message"] for r in report if r["status"] not in ("READY", "PARENT_EG")]
        raise Refused("Chosen add-on changed or is held. Review selection again.\n" + "\n".join(failures))
    return accepted, report
