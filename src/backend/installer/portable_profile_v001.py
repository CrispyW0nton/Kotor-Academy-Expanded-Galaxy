"""Shared installed campaign authority and per-Windows-user Setup selection."""
import base64
import ctypes as c
from ctypes import wintypes as w
from hashlib import sha256
import json
import os
from pathlib import Path
import sys
import tomllib

from installer.common_v1 import Refused, digest, hash_value, no_links, read_json, relative, write_json
from installer.lease_v1 import lease
from installer.portable_build_v001 import BUILD

AUTHORITY = "paired-launch-roots-v001.json"
SELECTION = ".kja/state/portable-selection-v001.json"
CATALOG = "base/kja_modules_install_MODRT01_v001.json"
BACKEND = ".kja/runtime/setup/KotorAcademy.exe"
BACKEND_TRUST = ".kja/runtime/setup/_internal/installer/data/update_trust_v001.json"
SCHEMA = "kja.paired-launch-roots.v1"
HOSTS = ("k1", "k2")


def require(condition, reason):
    if not condition:
        raise Refused(reason)


def under(root, value, *, directory=False):
    result = no_links(root.joinpath(*relative(value)), writable=True)
    require(result.is_dir() if directory else result.is_file(), f"Setup file or directory missing: {value}")
    return result


def absolute(value):
    path = Path(value)
    require(path.is_absolute() and ".." not in path.parts and path.anchor != str(path)
            and not str(path).startswith("\\\\"), "Select an absolute local installation directory.")
    return path


def physical(value):
    result = no_links(absolute(value)).resolve(strict=True)
    require(result.is_dir(), "Setup-selected directory is missing.")
    return result


def overlap(left, right):
    return left.is_relative_to(right) or right.is_relative_to(left)


def read_authority(game, launcher_sha=None):
    game = physical(game)
    job = game.parents[len(relative(BUILD["k2"])) - 1]
    require(under(job, BUILD["k2"], directory=True) == game, "KOTOR II does not own this installation.")
    launcher = under(job, BUILD["launcher"], directory=True)
    path = under(launcher, AUTHORITY)
    pin = BUILD["authority_sha256"]
    raw = path.read_bytes() if path.stat().st_size <= 65536 else b""
    require(sha256(raw).hexdigest() == pin and (launcher_sha is None or pin == launcher_sha),
            "Setup must restore the approved campaign authority.")
    data = json.loads(raw)
    require(data.keys() == {"schema", "hosts"} and data["schema"] == SCHEMA and set(data["hosts"]) == set(HOSTS),
            "Paired campaign authority is malformed.")
    hosts = {host: {key: no_links(job.joinpath(*relative(leaf)), writable=True)
                    for key, leaf in data["hosts"][host].items()} for host in HOSTS}
    require(hosts["k2"]["game"] == game, "The update owner and KOTOR II host differ.")
    for left in hosts["k1"].values():
        for right in hosts["k2"].values():
            require(not overlap(left, right), "KOTOR I and KOTOR II launch roots overlap.")
    return job, launcher, hosts


def frozen_owner(game):
    require(getattr(sys, "frozen", False) and no_links(Path(sys.executable)) == under(game, BACKEND),
            "Open the installed Kotor Academy backend.")
    require(digest(under(game, BACKEND_TRUST)) == BUILD["trust_sha256"],
            "Setup must restore the approved installed updater trust.")


class Blob(c.Structure):
    _fields_ = [("size", w.DWORD), ("data", c.POINTER(c.c_ubyte))]


def protected(raw, purpose, *, unseal=False):
    """Windows current-user DPAPI protects the machine-local Setup record."""
    dll = c.WinDLL("crypt32", use_last_error=True)
    kernel = c.WinDLL("kernel32", use_last_error=True)
    free = kernel.LocalFree
    free.argtypes = [c.c_void_p]
    free.restype = c.c_void_p
    buffer = (c.c_ubyte * len(raw)).from_buffer_copy(raw)
    entropy = (c.c_ubyte * len(purpose)).from_buffer_copy(purpose)
    source, context, output = Blob(len(raw), buffer), Blob(len(purpose), entropy), Blob()
    method = dll.CryptUnprotectData if unseal else dll.CryptProtectData
    method.argtypes = [c.POINTER(Blob), c.c_void_p, c.POINTER(Blob), c.c_void_p,
                       c.c_void_p, w.DWORD, c.POINTER(Blob)]
    method.restype = w.BOOL
    if not method(c.byref(source), None, c.byref(context), None, None, 1, c.byref(output)):
        raise Refused("Setup must restore the local selected-installation record.")
    try:
        return c.string_at(output.data, output.size)
    finally:
        free(output.data)


def purpose(job):
    return sha256(("KJA portable launch v1\n" + str(job).casefold() + "\n" +
                   BUILD["authority_sha256"] + "\n" + BUILD["trust_sha256"]).encode()).digest()


def catalog_pin(host):
    return digest(under(host["base"], CATALOG))


def bind_selected(game, selected, *, replace=False):
    """Full Setup calls this after the catalog transaction, under its closed-game gate."""
    from installer import profile_setup_v001 as profiles, swtor_v1
    job, _, hosts = read_authority(game)
    require(set(selected) == {"k1", "k2", "jka", "swtor"}, "Setup must pass its exact selected prerequisites.")
    locations = {role: physical(path) for role, path in selected.items()}
    profiles.independent(job, *locations.values())
    for role in ("k1", "k2", "jka"):
        profiles.markers(locations[role], role)
    swtor_v1.require_installation(locations["swtor"])
    record = {"schema": 1, "paths": {role: str(path) for role, path in locations.items()},
              "catalogs": {name: catalog_pin(row) for name, row in hosts.items()}}
    raw = json.dumps(record, ensure_ascii=False, sort_keys=True).encode()
    with lease(game):
        path = no_links(game.joinpath(*relative(SELECTION)), writable=True)
        path.parent.mkdir(parents=True, exist_ok=True)
        if path.exists():
            old = load_selected(game, job)
            if old == record:
                return
            require(replace, "Setup selection differs. Use the explicit Setup rebind operation.")
        write_json(path, {"protected": base64.b64encode(protected(raw, purpose(job))).decode("ascii")},
                   replace=replace)


def load_selected(game, job):
    row = read_json(under(game, SELECTION), 32768)
    require(row.keys() == {"protected"} and isinstance(row["protected"], str),
            "Malformed Setup selection.")
    raw = protected(base64.b64decode(row["protected"], validate=True), purpose(job), unseal=True)
    doc = json.loads(raw)
    require(doc.keys() == {"schema", "paths", "catalogs"} and doc["schema"] == 1
            and doc["paths"].keys() == {"k1", "k2", "jka", "swtor"}
            and set(doc["catalogs"]) == set(HOSTS), "Malformed local Setup selection.")
    for role, value in doc["paths"].items():
        require(not overlap(job, absolute(value)), f"External {role} overlaps the paired installation.")
    for value in doc["catalogs"].values():
        hash_value(value)
    return doc


def selected_update_roots(game, jka=None, swtor=None):
    from installer import profile_setup_v001 as profiles, swtor_v1
    job, _, _ = read_authority(game)
    paths = load_selected(physical(game), job)["paths"]
    ja = profiles.markers(physical(paths["jka"]), "jka")
    old_republic = physical(paths["swtor"])
    swtor_v1.require_installation(old_republic)
    require(jka is None or physical(jka) == ja, "Use the Jedi Academy root selected in Setup.")
    require(swtor is None or physical(swtor) == old_republic, "Use the SWTOR root selected in Setup.")
    return ja, old_republic


def validate_saves(game):
    for leaf in ("saves", "cloudsaves"):
        root = no_links(game / leaf, writable=True)
        if root.exists():
            require(root.is_dir(), f"Expected an independent {leaf} directory.")
            stack = [root]
            while stack:
                for child in stack.pop().iterdir():
                    no_links(child, writable=True)
                    if child.is_dir():
                        stack.append(child)


def verify_host(job, host, roots, catalog_sha, *, deep=False, strict=True, log=lambda _: None, memo=False):
    from installer import transaction_v1 as tx
    for key, path in roots.items():
        require(path.is_dir(), f"Setup must restore the {host.upper()} {key} directory.")
    require(BUILD["host_files"][host], f"Setup must restore the {host.upper()} launch pins (repair the installation).")
    for leaf, expected in BUILD["host_files"][host].items():
        require(digest(under(job, leaf)) == expected, f"Setup must restore the {host.upper()} runtime file: {leaf}")
    game = roots["game"]
    exe = under(game, "swkotor2.exe")
    patch = under(game, "patch_config.toml")
    require(patch.stat().st_size <= 8 * 1024 * 1024, "Patch configuration exceeds the bound.")
    identity = tomllib.loads(patch.read_text(encoding="utf-8-sig"))["target_version_sha"].lower()
    require(digest(exe) == hash_value(identity), "The hosted executable and patch configuration differ.")
    validate_saves(game)
    if host == "k1":
        appid = under(game, "steam_appid.txt")
        require(appid.stat().st_size <= 64 and appid.read_bytes().strip() == b"208580",
                "KOTOR I must be the independently provisioned K2_CLONE.")
        require(not os.path.lexists(game / "patches/egprofile_startup_v001.ini"),
                "Setup must clear the retired KOTOR I startup request.")
    else:
        tx.no_update(game)
        admission = tx.admission_record(game)
        require(admission and admission["status"] == "COMMITTED" and admission["exe_sha256"] == identity,
                "This profile needs a committed KOTOR II release identity.")
    require(catalog_pin(roots) == catalog_sha, f"The installed {host.upper()} catalog changed. Verify in Setup.")
    if not deep:
        return None
    if host == "k1":
        import check_modules_k1_v004 as checker
    else:
        import check_modules_MODRT01_v002 as checker
    # The stock checker has an optional legacy PLCaa convenience row. It is
    # outside the Full Setup required roster and never enters this ready proof.
    os.environ["KJA_MODRT_NO_LEGACY"] = "1"
    cache = None
    if memo and os.environ.get("KJA_MODRT_NO_MEMO") != "1":
        try:
            env = checker.memo_env(game, roots["base"], roots["home"])
            env["build"] = [BUILD.get("candidate"), os.path.getsize(sys.executable)]
            cache = checker.Memo(roots["home"], env)
        except OSError:
            cache = None
    result = checker.check(game, roots["base"], roots["home"], log=log, memo=cache)
    if cache is not None:
        try:
            cache.save()
        except OSError:
            pass
    expected = BUILD["modules"][host]
    ready = {row["module"]: row for row in result["modules"] if row["status"] == "READY"}
    require(result["idle_present"], f"The {host.upper()} idle map is missing or shadowed.")
    if expected is None or isinstance(expected, list):
        # Direct builds pin the catalog at enrollment; each module is proved against that catalog.
        approved = {name for name, row in ready.items() if row["reason"] == "fingerprint_ok"}
        wanted = ready.keys() if expected is None else set(expected)
    else:
        approved = {name for name, row in ready.items() if name in expected and row["reason"] == "fingerprint_ok"
                    and all(row[key] == value for key, value in expected[name].items())}
        wanted = expected.keys()
    result["approved_rows"] = len(approved)
    if strict:
        require(approved == ready.keys() == wanted,
                f"The {host.upper()} catalog or effective providers differ from the approved scope.")
    else:
        for name in ready.keys() - approved:
            ready[name].update(status="stale", reason="outside_approved_scope_or_identity")
    return result
