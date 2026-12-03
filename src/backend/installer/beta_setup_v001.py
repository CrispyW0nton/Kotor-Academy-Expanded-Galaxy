"""Kotor Academy Windows setup. Shares the BETALAUNCH01 backend and lease."""
import argparse
from datetime import datetime, timezone
import json
from pathlib import Path
import shutil
import sys
from types import SimpleNamespace
from urllib.error import URLError
import uuid

from installer import launcher_v1, metadata_v1, profile_v1, release_v1, setup_v1, transaction_v1 as tx
from installer.common_v1 import Refused, contained, digest, hash_value, no_links, read_json, write_json
from installer.lease_v1 import lease
from installer import addon_plan_v001 as addons, content_parts_v001 as parts, profile_setup_v001 as profiles
from installer import install_safeguards_v002 as safeguards

FIRST_RUN = ("Use your own KOTOR I, KOTOR II and Jedi Academy installations. Setup builds a separate Kotor Academy "
             "profile. Keep your current saves and Override in their original folders. The beta requires the supported "
             "KOTOR II image, TSLRCM and a local SWTOR installation. Optional mods are listed with their source pages "
             "and current status. Setup can use an exact archive you download yourself. Some mods affect the same "
             "resources as Kotor Academy and will be held. Start a fresh campaign save for beta testing.")
TOOLS_PIN = "KJA_SETUP_PIN.json"


class Kit:
    def __init__(self, descriptor, sha, assets_dir=None):
        self.path = no_links(descriptor).resolve(strict=True)
        self.metadata = self.path.parent
        self.folder = no_links(assets_dir).resolve() if assets_dir else self.metadata
        doc = self.read({"filename": self.path.name, "sha256": sha})
        if doc["schema"] != "BETAPKG02.public-kit.v1":
            raise Refused("Unknown package descriptor")
        self.doc = doc
        self.index = self.local_file(doc["release_index"])
        self.index_sha = doc["release_index"]["sha256"]
        self.spec = release_v1.load(self.index, self.index_sha)
        self.catalog = self.read(doc["mod_catalog"])
        self.bindings = self.read(doc["archive_bindings"])
        addons.bind_context(self.catalog, self.bindings, doc["candidate"])
        if (self.spec["build"] != doc["candidate"] or self.catalog["manifest_sha256"] != doc["manifest_sha256"] or
                self.catalog["ledger_sha256"] != doc["ledger_sha256"]):
            raise Refused("Installer, catalog and release index identify different candidates")
        if not self.folder.is_dir():
            raise Refused("Package folder is missing")

    def local_file(self, ref):
        path = contained(self.metadata, ref["filename"])
        if not path.is_file() and self.folder != self.metadata:
            path = contained(self.folder, ref["filename"])
        if not path.is_file() or digest(path) != hash_value(ref["sha256"]):
            raise Refused("Missing or changed setup file: " + path.name)
        return path

    def read(self, ref):
        return read_json(self.local_file(ref))

    def archive_helper(self):
        ref = self.doc.get("archive_helper")
        return self.local_file(ref) if ref else None

    def missing_downloads(self):
        return safeguards.missing_downloads(self)

    def fetch(self, progress=lambda _: None):
        if self.missing_downloads():
            safeguards.write_probe(self.folder, 'the release-parts folder')
        base = self.doc["asset_base"]
        if set(self.doc["parts"]) != {a["name"] for a in self.spec["assets"]}:
            raise Refused("Part roster does not match release index")
        remaining = 0
        assets = self.spec["assets"] + self.doc.get("packaged_assets", [])
        if len({a["name"].casefold() for a in assets}) != len(assets):
            raise Refused("Duplicate release asset identifier")
        for asset in assets:
            final = contained(self.folder, asset["name"])
            if not final.exists():
                default = asset["name"] + "." + asset["sha256"] + ".partial"
                partial = contained(self.folder, default)
                progressed = partial.stat().st_size if partial.is_file() else 0
                if progressed > asset["bytes"]:
                    raise Refused("Partial file exceeds declared size: " + asset["name"])
                remaining += asset["bytes"] - progressed
        if remaining and shutil.disk_usage(self.folder).free < remaining + tx.MARGIN:
            raise Refused("The release-part folder does not have enough free space")
        rows = []
        for asset in assets:
            name = asset["name"]
            progress("Checking " + name)
            rows.append(safeguards.read_part(parts.download_part, asset, base + name, self.folder))
        return rows

    def verify_offline(self):
        return [row["name"] for row in self.spec["assets"]
                if not parts.verified_file(contained(self.folder, row["name"]), row["bytes"], row["sha256"])]


def inspect_edition(name):
    return {"steam": "Steam detection is available. Keep the supported image. Skip the optional Aspyr-file step.",
            "gog": "Select the GOG library or game folder. Detection alone does not qualify its executable.",
            "disc": "Select an installed game folder. Regional patches may apply. This beta requires the qualified image."}[name]


def reviewed_pair(kit, owned, k1_profile):
    contract = kit.doc["k1_pair"]
    if contract["mode"] == "existing-qualified-local-profile":
        root = profiles.markers(k1_profile, "k2")
        profiles.independent(root, owned["k1"], owned["k2"], owned["jka"], owned["swtor"])
        data = kit.read(contract["qualification"])
        if (data["schema"] != "BETAPKG02.k1-pair.v1" or data["candidate"] != kit.doc["candidate"] or
                data["manifest_sha256"] != kit.doc["manifest_sha256"] or data["player_local_only"] is not True or
                data["strict_pair_tested"] is not True or not data["source_files"] or not data["profile_files"]):
            raise Refused("A strict K1/K2 campaign pair has not qualified for this beta")
        for game, items in [(owned["k1"], data["source_files"]), (root, data["profile_files"])]:
            for name, sha in items.items():
                if digest(contained(game, name)) != hash_value(sha):
                    raise Refused("K1 owned/source profile identity differs: " + name)
        return root
    raise Refused("The separate player-local KOTOR I campaign profile still needs its qualified builder.")


def install_plan(kit, args):
    owned = profiles.prerequisite_paths(
        *(safeguards.local_absolute(getattr(args, key), label)
          for key, label in (("k1", "KOTOR I"), ("k2", "KOTOR II"), ("jka", "Jedi Academy"))),
        safeguards.local_absolute(args.swtor, "SWTOR") if args.swtor else None, kit.spec)
    profile, scratch, folder = (safeguards.local_absolute(p, label) for p, label in
                                ((args.profile, "the beta folder"), (args.scratch, "the work folder"),
                                 (args.downloads, "the author archive folder")))
    if scratch.exists() or not folder.is_dir():
        raise Refused("Choose a new work folder and an existing author archive folder. Keep any old work folder for recovery.")
    profiles.independent(owned["k1"], owned["k2"], owned["jka"], owned["swtor"], profile, scratch, folder, kit.folder)
    k1_root = reviewed_pair(kit, owned, safeguards.local_absolute(args.k1_profile, "the qualified KOTOR I profile"))
    profiles.independent(k1_root, profile, scratch, folder, kit.folder)
    profile_v1.require_games_closed()
    baseline = list(profiles.baseline_rows(owned["k2"]))
    snapshot = safeguards.snapshot_rows(owned["k2"])
    identity = safeguards.binding(owned["k2"], profile, kit, baseline, snapshot)
    retained = safeguards.inspect_copy(profile, identity)
    stage = None if retained else safeguards.inspect_stage(profile, identity)
    warnings = safeguards.preflight(kit, args, owned, k1_root, profile, scratch, folder)
    backend = setup_v1.preview(owned["k2"], kit.spec)
    rows, add_ons = addons.stage(kit.catalog, kit.bindings, args.select, owned["k2"], "k2", kit.spec, folder,
                                kit.folder, helper=kit.archive_helper())
    reports = profiles.space_check(owned["k2"], profile, scratch, kit.folder, kit.spec,
                                   copy_bytes=0 if retained else safeguards.remaining_copy_bytes(stage, baseline, snapshot),
                                   optional_bytes=sum(r["bytes"] for r in rows))
    safeguards.check_extras_space(kit, reports)
    selected = {r["id"] for r in add_ons if r["status"] in ("READY", "PARENT_EG")}
    blockers = list(backend["blockers"]) + list(backend["conflicts"])
    missing = [a["name"] for a in kit.spec["assets"] if not contained(kit.folder, a["name"]).is_file()]
    if missing:
        blockers.append("Get release parts, then run Preflight again. Missing: " + ", ".join(missing))
    if not all(x["pass"] for x in reports):
        blockers.append("Free up space on the volumes listed above before installing")
    if selected != set(args.select):
        blockers.append("Review the selected optional mods and uncheck any held steps")
    closure = {"status": "HOLD" if blockers else "PLAN_READY", "blockers": blockers, "selected": sorted(selected),
               "optional_mods": add_ons, "volumes": reports, "profile": str(profile), "k1_profile": str(k1_root),
               "shortcuts": bool(kit.spec.get("shortcuts", {}).get("enabled")) and args.shortcuts}
    closure.update(warnings=warnings, backup_files=sum(not r[0].endswith("/") for r in snapshot),
                   copy_state="RETAINED" if retained else "RESUMABLE" if stage else "NEW",
                   source_state=safeguards.object_digest(identity))
    return closure, owned, (identity, baseline, snapshot)


def install_profile(kit, args, accepted_plan):
    current, owned, (identity, baseline, snapshot) = install_plan(kit, args)
    compared = ("status", "selected", "optional_mods", "profile", "k1_profile", "shortcuts", "source_state")
    if current["status"] != "PLAN_READY" or any(current[k] != accepted_plan[k] for k in compared):
        raise Refused("Plan changed. Review the folders and selected mod conflicts before installing.")
    missing = kit.verify_offline()
    if missing:
        raise Refused("Download or place these verified parts next to the installer: " + ", ".join(missing))
    profile_v1.require_games_closed()
    root = Path(current["profile"])
    scratch = no_links(args.scratch).resolve()
    with lease(root), lease(scratch):
        if scratch.exists():
            raise Refused("The work folder is already in use. Choose a new work folder.")
        profile_v1.require_games_closed()
        safeguards.ensure_copy(owned["k2"], root, identity, baseline, snapshot)

        def stage_addons(local_root, object_store, spec):
            rows, audit = addons.stage(kit.catalog, kit.bindings, args.select, local_root, "k2", spec,
                                       args.downloads, kit.folder, store=object_store, helper=kit.archive_helper(),
                                       reject_conflicts=True)
            write_json(scratch / "optional-mods.json", {"components": audit, "candidate": spec["build"]})
            return rows

        result = safeguards.apply_with_recovery(root, lambda: setup_v1.install(
            SimpleNamespace(command="install", game=root, jka=owned["jka"], swtor=owned["swtor"],
                            steam_root=None, scratch=scratch, index=kit.index, index_sha256=kit.index_sha),
            prepare_local=stage_addons, suppress_shell_links=not args.shortcuts, package_dir=kit.folder))
        return {"status": result["status"], "transaction": result["transaction"], "build": result["build"],
                "profile": str(root), "objects": str(scratch / "objects"), "k1_profile": current["k1_profile"],
                "backup": str(root / safeguards.BACKUP)}


def repair_missing(root, object_store, *, checkpoint=None):
    """Restore missing owned leaves from the retained exact installation objects."""
    profiles.require_owned_copy(root)
    object_store = no_links(object_store).resolve(strict=True)
    profiles.independent(root, object_store)
    with lease(root):
        profile_v1.require_games_closed()
        tx.no_update(root)
        previous = tx.current(root)
        if not previous or previous["status"] != "COMMITTED":
            raise Refused("No committed installation to repair")
        tx.check_image(root, previous["exe_sha256"])
        missing, keep = [], []
        for row in previous["files"]:
            p = tx.destination(root, row)
            tx.original(root, row)
            if p.exists():
                tx.verify_rows(root, [row])
                keep.append(row)
                continue
            source = contained(object_store, row["sha256"])
            if (source.stat().st_size != row["bytes"] or digest(source) != row["sha256"] or
                    metadata_v1.capture(source) != row["installed_metadata"]):
                raise Refused("Repair requires the exact retained installation object and metadata: " + row["target"])
            missing.append({**row, "before_sha256": "absent", "source": str(source)})
        if not missing:
            return {"status": "NO_MISSING_FILES"}
        spec = {"profile": previous["profile"], "critical": previous["critical"], "launch": previous["launch"],
                "owned_shortcuts": previous["shortcuts"], "release_manifest_sha256": previous["manifest_sha256"],
                "release_index_sha256": previous["release_index_sha256"]}
        tx._space(root, missing)
        result = tx._transact(root, missing, build=previous["build"], status="COMMITTED",
                              previous=previous, spec=spec, checkpoint=checkpoint, kept_rows=keep)
        return {"status": "REPAIRED", "transaction": result["transaction"], "restored": len(missing)}


def embedded_kit():
    data = Path(__file__).resolve().parent / "data"
    pin = read_json(data / TOOLS_PIN, 8192)
    parent = Path(sys.executable).resolve().parent if getattr(sys, "frozen", False) else Path.cwd()
    in_stub = data / "kit" / "KJA-Kit.json"
    desc = in_stub if in_stub.is_file() else parent / "KJA-Kit.json"
    return Kit(desc, pin["kit_sha256"], assets_dir=parent), desc


def args_for_plan(p):
    for key in ("k1", "k2", "jka", "k1-profile", "profile", "scratch", "downloads"):
        p.add_argument("--" + key, required=True, type=Path)
    p.add_argument("--swtor", type=Path)
    p.add_argument("--select", action="append", default=[])
    p.add_argument("--shortcuts", action=argparse.BooleanOptionalAction, default=True)


def run_cli(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    sub = p.add_subparsers(dest="action")
    discovery = sub.add_parser("find")
    discovery.add_argument("--steam-root", action="append", type=Path)
    discovery.add_argument("--library", action="append", type=Path, default=[])
    for name in ("ui", "fetch", "preflight", "plan", "install"):
        s = sub.add_parser(name)
        s.add_argument("--kit", type=Path)
        s.add_argument("--kit-sha256")
        if name in ("preflight", "plan", "install"):
            args_for_plan(s)
    for name in ("repair", "verify", "recover", "uninstall"):
        s = sub.add_parser(name)
        s.add_argument("--profile", type=Path, required=True)
        if name == "repair":
            s.add_argument("--objects", type=Path, required=True)
        if name == "verify":
            s.add_argument("--swtor", type=Path)
    args = p.parse_args(argv)
    try:
        if args.action == "find":
            result = profiles.discover(args.steam_root, args.library)
        elif args.action in ("repair", "verify", "recover", "uninstall"):
            game = safeguards.local_absolute(args.profile, "the beta folder").resolve(strict=True)
            profiles.require_owned_copy(game)
            if args.action == "repair":
                result = repair_missing(game, args.objects)
            else:
                cmd = ["verify-files" if args.action == "verify" else args.action, "--game", str(game)]
                if args.action == "verify" and args.swtor:
                    cmd.extend(("--swtor", str(args.swtor)))
                return setup_v1.main(cmd)
        else:
            file = getattr(args, "kit", None)
            expected = getattr(args, "kit_sha256", None)
            if bool(file) != bool(expected):
                raise Refused("Supply both the package descriptor and independent SHA-256")
            kit = Kit(file, expected) if file else embedded_kit()[0]
            if args.action == "fetch":
                result = kit.fetch()
            elif args.action in ("preflight", "plan", "install"):
                plan, _, _ = install_plan(kit, args)
                if args.action in ("preflight", "plan"):
                    result = plan
                else:
                    result = install_profile(kit, args, plan)
            else:
                from installer.beta_wizard_v001 import run
                run(kit)
                return 0
        print(json.dumps(result, indent=2, ensure_ascii=False))
        return 2 if isinstance(result, dict) and result.get("status") == "HOLD" else 0
    except (OSError, Refused, ValueError, KeyError, TypeError, URLError) as error:
        print("Setup paused: " + str(error), file=sys.stderr)
        return 3
