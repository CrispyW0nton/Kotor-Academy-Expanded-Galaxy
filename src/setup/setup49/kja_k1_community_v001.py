"""Optional KOTOR I additions in the signed stock Setup. Never infer eligibility from the guide."""
import json
import math
import queue
import sys
import threading

import kja_setup_feedback_v001 as ui
from kja_direct_setup_v020c import UI_FONT
import kja_usermods_v003 as mods

v1 = mods.v1
ANSWER = "game/.kja/state/k1-community-answer-v1.json"
UPDATE = "game/.kja/state/k1-community-update-v1.json"
# Installer supplies only reviewed, independently selectable, default-option archives in load order.
# Key = (release index SHA-256, manifest rows SHA-256). Values = tuples of downloader rows
# with title, name, bytes, sha256 and page. No private recipe, installed folder or mutable feed.
APPROVED = {}


def available(root, binding):
    receipt = v1.read_json(v1.inside(root, v1.RECEIPT), {})
    if (receipt.get("index_sha256"), receipt.get("manifest_sha256")) != binding:
        return ()
    rows = APPROVED.get(binding, ())
    if not rows or not v1.inside(root, "k1game/swkotor2.exe").is_file():
        return ()
    if (len({v1.filename(r["name"]).casefold() for r in rows}) != len(rows)
            or len({r["sha256"] for r in rows}) != len(rows)
            or any(not v1.SHA.fullmatch(r["sha256"]) or not r["page"].startswith("https://")
                   or type(r["bytes"]) is not int or r["bytes"] < 1 for r in rows)):
        raise mods.Blocked("Invalid community list.")
    present = {r["archive_sha256"] for r in v1.read_json(v1.inside(root, v1.STORE + "/mods.json"), [])
               if r["campaign"] == "k1"}
    return tuple(r for r in rows if r["sha256"] not in present)


def mark_update(root):
    try:
        receipt = v1.read_json(v1.inside(root, v1.RECEIPT))
        v1.write_json(v1.inside(root, UPDATE), {"index": receipt["index_sha256"]})
    except (OSError, KeyError, TypeError, ValueError, AttributeError, mods.Blocked):
        pass  # An older running Launcher may be replaced by this update. Never fail it for UI state.


def estimate(rows):
    size = sum(r["bytes"] for r in rows)
    return f"{math.ceil(size / 1e6):,} MB download  ·  About {math.ceil(size / 150e6):,} min at 20 Mbps"


def choose(parent, rows, fresh):
    import tkinter as tk
    from tkinter import ttk
    box = tk.Toplevel(parent)
    box.title("KOTOR I community mods")
    if fresh:
        box.transient(parent)
    ttk.Label(box, text="Add the KOTOR I community mod list?", font=(UI_FONT, 14, "bold")).pack(
        anchor="w", padx=18, pady=(16, 5))
    ttk.Label(box, text="Adding mods during a playthrough can affect existing saves. "
              "Start a new game for the full set." + (" Review your selection in the launcher." if fresh else ""),
              wraplength=490).pack(anchor="w", padx=18)
    frame = ttk.Frame(box)
    frame.pack(fill="x", padx=18, pady=10)
    listing = tk.Listbox(frame, selectmode="multiple", exportselection=False, height=min(12, len(rows)), width=64)
    scroll = ttk.Scrollbar(frame, command=listing.yview)
    scroll.pack(side="right", fill="y")
    listing.configure(yscrollcommand=scroll.set)
    for row in rows:
        listing.insert("end", f'{row["title"]}   ·   {ui.file_bytes(row["bytes"])}')
    listing.pack(fill="x", expand=True)
    label = ttk.Label(box, text="Full list  ·  " + estimate(rows))
    label.pack(anchor="w", padx=18)
    selected = []
    bar = ttk.Frame(box)
    bar.pack(pady=14)

    def finish(items):
        selected.extend(items)
        box.destroy()

    def changed(event):
        items = [rows[i] for i in listing.curselection()]
        label.configure(text=estimate(items) if items else "Full list  ·  " + estimate(rows))
        pick.configure(state="normal" if items else "disabled")

    ttk.Button(bar, text="Choose all", command=lambda: finish(rows)).pack(side="left")
    pick = ttk.Button(bar, text="Add selected", state="disabled",
                      command=lambda: finish([rows[i] for i in listing.curselection()]))
    pick.pack(side="left", padx=10)
    listing.bind("<<ListboxSelect>>", changed)
    skip = ttk.Button(bar, text="Skip" if fresh else "Cancel", command=box.destroy)
    skip.pack(side="left")
    box.bind("<Escape>", lambda event: box.destroy())
    box.grab_set()
    skip.focus_set()
    parent.wait_window(box)
    return selected


def new_install(parent, dest):
    try:
        root = v1.install_location(dest)
        receipt = v1.read_json(v1.inside(root, v1.RECEIPT))
        binding = receipt["index_sha256"], receipt["manifest_sha256"]
        path = v1.inside(root, ANSWER)
        rows = available(root, binding)
        if not rows or path.exists() or v1.running_game(root):
            return ""
        return "Open Mods in the launcher to choose KOTOR I community downloads."
    except (OSError, KeyError, ValueError, TypeError, AttributeError, mods.Blocked):
        return "Open Mods in the launcher to check KOTOR I choices."


class Draft(mods.Manager):
    def write_mods(self):
        # Manager.add inspects and caches each archive. Publish only inside the reviewed transaction.
        pass


def plan(root, binding, rows, download, feedback, control, token=None):
    manager = Draft(root)
    with manager.locked(recover_pending=False), manager.workspace() as work:
        manager.stopped()
        manager.update_idle()
        manager.require_private_idle()
        manager.require_texture_trial_restored()
        allowed = available(root, binding)
        if ((manager.release.index_sha256, manager.release.rows_sha256) != binding
                or not manager.release.launcher_aware or not rows
                or any(row not in allowed for row in rows)):
            raise mods.Blocked("The release or selection changed.")
        missing = [r for r in rows if v1.digest(manager.state("archives/" + r["sha256"])) != r["sha256"]]
        if missing:
            v1.ensure_space(root, 2 * sum(row["bytes"] for row in missing))
            if token:
                raise mods.Blocked("Archive changed.")
            _, failed = download(missing, work / "downloads", lambda line: None, "mods",
                                 feedback, control, strict=True, work=work / "reports")
            control.check()
            if failed:
                raise mods.Blocked("Download incomplete.")
        feedback("phase", "Applying KOTOR I mods" if token else "Checking KOTOR I mods",
                 "Setup is verifying the selected archives and their file changes.")
        ids = set()
        for i, row in enumerate(rows):
            sha = row["sha256"]
            path = v1.inside(work, "downloads/" + row["name"]) if row in missing else manager.state("archives/" + sha)
            control.check()
            if v1.size(path) != row["bytes"] or v1.digest(path) != sha:
                raise mods.Blocked("Archive check failed.")
            area = work / f"archive-{i}"
            area.mkdir()
            mod = manager.add(path, "k1", area)
            if mod["archive_sha256"] != sha or not mod["enabled"]:
                raise mods.Blocked("Archive does not match.")
            mod.update(id=sha[:32], name=row["title"], source="k1-community")
            ids.add(mod["id"])
        manager.validate_state()
        result = manager.reviewed_player_mods(work, token is not None, token, community_ids=ids)
        if result["blocked"] or not result.get("plan_token") or (token and not result.get("applied")):
            raise mods.Blocked("Review required.")
        return result


def install(window, root, binding, rows, download):
    import tkinter as tk
    from tkinter import ttk
    events = queue.Queue()
    control, progress = ui.DownloadControl(), ui.Progress("download")
    progress.event("phase", "Preparing KOTOR I mods", estimate(rows))
    window.title("Kotor Academy Setup · KOTOR I")
    headline = ttk.Label(window, font=(UI_FONT, 14, "bold"))
    headline.pack(anchor="w", padx=18, pady=(18, 6))
    detail = ttk.Label(window, wraplength=530, width=76)
    detail.pack(anchor="w", padx=18)
    clock = ttk.Label(window)
    clock.pack(anchor="w", padx=18, pady=8)
    files = tk.Listbox(window, height=10, width=80)
    bar = ttk.Frame(window)
    bar.pack(pady=14)
    result = []
    preview = None

    def worker(token):
        try:
            report = plan(root, binding, rows, download, lambda *args: events.put(args), control, token)
            events.put(("done" if token else "review", report))
        except ui.DownloadCancelled:
            events.put(("cancel",))
        except (Exception, SystemExit):
            events.put(("failed",))

    def cancel():
        if preview is not None:
            window.destroy()
        elif control.cancel():
            stop.configure(state="disabled")
            detail.configure(text="Stopping after the current check…")

    def apply():
        nonlocal preview
        control.begin_install()
        token = preview["plan_token"]
        preview = None
        files.pack_forget()
        commit.pack_forget()
        stop.configure(state="disabled")
        progress.event("phase", "Applying KOTOR I mods", "Checking the reviewed plan again. Leave Setup open.")
        threading.Thread(target=worker, args=(token,), daemon=True).start()
        pump()

    def pump():
        nonlocal preview
        try:
            for _ in range(300):
                kind, *args = events.get_nowait()
                if kind == "cancel" or (kind == "review" and control.cancelled):
                    window.destroy()
                    return
                if kind in ("failed", "done"):
                    result.append(kind == "done")
                    headline.configure(text="KOTOR I mods installed" if result[0] else "Setup could not finish")
                    detail.configure(text="Return to the launcher to play." if result[0] else
                                     "Check your downloads and review conflicts in Mods before trying again.")
                    clock.configure(text="")
                    stop.configure(text="Close", command=window.destroy, state="normal")
                    window.protocol("WM_DELETE_WINDOW", window.destroy)
                    stop.focus_set()
                    return
                if kind == "review":
                    preview = args[0]
                    headline.configure(text="Review KOTOR I mods")
                    detail.configure(text=f'{len(rows)} mods · {len(preview["changes"])} file changes. '
                                     "Start a new game for the full set.")
                    clock.configure(text="")
                    for row in rows:
                        files.insert("end", row["title"])
                    for row in preview["changes"]:
                        action = "Remove" if row["after"] is None else "Replace" if row["before"] else "Add"
                        files.insert("end", action + " · " + row["path"].split("/")[-1])
                    files.pack(before=bar, padx=18, fill="x")
                    commit.pack(side="left", padx=10)
                    stop.focus_set()
                    return
                progress.event(kind, *args)
        except queue.Empty:
            pass
        title, body, timing = progress.view()
        headline.configure(text=title)
        if not control.cancelled:
            detail.configure(text=body)
        clock.configure(text=timing)
        window.after(150, pump)

    stop = ttk.Button(bar, text="Cancel", command=cancel)
    stop.pack(side="left")
    commit = ttk.Button(bar, text="Apply", command=apply)
    window.protocol("WM_DELETE_WINDOW", cancel)
    window.deiconify()
    threading.Thread(target=worker, args=(None,), daemon=True).start()
    pump()
    window.mainloop()
    return result[0] if result else None


def dispatch(args, dest, download):
    reply = {"ok": False}
    try:
        mode, index, digest, flag = args
        single = mode.startswith("pick-") and v1.SHA.fullmatch(mode[5:])
        if flag != "--json" or (not single and mode not in ("info", "saved", "add", "choose", "resume")):
            raise ValueError()
        root = v1.install_location(dest)
        binding = index, digest
        rows = available(root, binding)
        if single:
            rows = tuple(r for r in rows if r["sha256"] == mode[5:])
        if mode in ("saved", "resume"):
            path = v1.inside(root, ANSWER)
            saved = v1.read_json(path)
            rows = tuple(r for r in rows if r["sha256"] in saved["selected"])
            if (saved["choice"] != "pending" or saved["index"] != index or
                    [r["sha256"] for r in rows] != saved["selected"]):
                raise ValueError()
        if mode in ("info", "saved"):
            reply = {"ok": True, "bytes": sum(r["bytes"] for r in rows),
                     "available": [{key: row[key] for key in ("title", "sha256", "bytes")} for row in rows]}
        elif rows and not v1.running_game(root):
            import tkinter as tk
            window = tk.Tk()
            window.withdraw()
            if mode == "choose":
                rows = choose(window, rows, False)
            if rows:
                done = install(window, root, binding, rows, download)
                reply = {"ok": done is not False, "installed": done is True}
                if done and mode == "resume":
                    v1.write_json(path, {"choice": "resume"})
            else:
                window.destroy()
                reply = {"ok": True, "installed": False}
    except Exception:
        pass  # No exception text or local paths on the launcher wire.
    print(json.dumps(reply), flush=True)
    return 0 if reply["ok"] else 2
