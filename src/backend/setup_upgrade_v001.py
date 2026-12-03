"""Launcher's signed Full Setup entry. UPDATE01 owns writes and recovery."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys

from cryptography.exceptions import InvalidSignature

from installer import delta_release_v001 as delta, delta_update_v002 as updater
from installer import profile_v1, public_update_v1 as public, release_v1, transaction_v1 as tx
from installer.common_v1 import Refused, contained, digest, hash_value, no_links
from installer.lease_v1 import lease

MANIFEST = "setup-manifest-v1.json"
SIGNATURE = "setup-manifest-v1.sig"
IMAGE = "KJA-Setup.exe"
LIMIT = 8192
ASSET_LIMIT = 1_900_000_000


def bounded(path, size):
    with path.open("rb") as stream:
        data = stream.read(size + 1)
    if not 0 < len(data) <= size:
        raise Refused("Unexpected Setup metadata size.")
    return data


def unique(pairs):
    result = dict(pairs)
    if len(pairs) != len(result):
        raise Refused("Duplicate Setup metadata field.")
    return result


def read_envelope(folder, trust, track):
    config, key = delta.trust(trust)
    raw = bounded(contained(folder, MANIFEST), LIMIT)
    signature = bounded(contained(folder, SIGNATURE), 384)
    try:
        key.verify(signature, raw, *delta.rsa_parameters())
    except InvalidSignature as error:
        raise Refused("Setup manifest signature verification failed.") from error
    value = json.loads(raw, object_pairs_hook=unique)
    if (set(value) != {"schema", "repository", "channel", "track", "version", "baseIndexSha256",
                       "baseManifestSha256", "indexSha256", "deltaSha256", "setup"}
            or type(value["schema"]) is not int or value["schema"] != 1
            or value["repository"] != config["repository"] or value["channel"] != config["channel"]
            or value["track"] != track):
        raise Refused("Setup offer is outside this release channel or has invalid fields.")
    delta.version(value["version"])
    for field in ("baseIndexSha256", "baseManifestSha256", "indexSha256", "deltaSha256"):
        hash_value(value[field])
    setup = value["setup"]
    if (set(setup) != {"name", "bytes", "sha256"} or setup["name"] != IMAGE
            or not delta.is_int(setup["bytes"], 1, ASSET_LIMIT)):
        raise Refused("Invalid Setup executable identity.")
    hash_value(setup["sha256"])
    return value


def check_delta(offer, candidate):
    expected = (offer["version"], offer["baseIndexSha256"], offer["baseManifestSha256"], offer["indexSha256"])
    actual = (candidate["version"], candidate["baseIndexSha256"], candidate["baseManifestSha256"],
              candidate["index"]["sha256"])
    if actual != expected:
        raise Refused("Setup and signed update identities disagree.")


def protect_settings(spec, current):
    # SettingsStore edits these files. STATEMATCH excludes saves and JA preferences.
    # Refuse an old ledger that claimed these player files, instead of rewriting it.
    blocked = {"game/swkotor.ini", "game/swkotor2.ini", "game/patches/kja_bridge.ini"}
    preferences = {"/base/jaconfig.cfg", "/base/jampconfig.cfg"}
    prefixes = ("game/saves/", "game/cloudsaves/")
    rows = [row["target"] for row in spec["files"] + current["files"]] + spec.get("retirements", [])
    for name in rows:
        name = name.casefold()
        if (name in blocked or name.startswith(prefixes)
                or (name.startswith("runtime/") and
                    (any(name.endswith(leaf) for leaf in preferences)
                     or any(segment in name.split("/") for segment in ("saves", "cloudsaves", "save", "profiles"))))):
            raise Refused("A package ledger claims a protected save or preference path.")


def run(args, *, image, binding, trust, find_jka=None, checkpoint=None):
    for value in (args.game, args.offer, image):
        if not value.is_absolute():
            raise Refused("Setup needs absolute installation and offer paths.")
    root = no_links(args.game).resolve(strict=True)
    folder = no_links(args.offer).resolve(strict=True)
    image = no_links(image).resolve(strict=True)
    if folder.is_relative_to(root) or root.is_relative_to(folder):
        raise Refused("Keep the verified offer outside the installation.")
    if not (root / ".kja/current.json").is_file():
        raise Refused("This operation needs an installed predecessor.")
    offer = read_envelope(folder, trust, "tester" if args.tester else "public")
    if (image != contained(folder, IMAGE) or image.stat().st_size != offer["setup"]["bytes"]
            or digest(image) != offer["setup"]["sha256"]):
        raise Refused("The running Setup image does not match this signed offer.")
    if (binding["repository"], binding["channel"], binding["version"], binding["indexSha256"]) != (
            offer["repository"], offer["channel"], offer["version"], offer["indexSha256"]):
        raise Refused("The frozen Setup enrollment is for another release.")
    if offer["baseIndexSha256"] == offer["indexSha256"]:
        raise Refused("A Setup offer must advance the installed release index.")
    if sha256(bounded(contained(folder, delta.MANIFEST), delta.MANIFEST_LIMIT)).hexdigest() != offer["deltaSha256"]:
        raise Refused("Setup is bound to a different signed update manifest.")
    candidate = delta.read_offer(folder, trust)
    check_delta(offer, candidate)
    index = delta.checked_asset(folder, candidate["index"])
    spec = release_v1.load(index, offer["indexSha256"])

    with lease(root, recovery=True):
        public.require_idle(root)
        current = tx.current(root)
        if not current or current["status"] != "COMMITTED":
            raise Refused("The installed predecessor receipt is unavailable.")
        if current["release_index_sha256"] not in (offer["baseIndexSha256"], offer["indexSha256"]):
            raise Refused("Setup expects a different installed predecessor.")
        # UPDATE01 may have stopped after publishing or mid-transaction.
        # Only enter its recovery after validating the offer and installed index.
        recovered = updater.recover_interrupted(root)
        current = tx.current(root)
        version = current.get("public_version")
        if current["release_index_sha256"] == offer["indexSha256"] and version == offer["version"]:
            tx.verify_rows(root, current["files"])
            return {"status": "ALREADY_CURRENT", "version": version}
        if (current["release_index_sha256"] != offer["baseIndexSha256"] or
                current["manifest_sha256"] != offer["baseManifestSha256"] or
                delta.version(offer["version"]) <= delta.version(version)):
            raise Refused("Setup requires a newer offer for the exact installed predecessor.")
        if recovered:
            return {"status": "RECOVERED", "version": version}
        protect_settings(spec, current)
        if find_jka is None:
            found = profile_v1.discover(appids=("6020",))
            if len(found) != 1:
                raise Refused("Setup needs one supported Jedi Academy Steam installation.")
            jka = Path(found[0]["path"])
        else:
            jka = find_jka()
        args.game, args.offer, args.jka, args.steam_root = root, folder, jka, None
        # Bind the verified v2 identity to the bytes loaded by UPDATE01 itself.
        return updater.apply(args, trust=trust, checkpoint=checkpoint, expected_index=offer["indexSha256"])


def cli(argv, *, image=None, binding=None, trust=None, find_jka=None, checkpoint=None):
    parser = argparse.ArgumentParser(prog="KJA Setup launcher-upgrade", description=__doc__)
    parser.add_argument("--game", required=True, type=Path)
    parser.add_argument("--offer", required=True, type=Path)
    parser.add_argument("--swtor", type=Path)
    parser.add_argument("--tester", action="store_true")
    args = parser.parse_args(argv)
    if image is None:
        if not getattr(sys, "frozen", False):
            raise Refused("Only the enrolled frozen Full Setup can apply a launcher offer.")
        from setup_upgrade_pin_v001 import BINDING
        binding = BINDING
        image = Path(sys.executable)
        trust = Path(__file__).parent / "installer/data/update_trust_v001.json"
    result = run(args, image=image, binding=binding, trust=trust, find_jka=find_jka, checkpoint=checkpoint)
    print(json.dumps({"status": result["status"]}))
    return 0 if result["status"] in ("VERIFIED", "VERIFIED_COMMIT_RECOVERED", "ALREADY_CURRENT", "RECOVERED") else 2
