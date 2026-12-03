"""Direct installer hand-over: commit identity and the per-Windows-user selection for an installed pair."""
import argparse
import json
import os
from pathlib import Path
import secrets
import sys

from installer import transaction_v1 as tx
from installer.common_v1 import Refused, digest, hash_value, write_json
from installer.lease_v1 import lease
from installer.portable_profile_v001 import BUILD, HOSTS, bind_selected, frozen_owner, physical, read_authority, under

ERRORS = (OSError, RuntimeError, ValueError, KeyError, TypeError, AttributeError)


def commit(game, args):
    exe = digest(under(game, "swkotor2.exe"))
    with lease(game):
        tx.no_update(game)
        previous = tx.admission_record(game)
        same = previous and all(previous.get(key) == value for key, value in (
            ("status", "COMMITTED"), ("build", args.build), ("exe_sha256", exe),
            ("manifest_sha256", args.manifest_sha256), ("release_index_sha256", args.index_sha256),
            ("public_version", args.version)))
        if same:
            return previous["transaction"]
        control = tx.control(game)
        txn = secrets.token_hex(16)
        folder = control / "transactions" / txn
        folder.mkdir(parents=True)
        receipt = {"schema": 1, "status": "COMMITTED", "transaction": txn, "root": str(Path(game).resolve()),
                   "build": args.build, "exe_sha256": exe, "manifest_sha256": hash_value(args.manifest_sha256),
                   "release_index_sha256": hash_value(args.index_sha256), "profile": {"exe_sha256": exe},
                   "critical": [], "launch": {"qualified": False}, "files": [], "shortcuts": [],
                   "previous_transaction": previous["transaction"] if previous else None,
                   "public_version": args.version, "direct_install": True}
        write_json(folder / "receipt.json", receipt)
        admission = {key: receipt[key] for key in ("schema", "status", "transaction", "root", "build", "exe_sha256",
                                                   "manifest_sha256", "release_index_sha256", "critical")}
        admission["receipt_sha256"] = digest(folder / "receipt.json")
        admission["public_version"] = args.version
        write_json(folder / "admission.json", admission)
        write_json(control / "current.json", {"receipt": f"transactions/{txn}/receipt.json",
                                              "sha256": digest(folder / "receipt.json"),
                                              "admission": f"transactions/{txn}/admission.json",
                                              "admission_sha256": digest(folder / "admission.json")}, replace=True)
        return txn


def modules(game):
    """Print the module verdicts of both hosts (used to pin a build and to report repairs)."""
    job, _, hosts = read_authority(game)
    os.environ["KJA_MODRT_NO_LEGACY"] = "1"
    output = {}
    for name in HOSTS:
        roots = hosts[name]
        if name == "k1":
            import check_modules_k1_v004 as checker
        else:
            import check_modules_MODRT01_v002 as checker
        result = checker.check(roots["game"], roots["base"], roots["home"], log=lambda line: None, memo=None)
        output[name] = {"idle_present": result["idle_present"], "modules": result["modules"]}
    return output


def main(argv):
    parser = argparse.ArgumentParser(prog="KotorAcademy direct enrollment")
    parser.add_argument("operation", choices=("portable-enroll", "portable-modules"))
    parser.add_argument("--game", type=Path, required=True)
    for role in ("k1", "k2", "jka", "swtor"):
        parser.add_argument("--" + role, type=Path)
    parser.add_argument("--build")
    parser.add_argument("--version")
    parser.add_argument("--index-sha256")
    parser.add_argument("--manifest-sha256")
    parser.add_argument("--out", type=Path)
    args = parser.parse_args(argv)
    try:
        game = physical(args.game)
        frozen_owner(game)
        read_authority(game)
        if args.operation == "portable-modules":
            text = json.dumps(modules(game), sort_keys=True)
            if args.out:
                args.out.write_text(text, encoding="utf-8")
            else:
                print(text, flush=True)
            return 0
        if not all((args.k1, args.k2, args.jka, args.swtor, args.build, args.version, args.index_sha256,
                    args.manifest_sha256)):
            raise Refused("Enrollment needs the four selected folders and the release identity.")
        txn = commit(game, args)
        bind_selected(game, {"k1": args.k1, "k2": args.k2, "jka": args.jka, "swtor": args.swtor}, replace=True)
        print(json.dumps({"status": "ENROLLED", "transaction": txn, "version": args.version,
                          "authority_sha256": BUILD["authority_sha256"]}), flush=True)
        return 0
    except ERRORS as error:
        print("Kotor Academy refused: " + str(error), file=sys.stderr, flush=True)
        return 3
