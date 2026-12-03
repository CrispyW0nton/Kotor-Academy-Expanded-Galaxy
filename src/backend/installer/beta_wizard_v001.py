"""Tk setup front end, with exact receipts and browser-only author acquisition."""
import contextlib
import io
from pathlib import Path
from queue import Empty, Queue
from threading import Thread
from types import SimpleNamespace
import webbrowser

from installer import addon_plan_v001 as addons, beta_setup_v001 as service
from installer.common_v1 import Refused, contained
from installer import install_safeguards_v002 as safeguards
from installer.profile_setup_v001 import discover


def run(kit):
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk

    root = tk.Tk()
    root.title("Kotor Academy Beta Setup")
    root.geometry("960x730")
    root.minsize(820, 620)
    tabs = ttk.Notebook(root)
    tabs.pack(fill="both", expand=True, padx=14, pady=(14, 6))
    home, mods, plan = [ttk.Frame(tabs, padding=14) for _ in range(3)]
    for page, name in ((home, "Game folders"), (mods, "Optional mods"), (plan, "Review and install")):
        tabs.add(page, text=name)

    ttk.Label(home, text=service.FIRST_RUN, wraplength=770, justify="left").pack(anchor="w", pady=(0, 12))
    field_box = ttk.Frame(home)
    field_box.pack(fill="x")
    field_box.columnconfigure(1, weight=1)
    field_names = (
        ("k1", "KOTOR I owned source"), ("k2", "KOTOR II owned source"), ("jka", "Jedi Academy owned source"),
        ("swtor", "SWTOR (blank to detect)"), ("k1_profile", "Qualified KOTOR I campaign folder"),
        ("profile", "Separate KOTOR II beta folder"), ("scratch", "New work and repair-object folder"),
        ("downloads", "Author archives folder"),
    )
    fields, controls = {}, []
    for index, (key, title) in enumerate(field_names):
        value = fields[key] = tk.StringVar()
        ttk.Label(field_box, text=title).grid(row=index, column=0, sticky="w", padx=(0, 12), pady=3)
        ttk.Entry(field_box, textvariable=value).grid(row=index, column=1, sticky="ew", pady=3)
        ttk.Button(field_box, text="Browse…", command=lambda v=value: choose(v)).grid(row=index, column=2, padx=(8, 0))
    fields["downloads"].set(str(Path.home() / "Downloads"))
    shortcuts = tk.BooleanVar(value=True)
    ttk.Checkbutton(home, text="Create Kotor Academy shortcuts", variable=shortcuts).pack(anchor="w", pady=10)

    def choose(variable):
        selected = filedialog.askdirectory(mustexist=False, parent=root)
        if selected:
            variable.set(selected)

    edition = tk.StringVar(value="steam")
    row = ttk.Frame(home)
    row.pack(fill="x", pady=(4, 10))
    ttk.Label(row, text="Store or media").pack(side="left", padx=(0, 7))
    chooser = ttk.Combobox(row, values=("steam", "gog", "disc"), state="readonly", textvariable=edition, width=10)
    chooser.pack(side="left")
    hint = ttk.Label(home, text=service.inspect_edition(edition.get()), wraplength=770)
    hint.pack(anchor="w")
    chooser.bind("<<ComboboxSelected>>", lambda _: hint.configure(text=service.inspect_edition(edition.get())))

    selections = {}
    item_map = {}
    mod_views = ttk.Notebook(mods)
    mod_views.pack(fill="both", expand=True)

    def table(title):
        page = ttk.Frame(mod_views, padding=8)
        mod_views.add(page, text=title)
        tree = ttk.Treeview(page, columns=("campaign", "title", "state"), show="headings", selectmode="browse", height=11)
        for col, label, width in (("campaign", "Game", 72), ("title", "Mod", 350), ("state", "Status", 260)):
            tree.heading(col, text=label)
            tree.column(col, width=width, stretch=(col != "campaign"))
        scrollbar = ttk.Scrollbar(page, orient="vertical", command=tree.yview)
        tree.configure(yscrollcommand=scrollbar.set)
        scrollbar.pack(side="right", fill="y")
        tree.pack(side="left", fill="both", expand=True)
        return tree

    packaged = table("Packaged")
    recommended = table("Recommended downloads")
    blocked = table("Incompatible")
    for entry in kit.catalog["entries"]:
        cid = entry["id"]
        if entry["route"] == "PACKAGED":
            tree = packaged
            selections[cid] = bool(entry["default_selected"])
            status = "Selected" if selections[cid] else "Optional"
        elif entry.get("recommendation"):
            tree = recommended
            selections[cid] = False
            status = "Manual prerequisite" if entry["recommendation"]["adapter"] == "PREREQUISITE" else "Check archive"
        else:
            continue
        name = entry["title"]
        if tree is packaged and entry["credit"]:
            name += " — " + entry["credit"]
        tree.insert("", "end", iid=cid, values=(entry["game"].upper(), name, status))
        item_map[cid] = entry
    if not packaged.get_children():
        packaged.insert("", "end", iid="none", values=("", "No verified packaged add-ons are listed for this candidate", ""))
    for cid, reason in kit.catalog["known_incompatible"].items():
        entry = next((r for r in kit.catalog["entries"] if r["id"] == cid.split("#")[0]), None)
        blocked.insert("", "end", iid=cid, values=(cid.split(":")[0].upper(), entry["title"] if entry else cid, reason))

    details = ttk.Label(mods, wraplength=780, justify="left")
    details.pack(anchor="w", pady=7)
    action_row = ttk.Frame(mods)
    action_row.pack(fill="x")
    archive_choice = tk.StringVar()
    source_choice = ttk.Combobox(action_row, state="readonly", textvariable=archive_choice, width=16)
    source_choice.pack(side="left", padx=(0, 8))

    proposed = ttk.Label(plan, wraplength=780, justify="left")
    proposed.pack(anchor="w", pady=(0, 7))
    output = tk.Text(plan, wrap="word", height=17, state="disabled")
    output.pack(fill="both", expand=True)
    plan_actions = ttk.Frame(plan)
    plan_actions.pack(fill="x", pady=8)
    status = tk.StringVar(value="Select your game folders to begin.")
    ttk.Label(root, textvariable=status, anchor="w", padding=(14, 5)).pack(fill="x", side="bottom")

    events = Queue()
    busy = False
    reviewed = None
    last_action, last_failed = "setup", False
    watch_busy = False
    archive_status = {}
    archive_stamps = {}

    def button(parent, title, action):
        b = ttk.Button(parent, text=title, command=action)
        b.pack(side="left", padx=(0, 6))
        controls.append(b)
        return b

    def background(title, work, completed, *, action=None):
        nonlocal busy, last_action, last_failed
        if busy:
            return
        busy = True
        if action is not None:
            last_action, last_failed = action, False
        status.set(title)
        for control in controls:
            control.state(["disabled"])

        def worker():
            try:
                events.put(("complete", completed, work()))
            except Exception as error:
                events.put(("error", None, str(error)))

        Thread(target=worker, daemon=True).start()

    def drain():
        nonlocal busy, watch_busy, last_failed
        while True:
            try:
                kind, completed, value = events.get_nowait()
            except Empty:
                break
            if kind == "status":
                status.set(value)
            elif kind == "watch":
                watch_busy = False
                archive_status.clear()
                archive_status.update(value)
                for cid in recommended.get_children():
                    if selections[cid]:
                        recommended.set(cid, "state", "Selected")
                    elif cid in value:
                        recommended.set(cid, "state", value[cid])
            elif kind == "watch_error":
                watch_busy = False
                status.set(value)
            else:
                busy = False
                for control in controls:
                    control.state(["!disabled"])
                if kind == "error":
                    last_failed = True
                    status.set("Setup paused")
                    messagebox.showerror("Setup paused", value, parent=root)
                else:
                    status.set("Check complete")
                    completed(value)
        root.after(100, drain)

    def write_results(lines):
        output.configure(state="normal")
        output.delete("1.0", "end")
        output.insert("end", "\n".join(lines))
        output.configure(state="disabled")

    def selection():
        active = mod_views.index("current")
        tree = (packaged, recommended, blocked)[active]
        row = tree.selection()
        return tree, row[0] if row else None

    def show_selection(event=None):
        tree, cid = selection()
        source_choice["values"] = ()
        archive_choice.set("")
        if tree is blocked and cid:
            details.configure(text=kit.catalog["known_incompatible"][cid])
            return
        entry = item_map.get(cid)
        if not entry:
            details.configure(text="")
            return
        rec = entry.get("recommendation")
        if rec:
            values = [f"Author page {i + 1}" for i in range(len(rec["archives"]))]
            source_choice["values"] = values
            if values:
                source_choice.current(0)
            author = (entry["credit"] + ". ") if entry["credit"] else ""
            details.configure(text=author + rec["why"] + " " + rec["choice"])
        else:
            details.configure(text=entry["title"] + (" — " + entry["credit"] if entry["credit"] else ""))

    def toggle():
        tree, cid = selection()
        if cid not in selections:
            return
        if tree is recommended and not selections[cid] and archive_status.get(cid) != "Archive verified":
            messagebox.showinfo("Archive required", archive_status.get(cid, "Wait for the exact archive or choose another mod."), parent=root)
            return
        selections[cid] = not selections[cid]
        tree.set(cid, "state", "Selected" if selections[cid] else archive_status.get(cid, "Optional"))

    def author_page():
        tree, cid = selection()
        row = item_map.get(cid)
        if not row:
            return
        rec = row.get("recommendation")
        index = max(source_choice.current(), 0)
        url = rec["archives"][index]["page"] if rec else row["links"][0]
        try:
            webbrowser.open(addons.browser_url(url), new=2)
        except (OSError, Refused) as error:
            messagebox.showerror("Could not open the author page", str(error), parent=root)

    for tree in (packaged, recommended, blocked):
        tree.bind("<<TreeviewSelect>>", show_selection)
    mod_views.bind("<<NotebookTabChanged>>", show_selection)
    button(action_row, "Toggle selected mod", toggle)
    button(action_row, "Open author page", author_page)

    def watch():
        nonlocal watch_busy
        base = Path(fields["downloads"].get().strip()) if fields["downloads"].get().strip() else None
        if base is not None and base.is_dir() and not watch_busy and not busy and tabs.index("current") == 1:
            watch_busy = True
            ids = recommended.get_children()

            def poll():
                try:
                    results = {}
                    for cid in ids:
                        rec = item_map[cid]["recommendation"]
                        recipe = kit.bindings["recipes"].get(cid)
                        if rec["adapter"] == "PREREQUISITE":
                            results[cid] = "Manual prerequisite"
                        elif not recipe or recipe.get("status") != "TESTED" or recipe.get("adapter") != "LOOSE" or rec["adapter"] != "LOOSE":
                            results[cid] = "Archive or recipe unqualified"
                        else:
                            issue = None
                            for pin in recipe["archives"]:
                                p = contained(base, pin["filename"], writable=True)
                                if not p.is_file():
                                    issue = "Waiting for " + p.name
                                    break
                                stamp = addons.signature(p)
                                cache_id = (str(p).casefold(), pin["sha256"])
                                cached = archive_stamps.get(cache_id)
                                if not cached or cached[0] != stamp:
                                    _, observed = addons.exact_archive(base, pin)
                                    archive_stamps[cache_id] = stamp, observed
                                issue = archive_stamps[cache_id][1]
                                if issue:
                                    break
                            results[cid] = issue or "Archive verified"
                    events.put(("watch", None, results))
                except Exception as error:
                    events.put(("watch_error", None, str(error)))

            Thread(target=poll, daemon=True).start()
        root.after(1500, watch)

    def discover_finished(result):
        options = {}
        for row in result["roots"]:
            options.setdefault(row["game"], []).append(row["path"])
        for game, paths in options.items():
            if len(paths) == 1 and not fields[game].get():
                fields[game].set(paths[0])
        lines = [f"{row['game'].upper()} · {row['edition_hint']}: {row['path']}" for row in result["roots"]]
        messagebox.showinfo("Installation hints", "\n".join(lines + result["warnings"]) or "Choose game folders manually.", parent=root)

    button(row, "Detect owned games", lambda: background("Reading installation hints…", discover, discover_finished))

    def args():
        values = {k: v.get().strip() for k, v in fields.items()}
        missing = [title for k, title in field_names if k != "swtor" and not values[k]]
        if missing:
            raise Refused("Choose " + ", ".join(missing))
        paths = {k: Path(v) if v else None for k, v in values.items()}
        return SimpleNamespace(**paths, select=tuple(cid for cid, on in selections.items() if on), shortcuts=shortcuts.get())

    def show_plan(data):
        nonlocal reviewed
        reviewed = data
        proposed.configure(text=data["status"].replace("_", " ").title())
        lines = list(data["blockers"]) + data["warnings"]
        lines.append(f"Files in the local KOTOR II snapshot: {data['backup_files']}")
        if data["copy_state"] == "RETAINED":
            lines.append("Setup can continue from the retained beta copy.")
        if data["copy_state"] == "RESUMABLE":
            lines.append("Setup can continue copying from its last verified file.")
        for drive in data["volumes"]:
            lines.append(f"{drive['volume']} needs {drive['required_bytes'] / (1024**3):.1f} GiB, "
                         f"with {drive['free_bytes'] / (1024**3):.1f} GiB free.")
        for r in data["optional_mods"]:
            lines.append(r["title"] + " · " + r["status"] + " · " + r["message"])
            lines.extend(f"  {t['target']} · {t['winner']} · {t['reason']}" for t in r["targets"])
        lines.append("KOTOR II profile: " + data["profile"])
        lines.append("KOTOR I campaign: " + data["k1_profile"])
        write_results(lines)
        tabs.select(plan)

    def review():
        nonlocal reviewed
        reviewed = None
        try:
            current = args()
            background("Checking prerequisites, archive choices and disk space…",
                       lambda: service.install_plan(kit, current)[0], show_plan, action="review")
        except Refused as error:
            messagebox.showerror("Setup paused", str(error), parent=root)

    def fetch():
        if not messagebox.askyesno("Download release parts", "Fetch the verified content parts from the public release?", parent=root):
            return
        background("Checking the release parts…", lambda: kit.fetch(lambda message: events.put(("status", None, message))),
                   lambda rows: write_results([f"{len(rows)} release parts verified."]), action="fetch")

    def apply():
        try:
            current = args()
            if reviewed is None or reviewed["status"] != "PLAN_READY":
                raise Refused("Review the installation plan first")
            if not messagebox.askyesno("Install Kotor Academy", f"Create the beta installation here?\n{reviewed['profile']}", parent=root):
                return

            def complete(result):
                write_results([result["status"], "Separate profile: " + result["profile"],
                               "Keep the work folder for Repair: " + result["objects"],
                               "Local backup: " + result["backup"],
                               "Use the Kotor Academy launcher and start a fresh save."])
            background("Creating and verifying the separate beta profile…",
                       lambda: service.install_profile(kit, current, reviewed), complete, action="install")
        except Refused as error:
            messagebox.showerror("Setup paused", str(error), parent=root)

    def maintain(action):
        current = fields["profile"].get().strip()
        if not current:
            messagebox.showinfo("Select a profile", "Select the existing beta profile under Game folders.", parent=root)
            return
        if action in ("uninstall", "recover", "repair") and not messagebox.askyesno(action.title(), f"{action.title()} this beta profile?\n{current}", parent=root):
            return
        argv = [action, "--profile", current]
        if action == "repair":
            work = fields["scratch"].get().strip()
            if not work:
                messagebox.showinfo("Select a work folder", "Select the retained work folder for this installation.", parent=root)
                return
            argv.extend(("--objects", str(Path(work) / "objects")))
        if action == "verify" and fields["swtor"].get().strip():
            argv.extend(("--swtor", fields["swtor"].get().strip()))

        def worker():
            receipt = io.StringIO()
            with contextlib.redirect_stdout(receipt), contextlib.redirect_stderr(receipt):
                code = service.run_cli(argv)
            return code, receipt.getvalue()

        def completed(result):
            nonlocal last_failed
            code, output = result
            last_failed = code != 0
            write_results(("Exit " + str(code) + "\n" + output).splitlines())

        background(action.title() + "…", worker, completed, action=action)

    def support():
        try:
            path = safeguards.save_support(last_action, last_failed, reviewed)
            messagebox.showinfo("Support ZIP saved", "Review the ZIP before sharing it.\n" + str(path), parent=root)
        except (OSError, Refused) as error:
            messagebox.showerror("Support ZIP", str(error), parent=root)

    button(plan_actions, "Preflight", review)
    help_actions = ttk.Frame(plan)
    help_actions.pack(fill="x", pady=(0, 8))
    button(help_actions, "Save support ZIP", support)
    button(plan_actions, "Get release parts", fetch)
    button(plan_actions, "Install", apply)
    for name in ("verify", "repair", "recover", "uninstall"):
        button(plan_actions, name.title(), lambda action=name: maintain(action))

    def close():
        if busy:
            messagebox.showinfo("Setup is working", "Wait for the current operation to finish before closing setup.", parent=root)
        else:
            root.destroy()

    root.protocol("WM_DELETE_WINDOW", close)
    root.after(100, drain)
    root.after(1500, watch)
    root.mainloop()
