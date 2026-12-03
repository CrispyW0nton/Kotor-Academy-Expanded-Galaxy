"""Discovery and isolated owned-game profile preparation for Windows setup."""
from collections import defaultdict
import os
from pathlib import Path
import shutil

from installer import metadata_v1, profile_v1, release_v1, swtor_v1, transaction_v1, tslrcm_v1
from installer.common_v1 import Refused, contained, digest, no_links, read_json, write_json
from installer.lease_v1 import lease

RETAIL = {
    "k1": ("swkotor.exe", "chitin.key", "dialog.tlk", "modules/end_m01aa.rim"),
    "k2": ("swkotor2.exe", "chitin.key", "dialog.tlk"),
    "jka": ("GameData/jasp.exe", "GameData/base/assets0.pk3", "GameData/base/assets1.pk3"),
}
STEAM = {"32370": "k1", "208580": "k2", "6020": "jka"}
ALIASES = {
    "k1": ("STAR WARS - Knights of the Old Republic", "Star Wars - Knights of the Old Republic",
           "SWKotOR", "Star Wars Knights of the Old Republic"),
    "k2": ("STAR WARS - Knights of the Old Republic II", "Star Wars - Knights of the Old Republic II",
           "SWKotOR2", "Knights of the Old Republic II"),
    "jka": ("STAR WARS Jedi Knight - Jedi Academy", "Star Wars Jedi Knight - Jedi Academy",
            "Jedi Knight Jedi Academy", "Jedi Academy"),
}
EXCLUDED_PROFILE_TOP = frozenset(("saves", "cloudsaves", ".kja"))
GIB = 1024 ** 3


def markers(path, game):
    root = no_links(path).resolve(strict=True)
    missing = [name for name in RETAIL[game] if not contained(root, name).is_file()]
    if missing:
        raise Refused(f"{game.upper()} markers missing in {root}: " + ", ".join(missing))
    return root


def registry_folders():
    if os.name != "nt":
        return
    import winreg
    keys = (r"SOFTWARE\GOG.com\Games",
            r"SOFTWARE\LucasArts\SWKotOR", r"SOFTWARE\LucasArts\SWKotOR2",
            r"SOFTWARE\LucasArts\Star Wars Jedi Knight Jedi Academy")
    for hive in (winreg.HKEY_LOCAL_MACHINE, winreg.HKEY_CURRENT_USER):
        for view in (winreg.KEY_WOW64_32KEY, winreg.KEY_WOW64_64KEY):
            for key in keys:
                try:
                    with winreg.OpenKey(hive, key, 0, winreg.KEY_READ | view) as parent:
                        subkeys = [winreg.EnumKey(parent, i) for i in range(min(winreg.QueryInfoKey(parent)[0], 4096))]
                        for name in ("", *subkeys):
                            with winreg.OpenKey(parent, name, 0, winreg.KEY_READ | view) as item:
                                for value in ("path", "Install Path", "InstallLocation", "Installed Path", "Location", "ExePath"):
                                    try:
                                        data, _ = winreg.QueryValueEx(item, value)
                                        if isinstance(data, str) and data.strip():
                                            path = Path(os.path.expandvars(data.strip('" ')))
                                            if path.suffix.casefold() == ".exe":
                                                path = path.parent
                                            if path.is_absolute():
                                                yield "gog" if key == keys[0] else "disc", path
                                    except OSError:
                                        continue
                except OSError:
                    continue


def discover(steam_roots=None, extra_roots=()):
    """Read bounded registry/Steam hints; folder selection is always supported."""
    results, seen, warnings = [], set(), []

    def add(edition, path, codes):
        for game in codes:
            try:
                selected = markers(path, game)
            except (OSError, Refused):
                continue
            token = game, str(selected).casefold()
            if token not in seen:
                results.append({"game": game, "edition_hint": edition, "path": str(selected)})
                seen.add(token)

    try:
        for hint in profile_v1.discover(steam_roots, appids=tuple(STEAM)):
            add("steam", Path(hint["path"]), (STEAM[hint["appid"]],))
    except (OSError, Refused) as error:
        warnings.append("Steam hints unavailable. Select the folder: " + str(error))
    for edition, path in registry_folders():
        add(edition, path, RETAIL)
    locations = [(str(os.environ.get(var, "")), folder, edition)
                 for var in ("ProgramFiles", "ProgramFiles(x86)")
                 for folder, edition in (("GOG Galaxy/Games", "gog"), ("GOG Games", "gog"),
                                         ("LucasArts", "disc"), ("LucasArts/Star Wars Jedi Knight Jedi Academy", "disc"))]
    for root, folder, edition in locations:
        if root:
            for key, names in ALIASES.items():
                for name in names:
                    add(edition, Path(root) / folder / name, (key,))
    for root in extra_roots:
        add("manual", root, RETAIL)
        for key, names in ALIASES.items():
            for name in names:
                add("manual", root / name, (key,))
    return {"roots": results, "warnings": warnings}


def independent(*values):
    roots = [no_links(p).resolve() for p in values if p is not None]
    for i, path in enumerate(roots):
        if any(path.is_relative_to(q) or q.is_relative_to(path) for q in roots[:i]):
            raise Refused("Keep the selected game, player profile, download and work folders separate")


def prerequisite_paths(k1, k2, jka, swtor, spec, steam_roots=None):
    k1, k2, jka = (markers(path, game) for path, game in ((k1, "k1"), (k2, "k2"), (jka, "jka")))
    swtor_root = Path(swtor_v1.require_installation(swtor, steam_roots)["path"]).resolve()
    independent(k1, k2, jka, swtor_root)
    tslrcm_v1.require_installation(k2)
    report = profile_v1.require_profile(k2, jka, spec["profile"])
    return {"k1": k1, "k2": k2, "jka": jka, "swtor": swtor_root, "profile": report}


def baseline_rows(root):
    root = no_links(root).resolve(strict=True)

    def fail(error):
        raise error

    for parent, dirs, files in os.walk(root, followlinks=False, onerror=fail):
        parent = Path(parent)
        no_links(parent)
        if parent == root:
            dirs[:] = sorted(d for d in dirs if d.casefold() not in EXCLUDED_PROFILE_TOP)
        for leaf in dirs + files:
            no_links(parent / leaf)
        for leaf in sorted(files):
            src = parent / leaf
            key = src.relative_to(root).as_posix()
            if not src.is_file() or src.suffix.casefold() == ".sav" or key.casefold().split("/", 1)[0] in EXCLUDED_PROFILE_TOP:
                continue
            st = src.stat()
            keep = sum(x["bytes"] for x in metadata_v1.streams(src).values()) if os.name == "nt" else 0
            yield key, st.st_size + keep, st.st_size, st.st_mtime_ns


def existing_volume(folder):
    folder = no_links(folder).resolve()
    while not folder.exists():
        folder = folder.parent
    if os.name == "nt":
        import ctypes
        buffer = ctypes.create_unicode_buffer(32768)
        if not ctypes.windll.kernel32.GetVolumePathNameW(str(folder), buffer, len(buffer)):
            raise Refused("Cannot determine the volume for disk-space checking: " + str(folder))
        return Path(buffer.value)
    while folder.parent != folder and folder.parent.stat().st_dev == folder.stat().st_dev:
        folder = folder.parent
    return folder


def space_check(k2, profile, scratch, package, spec, *, copy_bytes=0, optional_bytes=0):
    objects = release_v1.validate(spec)
    archive_bytes = 0
    for asset in spec["assets"]:
        p = contained(package, asset["name"])
        if p.is_file():
            if p.stat().st_size != asset["bytes"]:
                raise Refused("Existing release part has the wrong size: " + p.name)
        else:
            partial = contained(package, asset["name"] + "." + asset["sha256"] + ".partial")
            amount = partial.stat().st_size if partial.is_file() else 0
            if amount > asset["bytes"]:
                raise Refused("Existing partial exceeds its bound: " + p.name)
            archive_bytes += asset["bytes"] - amount
    preimages = 0
    for row in spec["files"]:
        if row["target"].startswith("GAME/"):
            path = contained(k2, row["target"].removeprefix("GAME/"))
            if path.is_file():
                preimages += path.stat().st_size
                if os.name == "nt":
                    preimages += sum(x["bytes"] for x in metadata_v1.streams(path).values())
    intake = sum(r["bytes"] for r in spec["intake"]["recipes"])
    charges = [(package, archive_bytes), (scratch, sum(objects.values()) + 2 * intake + optional_bytes + 64 * 1024 ** 2),
               (profile, copy_bytes + preimages + sum(r["bytes"] for r in spec["files"]) + optional_bytes + transaction_v1.MARGIN)]
    totals = defaultdict(int)
    for folder, count in charges:
        if count:
            totals[existing_volume(folder)] += count
    result = []
    for vol, need in totals.items():
        free = shutil.disk_usage(vol).free
        result.append({"volume": str(vol), "required_bytes": need, "free_bytes": free, "pass": free >= need})
    return result


def copy_profile(src, target, *, rows, source_identity):
    src, target = no_links(src).resolve(strict=True), no_links(target).resolve()
    independent(src, target)
    with lease(target):
        if target.exists():
            raise Refused("Choose a new profile path")
        target.mkdir(parents=True)
        for name, _, unst, mtime in rows:
            original, new = contained(src, name), contained(target, name, writable=True)
            st = original.stat()
            if (st.st_size, st.st_mtime_ns) != (unst, mtime):
                raise Refused("Source changed since the plan: " + name)
            new.parent.mkdir(parents=True, exist_ok=True)
            before = digest(original)
            transaction_v1.copy_checked(original, new, before)
            if digest(original) != before or (original.stat().st_size, original.stat().st_mtime_ns) != (unst, mtime):
                raise Refused("Source changed while copying: " + name)
        if list(baseline_rows(src)) != rows:
            raise Refused("Source tree changed while copying")
        marker = target / ".kja"
        marker.mkdir()
        write_json(marker / "isolated-base.json", {"schema": 1, "source": str(src), "root": str(target),
                                                   "candidate": source_identity, "files": len(rows)})


def require_owned_copy(root):
    root = no_links(root).resolve(strict=True)
    record = read_json(root / ".kja" / "isolated-base.json", 16384)
    source = no_links(record["source"]).resolve()
    independent(root, source)
    if record["schema"] != 1 or record["root"] != str(root):
        raise Refused("Choose the Kotor Academy copy created for this installer")
    return record
