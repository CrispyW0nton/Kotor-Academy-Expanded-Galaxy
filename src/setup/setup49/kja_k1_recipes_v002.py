"""Release-bound K1 choices staged by the existing player-mod transaction."""
from __future__ import annotations

import hashlib
import os
import stat
import zipfile
from pathlib import Path, PurePosixPath

import kja_usermods_v001_automerge_v001 as v1
from kja_k1_choice_data_v002 import ANCHORS, CATALOG, RECIPES as PREVIOUS, VERSION
from kja_k1_visual_groups_v003 import EVIDENCE_SHA256, GROUPS, PACK_PINS, PRIVATE_RELEASE, PRIVATE_VERSION

SELECTION = ".kja/k1_recipe_choices_v2.json"
PENDING = "k1-setup-incomplete.json"
SCHEMA = "kja.k1.recipe-choices.v2"
OWNER = "k1-recipe:"
OVERRIDE = ("k1game", "override")
QUALITY_PACKS = {"swpc_tex_tpa.erf", "swpc_tex_tpb.erf", "swpc_tex_tpc.erf"}
GUI_PACK = "swpc_tex_gui.erf"
RELEASE = PRIVATE_RELEASE
STAR = "083_star-map-revamp"


def stock_recipe(group):
    files = {path: (count, checksum) for path, count, checksum, _ in group["members"]}
    resources = {PurePosixPath(path).stem.casefold() for path in files}
    return {
        "mode": "remove", "campaign": "k1", "hold": "", "label": group["label"],
        "description": "Use the stock quality-pack resources. Clear this choice to restore the shipped files.",
        "files": files,
        "archive_edition": group["edition"],
        "archive_members": {path: member for path, _, _, member in group["members"]},
        "fallbacks": {
            pack: (row, {stem: members[stem] for stem in sorted(resources)} if pack != GUI_PACK else {})
            for pack, (row, members) in PACK_PINS.items()
        },
        "archive_sha256": group["archive_sha256"],
    }


RECIPES = {name: stock_recipe(group) for name, group in GROUPS.items()}
RECIPES[STAR] = PREVIOUS[STAR]
# A source-reviewed entry binds the exact private release, recipe revision and
# SHA-256 of Installer's complete effective-provider proof, plus the file rows
# it depends on. A saved preference cannot supply this approval.
APPROVED_FALLBACKS = {}
# Installer records approved (release, recipe revision) pairs in the private source.
APPROVED_ADDITIONS = {}


def binding(release):
    return release.index_sha256, release.rows_sha256


def revision(recipe):
    return hashlib.sha256(v1.json_bytes(recipe)).hexdigest()


def hold_reason(name, recipe):
    if recipe["hold"]:
        return recipe["hold"]
    if recipe["mode"] == "add" and APPROVED_ADDITIONS.get(name) != (RELEASE, revision(recipe)):
        return "Installer approval for the exact recipe, model bindings and TXI behavior is pending."
    if recipe["mode"] == "remove":
        approval = APPROVED_FALLBACKS.get(name)
        if not (approval and approval[:2] == (RELEASE, revision(recipe))
                and len(approval) == 4 and v1.SHA.fullmatch(approval[2]) and approval[3]):
            return GROUPS[name]["missing_provider_proof"]
    return ""


def catalog():
    rows = []
    for name, title, coverage, count, method, conflicts in CATALOG:
        row = {"id": name, "title": title, "coverage": coverage, "direct_files": count,
               "method": method, "guide_conflicts": conflicts}
        recipe = RECIPES.get(name)
        if recipe is not None:
            reason = hold_reason(name, recipe)
            row.update(campaign="k1", label=recipe["label"], mode=recipe["mode"],
                       default_selected=False, owner=OWNER + name, revision=revision(recipe),
                       state="held" if reason else "private_candidate",
                       hold_reason=reason, hosted_runtime="unverified")
            if name in GROUPS:
                group = GROUPS[name]
                row.update(
                    packed_fallback="same_resref_stock_TPC_in_all_three_quality_packs",
                    exact_identity="shipped_archive_member_preimages_only",
                    edition=group["edition"], archive_sha256=group["archive_sha256"],
                    resources=sorted(stems(recipe)),
                    owned=[{"path": path, "bytes": length, "sha256": sha, "archive_member": member}
                           for path, length, sha, member in group["members"]],
                    owned_txi=[path for path in recipe["files"] if path.casefold().endswith(".txi")],
                    packed_members={pack: members for pack, (_, members) in recipe["fallbacks"].items()},
                    conflict_policy=["same_stem_K1_Override", "exclusive_path_owner",
                                     "fallback_provider_writes", "K1_module_capsule"],
                    runtime_cue=group["runtime_cue"],
                )
        rows.append(row)
    return {"schema": "kja.k1.setup-choice-catalog.v3", "campaign": "k1", "guide_version": VERSION,
            "private_version": PRIVATE_VERSION, "release_index_sha256": RELEASE[0],
            "manifest_rows_sha256": RELEASE[1], "evidence_sha256": EVIDENCE_SHA256,
            "pack_rows": {name: row for name, (row, _) in PACK_PINS.items()},
            "anchor_rows": ANCHORS, "rows": rows}


def checked_document(document):
    if (not isinstance(document, dict) or document.get("schema") != SCHEMA
            or not isinstance(document.get("choices"), dict)
            or not isinstance(document.get("release"), list)
            or len(document["release"]) != 2
            or any(not isinstance(pin, str) or not v1.SHA.fullmatch(pin) for pin in document["release"])):
        raise v1.Blocked("KOTOR I choices need review. Reset them in Setup to start again.")
    for name, choice in document["choices"].items():
        if (name not in RECIPES or not isinstance(choice, dict)
                or not isinstance(choice.get("revision"), str) or not v1.SHA.fullmatch(choice["revision"])
                or choice.keys() != {"revision", "archive"}
                or choice["archive"] is not None and not isinstance(choice["archive"], str)):
            raise v1.Blocked("KOTOR I choices need review. Reset them in Setup to start again.")
    return document


def read_document(path):
    empty = {"schema": SCHEMA, "release": list(RELEASE), "choices": {}}
    return checked_document(v1.read_json(path, empty))


def selected_document(selections):
    choices = {}
    errors = []
    for name, archive in selections.items():
        recipe = RECIPES.get(name)
        if recipe is None:
            raise v1.Blocked(f"Unknown KOTOR I choice: {name}.")
        if reason := hold_reason(name, recipe):
            errors.append(f"{name}: {reason}")
            continue
        if recipe["mode"] == "add":
            archive = str(local_archive(archive))
        elif archive is not None:
            raise v1.Blocked("Retail fallback recipes do not take an archive.")
        choices[name] = {"revision": revision(recipe), "archive": archive}
    if errors:
        raise v1.Blocked("\n".join(errors))
    return {"schema": SCHEMA, "release": list(RELEASE), "choices": choices}


def requests(manager):
    draft = getattr(manager, "k1_choice_preview", None)
    return draft if draft is not None else read_document(manager.path(SELECTION))


def owned_ids(manager):
    return {row["id"].removeprefix(OWNER)
            for entry in manager.ledger["paths"].values()
            for row in entry.get("owner_chain", [])
            if row["id"].startswith(OWNER)}


def active_paths(manager):
    active = {}
    for entry in manager.ledger["paths"].values():
        for owner in entry.get("owner_chain", ()):
            if owner["id"].startswith(OWNER):
                active.setdefault(owner["id"].removeprefix(OWNER), []).append(entry["path"])
    return {name: sorted(paths) for name, paths in sorted(active.items())}


def guard_ledger(manager):
    for name, paths in active_paths(manager).items():
        recipe = RECIPES.get(name)
        if recipe is None or set(paths) != set(recipe["files"]):
            raise v1.Blocked(f"KOTOR I recipe ledger has an incomplete or unknown owner: {name}.")
        for path in paths:
            entry = manager._entry(path)
            _, checksum, *_ = recipe["files"][path]
            before, after = (checksum, None) if recipe["mode"] == "remove" else (None, checksum)
            if (entry["baseline_sha256"], entry["final_sha256"]) != (before, after) or [
                    (owner["id"], owner["sha256"]) for owner in entry["owner_chain"]] != [(OWNER + name, after)]:
                raise v1.Blocked(f"KOTOR I recipe ownership or inverse differs at {path}.")


def stems(recipe):
    return {PurePosixPath(path.casefold()).stem for path in recipe["files"]}


def touches_override(key, names):
    path = PurePosixPath(key.casefold())
    return path.parts[:2] == OVERRIDE and path.stem in names


def guard_live(manager, recipe_ids):
    if not recipe_ids:
        return
    names = set()
    allowed = set()
    for name in recipe_ids:
        recipe = RECIPES.get(name)
        if recipe is None:
            raise v1.Blocked("A KOTOR I recipe owner is unavailable. Unapply it through Player Mods first.")
        names.update(stems(recipe))
        allowed.update(recipe["files"])
    campaign = manager.path("k1game")
    if not campaign.is_dir():
        return
    folders = []
    for path in campaign.iterdir():
        if path.name.casefold() == "override":
            folders.append(path)
        elif path.name.casefold() in {"modules", "texturepacks"}:
            for file in v1.file_tree(path):
                key = file.relative_to(manager.root).as_posix().casefold()
                if file.suffix.casefold() in v1.CAPSULES and (
                        key not in manager.release.files or manager._entry(key)
                        or manager.display_path(key) != file.relative_to(manager.root).as_posix()):
                    raise v1.Blocked(f"Conflicting KOTOR I packed provider: {file.name}.")
    if not folders:
        return
    if len(folders) != 1 or folders[0].name != "Override":
        raise v1.Blocked("KOTOR I recipe requires the canonical Override folder.")
    for file in v1.file_tree(folders[0]):
        path = file.relative_to(manager.root).as_posix()
        if touches_override(path, names) and path not in allowed:
            raise v1.Blocked(f"Conflicting KOTOR I Override provider: {path}.")
    for path in allowed:
        key = path.casefold()
        live = manager.path(path)
        info = v1.checked(live)
        if info and (not stat.S_ISREG(info.st_mode)
                     or key not in manager.release.files and manager._entry(key) is None):
            raise v1.Blocked(f"Conflicting KOTOR I Override provider: {path}.")


def local_archive(value):
    if not value:
        raise v1.Blocked("Select your local player archive.")
    source = Path(value)
    if ".." in source.parts or not source.is_absolute() or source.drive.startswith("\\") or source.suffix.casefold() != ".zip":
        raise v1.Blocked("Select your player-owned ZIP on a local drive.")
    if os.name == "nt":
        from ctypes import windll

        if windll.kernel32.GetDriveTypeW(source.anchor) not in (2, 3, 5, 6):
            raise v1.Blocked("Select your player-owned ZIP on a local drive.")
    for part in source.parts[1:]:
        v1.filename(part)
    for part in (*reversed(source.parents), source):
        v1.checked(part)
    return source


def stage_archive(manager, archive, recipe, stage):
    source = local_archive(archive)
    roots = (manager.root, *(Path(p).resolve() for p in manager.retail_roots.values()
                             if isinstance(p, str) and Path(p).is_absolute()))
    if any(Path(os.path.abspath(source)).is_relative_to(root) for root in roots):
        raise v1.Blocked("Keep the player archive outside the portable installation and retail folders.")
    length, checksum = recipe["archive"]
    info = v1.checked(source)
    if not info or not stat.S_ISREG(info.st_mode) or info.st_size != length:
        raise v1.Blocked("The player archive is missing or has a different length.")
    with source.open("rb") as raw:
        if hashlib.file_digest(raw, "sha256").hexdigest() != checksum:
            raise v1.Blocked("The player archive SHA-256 differs from the recipe.")
        raw.seek(0)
        with zipfile.ZipFile(raw) as package:
            members = {}
            for member in package.infolist():
                name = v1.relative(member.orig_filename.rstrip("/"))
                mode = stat.S_IFMT(member.external_attr >> 16)
                if mode not in (0, stat.S_IFREG, stat.S_IFDIR) or member.flag_bits & 1 or name.casefold() in members:
                    raise v1.Blocked(f"Linked, encrypted or duplicate ZIP member: {name}.")
                members[name.casefold()] = member
            v1.verify_members([v1.ArchiveMember(name, member.file_size, member.filename)
                               for name, member in members.items() if not member.is_dir()])
            v1.ensure_space(manager.root, sum(row[0] for row in recipe["files"].values()))
            for path, (count, digest, member) in recipe["files"].items():
                info = members.get(member.casefold())
                if info is None or info.filename != member or info.is_dir() or info.file_size != count:
                    raise v1.Blocked(f"Missing or changed archive member: {member}.")
                target = v1.inside(stage, path.casefold())
                with package.open(info) as stream:
                    v1.atomic(target, lambda out: v1.stream_exact(stream, out, count))
                if v1.digest(target) != digest:
                    raise v1.Blocked(f"Archive member SHA-256 differs: {member}.")


def pinned_source(manager, row):
    name, count, checksum = row
    key = name.casefold()
    path = manager.path(name)
    if (manager.release.files.get(key) != row or v1.size(path) != count
            or v1.digest(path) != checksum):
        raise v1.Blocked(f"KOTOR I recipe provider differs from the signed release: {name}.")
    return path


def verify_fallbacks(manager, recipe, capsules):
    from pykotor.extract.capsule import Capsule
    from pykotor.resource.type import ResourceType

    names = stems(recipe)
    packs = recipe["fallbacks"]
    if (set(packs) != QUALITY_PACKS | {GUI_PACK}
            or any(set(packs[p][1]) != names for p in QUALITY_PACKS) or packs[GUI_PACK][1]):
        raise v1.Blocked("KOTOR I retail fallback evidence is incomplete.")
    for pack, (row, proof) in packs.items():
        if row not in capsules:
            capsules[row] = Capsule(pinned_source(manager, row))
        capsule = capsules[row]
        found = [(entry.resname().casefold(), entry.restype()) for entry in capsule.resources()
                 if entry.resname().casefold() in names]
        expected = {(name, ResourceType.TPC) for name in proof}
        if len(found) != len(expected) or set(found) != expected:
            raise v1.Blocked(f"Unexpected resources for {recipe['label']} in {pack}.")
        for name, (count, checksum) in proof.items():
            payload = capsule.resource(name, ResourceType.TPC)
            if payload is None or len(payload) != count or hashlib.sha256(payload).hexdigest() != checksum:
                raise v1.Blocked(f"KOTOR I fallback differs: {pack}/{name}.tpc.")


def module_conflicts(manager, choices):
    from pykotor.extract.capsule import Capsule

    names = set().union(*(stems(choice.recipe) for choice in choices))
    conflicts = {}
    for key, (path, count, _) in manager.release.files.items():
        resource = PurePosixPath(key)
        if resource.parts[:2] != ("k1game", "modules") or resource.suffix not in v1.CAPSULES:
            continue
        live = manager.path(path)
        if v1.size(live) != count or not v1.checked(live):
            raise v1.Blocked(f"KOTOR I module provider is missing or has changed length: {path}.")
        for entry in Capsule(live).resources():
            stem = entry.resname().casefold()
            if stem in names and "." + entry.restype().extension in v1.TEXTURES | {".txi"}:
                conflicts.setdefault(stem, path)
    return conflicts


class Choice(v1.PreparedMod):
    def __init__(self, name, recipe, archive):
        super().__init__({"id": OWNER + name, "name": recipe["label"], "campaign": recipe.get("campaign", "k1")},
                         v1.Package(kind="k1-recipe", tier=-1))
        self.recipe = recipe
        self.archive = archive
        self.writes = {path.casefold() for path in recipe["files"]}


def provider_rows(choice):
    if choice.recipe["mode"] == "add":
        return choice.recipe["providers"]
    return APPROVED_FALLBACKS[choice.id.removeprefix(OWNER)][3]


def guard_item(choice, item, paths):
    names = stems(choice.recipe)
    providers = {row[0].casefold() for row in (*ANCHORS, *provider_rows(choice))}
    if choice.recipe["mode"] == "remove":
        providers.update(row[0].casefold() for row, _ in choice.recipe["fallbacks"].values())

    def competes(key):
        path = PurePosixPath(key.casefold())
        return path.as_posix() in providers or touches_override(key, names) or (
            path.parts[:2] == ("k1game", "modules") and path.suffix in v1.CAPSULES)

    if any(competes(key) for key in paths):
        raise v1.Blocked(f"{item.name} overlaps the KOTOR I recipe {choice.name}.")


def checked_choice(manager, name, selection, items, claimed):
    recipe = RECIPES[name]
    if selection["revision"] != revision(recipe):
        raise v1.Blocked(f"Review and explicitly select {recipe['label']} for this recipe revision.")
    if reason := hold_reason(name, recipe):
        raise v1.Blocked(reason)
    if recipe["mode"] not in {"remove", "add"} or not recipe["files"]:
        raise v1.Blocked("Unsupported KOTOR I recipe.")
    if recipe["mode"] == "remove" and selection["archive"] is not None:
        raise v1.Blocked("Stock fallback choices do not take an archive.")
    choice = Choice(name, recipe, selection["archive"])
    names = stems(recipe)
    for path, pin in recipe["files"].items():
        key = path.casefold()
        relative = PurePosixPath(v1.relative(path))
        wanted = (path, *pin) if recipe["mode"] == "remove" else None
        entry = manager._entry(key)
        if (relative.parts[:2] != ("k1game", "Override") or len(relative.parts) != 3
                or relative.suffix.casefold() not in {".tga", ".txi", ".tpc", ".dds"}
                or manager.display_path(key) != path or manager.release.files.get(key) != wanted
                or entry and [owner["id"] for owner in entry["owner_chain"]] != [choice.id]):
            raise v1.Blocked(f"Release preimage or recipe ownership differs at {path}.")
    if names & claimed or any(key not in choice.writes and touches_override(key, names)
                              for key in manager.release.files.keys() | manager.ledger["paths"].keys()):
        raise v1.Blocked(f"Competing release or owned Override provider for {choice.name}.")
    for item in items:
        guard_item(choice, item, item.writes | item.reads | item.required | set(getattr(item, "operations", ())))
    return choice


def prepare(manager, items, plan):
    document = requests(manager)
    selected = document["choices"]
    if not selected:
        return []

    def block(name, error):
        plan["blocked"].append({"id": name, "name": RECIPES[name]["label"], "reason": str(error)})

    common_error = None
    if v1.checked(manager.state(PENDING)):
        common_error = "Finish a successful Setup repair before applying KOTOR I choices."
    elif tuple(document["release"]) != RELEASE or binding(manager.release) != RELEASE:
        common_error = "KOTOR I choices are suspended on this release. The saved choices were retained."
    if common_error:
        for name in selected:
            block(name, common_error)
        return []

    choices, claimed = {}, set()
    for name, selection in sorted(selected.items()):
        try:
            choice = checked_choice(manager, name, selection, items, claimed)
            choices[name] = choice
            claimed.update(stems(choice.recipe))
        except (v1.Blocked, OSError, ValueError) as exc:
            block(name, exc)
    if plan["blocked"]:
        return []
    try:
        guard_live(manager, choices)
        for row in ANCHORS:
            pinned_source(manager, row)
    except (v1.Blocked, OSError, ValueError) as exc:
        for name in choices:
            block(name, exc)
        return []

    removals = [choice for choice in choices.values() if choice.recipe["mode"] == "remove"]
    try:
        competing = module_conflicts(manager, removals) if removals else {}
    except (v1.Blocked, OSError, ValueError) as exc:
        for choice in removals:
            block(choice.id.removeprefix(OWNER), exc)
        return []

    capsules, checked_providers = {}, set(ANCHORS)
    for name, choice in choices.items():
        try:
            for row in provider_rows(choice):
                if row not in checked_providers:
                    pinned_source(manager, row)
                    checked_providers.add(row)
            if choice.recipe["mode"] == "remove":
                overlap = sorted(stems(choice.recipe) & competing.keys())
                if overlap:
                    stem = overlap[0]
                    raise v1.Blocked(f"Competing module resource for {stem} in {competing[stem]}.")
                verify_fallbacks(manager, choice.recipe, capsules)
        except (v1.Blocked, OSError, ValueError) as exc:
            block(name, exc)
    return list(choices.values()) if not plan["blocked"] else []


def stage_choice(manager, choice, stage, loaded):
    recipe = choice.recipe
    for key in sorted(choice.writes):
        manager.stage_file(stage, key, loaded)
    if recipe["mode"] == "remove":
        for key in sorted(choice.writes):
            v1.inside(stage, key).unlink()
    else:
        stage_archive(manager, choice.archive, recipe, stage)
    return manager.staged_hashes(stage, choice.writes)
