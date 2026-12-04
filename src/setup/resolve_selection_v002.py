"""Resolve a KOTOR I first-install selection without opening downloads or games."""
from __future__ import annotations

import argparse
import heapq
import json
import re
import sys
from collections import defaultdict
from pathlib import Path

SCHEMA = "kja.k1.first-install-selection.v1"
HEX = re.compile(r"[0-9a-f]{64}")
MOVIES = {"196_cutscenes-rescaled", "197_remastered-cutscenes"}
HR_MENUS = "188_hr-menus"


def order_condition(when, selected, widescreen):
    return when == "both_selected" or widescreen and (when == "widescreen" or HR_MENUS in selected)


def require(ok, message):
    if not ok:
        raise ValueError(message)


def validate_selection(data):
    require(data["schema"] == SCHEMA and data["campaign"] == "k1", "Wrong selection schema")
    mods = {mod["id"]: mod for mod in data["mods"]}
    require(len(mods) == len(data["mods"]), "Repeated mod ID")
    require(len({m["order"] for m in mods.values()}) == len(mods), "Repeated guide position")
    archives = data["archives"]
    for mod_id, mod in mods.items():
        for target in (mod["requires"] + mod.get("presence_requires", []) + mod["conflicts"]
                       + [e["id"] for e in mod["load_after"]]):
            require(target in mods and target != mod_id, f"{mod_id}: bad relationship to {target}")
        for target in mod["conflicts"]:
            require(mod_id in mods[target]["conflicts"], f"{mod_id}: asymmetric conflict {target}")
        require(all(e["when"] in {"widescreen", "both_selected", "widescreen_menus"} for e in mod["load_after"]),
                f"{mod_id}: unsupported order condition")
        options = mod["options"]
        ids = {option["id"] for option in options["values"]}
        require(len(ids) == len(options["values"]), f"{mod_id}: repeated choice ID")
        require(options["default"] is None or options["default"] in ids, f"{mod_id}: missing default choice")
        allowed = set(mod["archive_ids"])
        require(all(i in archives and archives[i]["mod_id"] == mod_id for i in allowed),
                f"{mod_id}: unrelated acquisition")
        needed = set(options["base_archive_ids"]) | {i for v in options["values"] for i in v["archive_ids"]}
        for branch in options.get("profile_defaults", []):
            require(branch["id"] in ids and branch["if_selected"] in mods
                    and branch["if_selected"] != mod_id, f"{mod_id}: invalid conditional default")
        for branch in mod.get("profile_archives", []):
            require(branch["if_selected"] in mods and branch["if_selected"] != mod_id,
                    f"{mod_id}: invalid conditional archive trigger")
            require(branch["when"] in {"both_selected", "widescreen", "widescreen_menus"},
                    f"{mod_id}: invalid conditional archive condition")
            needed.update(branch["archive_ids"])
        for value in options["values"]:
            for other, alternate in value.get("when_mod_absent", {}).items():
                require(other in mods and other != mod_id, f"{mod_id}: invalid option condition")
                needed.update(alternate)
        require(needed <= allowed, f"{mod_id}: unknown option archive")
        require(type(mod["default_on"]) is bool and type(mod["automatic"]) is bool,
                f"{mod_id}: invalid selection status")
        require(mod["automatic"] or mod["reason"], f"{mod_id}: reason missing")
        if mod_id in MOVIES:
            require(not mod["default_on"] and all(archives[i]["explicit_opt_in"] for i in allowed),
                    f"{mod_id}: cutscene policy not opt-in")
    require(set(archives) == {i for mod in mods.values() for i in mod["archive_ids"]}, "Unowned acquisition row")
    for key, row in archives.items():
        require(key == row["id"], f"{key}: row ID mismatch")
        require(row["bytes"] is None or type(row["bytes"]) is int and row["bytes"] >= 0,
                f"{key}: bad byte count")
        require(row["sha256"] is None or bool(HEX.fullmatch(row["sha256"])), f"{key}: bad digest")
        require(bool(row["reasons"]) == (row["confidence"] == "UNCONFIRMED"), f"{key}: bad acquisition gate")
        require(row["reasons"] or row["sha256"] and row["page"] and row["bytes"] is not None,
                f"{key}: missing admissible acquisition metadata")
    for pair in data["overlaps"]:
        require(pair["earlier"] in mods and pair["later"] in mods and pair["earlier"] != pair["later"],
                "Conflict inventory refers to an unknown pair")
    # Validate the maximal order graph. Every smaller profile is an induced
    # subgraph with the same stable guide-order tie break.
    order_for(data, mods, set(mods), widescreen=True)
    return mods


def order_for(data, mods, selected, widescreen):
    predecessors = {i: set(mods[i]["requires"]) & selected for i in selected}
    for i in selected:
        predecessors[i].update(e["id"] for e in mods[i]["load_after"]
                               if e["id"] in selected and order_condition(e["when"], selected, widescreen))
    for pair in data["overlaps"]:
        earlier, later = pair["earlier"], pair["later"]
        if earlier in selected and later in selected and pair["ordered_paths"]:
            predecessors[later].add(earlier)
    following = defaultdict(list)
    ready = []
    for i, deps in predecessors.items():
        for parent in deps:
            following[parent].append(i)
        if not deps:
            heapq.heappush(ready, (mods[i]["order"], i))
    ordered = []
    while ready:
        _, i = heapq.heappop(ready)
        ordered.append(i)
        for dependent in following[i]:
            predecessors[dependent].remove(i)
            if not predecessors[dependent]:
                heapq.heappush(ready, (mods[dependent]["order"], dependent))
    require(len(ordered) == len(selected), "Cycle in load-after or dependency rules")
    return ordered


def resolve(data, untick=(), tick=(), choices=None, widescreen=False):
    mods = validate_selection(data)
    choices = choices or {}
    untick, tick = set(untick), set(tick)
    unknown = (untick | tick | set(choices)) - set(mods)
    require(not unknown, f"Unknown mod ID(s): {', '.join(sorted(unknown))}")
    require(not (untick & tick), f"Both ticked and unticked: {', '.join(sorted(untick & tick))}")
    selected = ({i for i, mod in mods.items() if mod["default_on"]} | tick) - untick
    cascades = []
    while True:
        dropped = []
        for i in sorted(selected):
            missing = (set(mods[i]["requires"]) | set(mods[i].get("presence_requires", []))) - selected
            if missing:
                dropped.append((i, sorted(missing)))
        if not dropped:
            break
        for i, missing in dropped:
            selected.remove(i)
            cascades.append({"id": i, "unticked_because_requires": missing})

    order = order_for(data, mods, selected, widescreen)
    conflicts = [{"mods": [i, j], "reason": "Choose one of these movie packs."}
                 for i in sorted(selected) for j in mods[i]["conflicts"] if i < j and j in selected]
    pins = data["archives"]
    needed, unresolved, held, options = {}, [], [], {}
    installed_known = 0
    installed_unknown = []
    for i in order:
        item = mods[i]
        menu = item["options"]
        default = next((branch["id"] for branch in menu.get("profile_defaults", [])
                        if branch["if_selected"] in selected), menu["default"])
        key = choices.get(i, default)
        archive_ids = menu["base_archive_ids"]
        if key is not None:
            option = next((o for o in menu["values"] if o["id"] == key), None)
            require(option is not None, f"{i}: unknown option {key}")
            options[i] = key
            archive_ids = option["archive_ids"] + [
                a for other, alternate in option.get("when_mod_absent", {}).items()
                if other not in selected for a in alternate
            ]
            if not option["recipe_bound"]:
                unresolved.append({"id": i, "option": key, "reason": option["reason"]})
        elif menu["requires_input"]:
            unresolved.append({"id": i, "reason": "UNCONFIRMED: Select and verify a version for this mod."})
            # Show a named missing edition as a gap; no other candidate gets queued.
            archive_ids = [a for a in archive_ids if pins[a]["reasons"]]
        archive_ids = [*archive_ids, *(a for branch in item.get("profile_archives", [])
                                        if branch["if_selected"] in selected
                                        and order_condition(branch["when"], selected, widescreen)
                                        for a in branch["archive_ids"])]
        if not item["automatic"]:
            held.append({"id": i, "reason": item["reason"]})
        if item["installed_bytes"] is None or key != menu["default"] or not item["offline_recipe_candidate"]:
            installed_unknown.append(i)
        else:
            installed_known += item["installed_bytes"]
        for a in archive_ids:
            row = pins[a]
            require(not row["explicit_opt_in"] or i in tick, f"{i}: explicit tick required for movie download")
            needed[a] = row

    ignored_choices = sorted(set(choices) - selected)
    for i in ignored_choices:
        require(any(v["id"] == choices[i] for v in mods[i]["options"]["values"]), f"{i}: unknown option {choices[i]}")
    # Identical bytes require only one cached archive, even if a later recipe uses
    # a different name. Unknown pins stay separate and make exact totals unknown.
    byte_ids = {}
    for a, row in needed.items():
        key = row["sha256"] or a
        if key in byte_ids:
            require(row["bytes"] == byte_ids[key], f"Conflicting sizes for archive digest {key}")
        byte_ids[key] = row["bytes"]
    active_pairs = [p for p in data["overlaps"] if p["earlier"] in selected and p["later"] in selected]
    uncertain = [p for p in active_pairs if p["unconfirmed_paths"]]
    gaps = [a for a, r in needed.items() if r["reasons"]]
    awaiting = [a for a in needed if a not in gaps]
    download_known = sum(n for n in byte_ids.values() if n is not None)
    download_unknown = any(n is None for n in byte_ids.values()) or bool(unresolved)
    ready = not (held or conflicts or uncertain or unresolved or gaps)
    return {
        "schema": "kja.k1.resolved-selection.v1",
        "status": ("REFUSED" if conflicts else "READY" if ready else "UNCONFIRMED"),
        "download_authorized": ready,
        "selected": order, "order": order,
        "changes": {"explicit_untick": sorted(untick), "explicit_tick": sorted(tick),
                    "dependency_untick": cascades, "ignored_choices": ignored_choices},
        "options": options, "option_holds": unresolved, "install_holds": held, "conflicts": conflicts,
        "page_order_overlap_pairs": sum(bool(p["ordered_paths"]) for p in active_pairs),
        "unconfirmed_overlap_pairs": [{"earlier": p["earlier"], "later": p["later"],
                                       "paths": p["unconfirmed_paths"]} for p in uncertain],
        "candidate_archive_ids": list(needed),
        "indexed_download_candidates": awaiting,
        "download_gap_ids": gaps,
        "authorized_download_ids": awaiting if ready else [],
        "download_bytes": None if download_unknown else download_known,
        "download_known_bytes": download_known,
        "installed_bytes": None if installed_unknown else installed_known,
        "indexed_copy_payload_bytes": installed_known,
        "installed_size_pending_mods": installed_unknown,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("selection", type=Path)
    parser.add_argument("untick", nargs="*")
    parser.add_argument("--tick", action="append", default=[], metavar="MOD_ID")
    parser.add_argument("--option", action="append", default=[], metavar="MOD_ID=OPTION_ID")
    parser.add_argument("--widescreen", action="store_true", help="Preview the guide's widescreen order constraints")
    parser.add_argument("--preview", action="store_true", help="Exit zero on held selections for UI rehearsal")
    args = parser.parse_args()
    try:
        require(args.selection.is_absolute(), "Selection file path must be absolute")
        choices = {}
        for option in args.option:
            mod_id, sep, value = option.partition("=")
            require(bool(sep and value and mod_id not in choices), f"Invalid or repeated option {option}")
            choices[mod_id] = value
        data = json.loads(args.selection.read_text(encoding="utf-8-sig"))
        receipt = resolve(data, args.untick, args.tick, choices, args.widescreen)
    except (OSError, ValueError, TypeError, KeyError) as exc:
        print(json.dumps({"status": "REFUSED", "error": str(exc), "authorized_download_ids": []}))
        return 2
    print(json.dumps(receipt, ensure_ascii=True, indent=2))
    return 0 if receipt["status"] == "READY" or args.preview and receipt["status"] == "UNCONFIRMED" else 2


if __name__ == "__main__":
    sys.exit(main())

