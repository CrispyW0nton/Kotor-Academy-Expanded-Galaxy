"""Setup's K1 recipe selector and release coverage browser."""
import hashlib
import os
from pathlib import Path

import kja_k1_recipes_v002 as recipes
import kja_usermods_v003 as usermods

v1 = recipes.v1


def pending_file(dest):
    key = hashlib.sha256(os.path.normcase(str(dest)).encode()).hexdigest()
    home = Path(os.environ.get("LOCALAPPDATA") or Path.home()).absolute()
    for parent in (*reversed(home.parents), home):
        v1.checked(parent)
    return v1.inside(home, f"Kotor Academy/setup/k1-recipes/{key}.json")


def installed(dest):
    return v1.checked(v1.inside(dest, v1.RECEIPT)) is not None


def preferences(dest):
    local = v1.inside(dest, recipes.SELECTION)
    if installed(dest) or v1.checked(local) is not None:
        return recipes.read_document(local)
    return recipes.read_document(pending_file(dest))


def save(dest, selections):
    root = v1.install_location(Path(dest))
    document = recipes.selected_document(selections)
    if installed(root):
        manager = usermods.Manager(root)
        with manager.locked():
            manager.update_idle()
            manager.require_texture_trial_restored()
            if selections and recipes.binding(manager.release) != recipes.RELEASE:
                raise v1.Blocked(f"KOTOR I recipes require the exact private {recipes.PRIVATE_VERSION} release.")
            v1.write_json(manager.path(recipes.SELECTION), document)
    elif v1.checked(v1.inside(root, recipes.SELECTION)):
        manager = usermods.Manager(root)
        # A failed first Setup can already have seeded its per-install receipt.
        with v1.exclusive(manager.state("lock")):
            if installed(root):
                raise v1.Blocked("Setup just completed. Reopen KOTOR I mods to save.")
            v1.write_json(manager.path(recipes.SELECTION), document)
    else:
        v1.write_json(pending_file(root), document)
    return document


def seed(manager):
    path = manager.path(recipes.SELECTION)
    if v1.checked(path) is not None:
        return
    pending = pending_file(manager.root)
    if v1.checked(pending) is None:
        return
    v1.write_json(path, recipes.read_document(pending))
    pending.unlink()


def preview(dest, selections):
    manager = usermods.Manager(Path(dest))
    manager.k1_choice_preview = recipes.selected_document(selections)
    return manager.run("plan")


def summary(dest=None):
    if not dest:
        return f"KOTOR I guide and private choices for {recipes.VERSION}"
    return f"KOTOR I · {recipes.VERSION} compatibility · {len(recipes.CATALOG)} guide entries"


def dialog(root, colors, dest=None):
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk

    if not dest:
        raise v1.Blocked("Choose a portable install folder first.")
    destination = v1.install_location(Path(dest))
    bg, panel, gold, fg, dim = colors
    release = v1.Release.load(destination) if installed(destination) else None
    matching = release is None or recipes.binding(release) == recipes.RELEASE
    warning = ""
    try:
        document = preferences(destination)
    except (ValueError, v1.Blocked) as exc:
        document = {"release": [], "choices": {}}
        warning = str(exc)
    old = document["choices"]
    active = {}
    if release is not None:
        try:
            active = usermods.Manager(destination).run("k1-choices-list")["applied_owned_paths"]
        except (OSError, ValueError, v1.Blocked) as exc:
            warning = str(exc)
    recipe_choices = {name: option for name, option in recipes.RECIPES.items()
                      if matching and not recipes.hold_reason(name, option)}
    box = tk.Toplevel(root)
    box.title("KOTOR I mods")
    box.configure(bg=bg)
    box.geometry("960x630")
    box.transient(root)
    ttk.Label(box, text=f"Private Setup choices for {recipes.VERSION}").pack(anchor="w", padx=16, pady=(12, 4))
    options = ttk.Frame(box)
    options.pack(fill="x", padx=16)
    enabled, archives = {}, {}
    for index, (name, recipe) in enumerate(recipe_choices.items()):
        saved = old.get(name, {})
        current = (tuple(document["release"]) == recipes.RELEASE
                   and saved.get("revision") == recipes.revision(recipe))
        if saved and not current:
            warning = "Saved choices need review for this recipe revision."
        enabled[name] = tk.BooleanVar(value=current)
        archives[name] = saved.get("archive") if current else None
        ttk.Checkbutton(options, text=recipe["label"], variable=enabled[name]).grid(
            row=index // 2, column=index % 2, sticky="w", padx=(0, 22))
        if recipe["mode"] == "add":
            source = tk.StringVar(value=archives[name] or "Choose your player-owned ZIP")

            def browse(recipe_id=name, text=source):
                path = filedialog.askopenfilename(parent=box, title="Choose your local mod archive",
                                                  filetypes=(("ZIP archive", "*.zip"),))
                if path:
                    archives[recipe_id] = path
                    text.set(Path(path).name)

            ttk.Button(options, textvariable=source, command=browse).grid(
                row=(len(recipe_choices) + 1) // 2, column=0, sticky="w")
    if not matching:
        warning = f"Choices require the exact private {recipes.PRIVATE_VERSION} release."
    elif old and not recipe_choices:
        warning = "Saved choices are held. Save an empty selection and apply it to restore the shipped files."
    ttk.Label(box, text="Save changes, then use Player Mods → Apply or Setup → Repair. "
              "Clear an individual choice to restore its shipped files.",
              wraplength=910).pack(anchor="w", padx=16, pady=6)

    frame = tk.Frame(box, bg=panel)
    frame.pack(fill="both", expand=True, padx=16)
    tree = ttk.Treeview(frame, columns=("coverage", "setup"), selectmode="browse")
    for col, heading, width in (("#0", "Guide mod", 345), ("coverage", f"{recipes.VERSION} K1 coverage", 300),
                                ("setup", "Setup action", 220)):
        tree.heading(col, text=heading, anchor="w")
        tree.column(col, width=width, anchor="w")
    scrollbar = ttk.Scrollbar(frame, orient="vertical", command=tree.yview)
    tree.configure(yscrollcommand=scrollbar.set)
    scrollbar.pack(side="right", fill="y")
    tree.pack(side="left", fill="both", expand=True)
    details = {}
    for name, title, coverage, count, method, conflicts in recipes.CATALOG:
        label = {"active_files": f"{count} shipped file{'s' if count != 1 else ''}",
                 "matched_only": "Archive matched, no direct K1 files",
                 "no_matching_archive": "No confirmed .51 archive match"}[coverage]
        recipe = recipes.RECIPES.get(name, {})
        if name in active:
            action = "Applied" if name in recipe_choices else "Applied · restore available"
        elif name in recipe_choices:
            action = "Saved" if enabled[name].get() else "Selectable above"
        else:
            action = "Held" if recipe else "Guide entry"
        text = (recipes.hold_reason(name, recipe) if recipe else "") or ("Included files are fixed by the release." if count
                                      else "A compatible Setup recipe is unverified.")
        if name in recipe_choices:
            text = recipe["description"]
        details[name] = " ".join(filter(None, (method, text, *conflicts)))
        tree.insert("", "end", iid=name, text=title, values=(label, action))

    detail = tk.StringVar()
    ttk.Label(box, textvariable=detail, wraplength=910).pack(fill="x", padx=16, pady=4)
    tree.bind("<<TreeviewSelect>>", lambda _: detail.set(details.get(tree.focus(), "")))
    status = tk.StringVar(value=warning)
    ttk.Label(box, textvariable=status, wraplength=910).pack(fill="x", padx=16)
    bar = ttk.Frame(box)
    bar.pack(fill="x", padx=16, pady=8)
    saved = False

    def selections():
        return {name: archives[name] for name, tick in enabled.items() if tick.get()}

    def show_preview():
        try:
            plan = preview(destination, selections())
            if plan["blocked"]:
                raise v1.Blocked(" ".join(row["reason"] for row in plan["blocked"]))
            changes = []
            operations = {"restore_release": "Restore shipped state", "use_stock_packed_fallback": "Use stock pack",
                          "add_archive_resource": "Add from ZIP"}
            choice_changes = {row["path"]: row for row in plan["choice_changes"]}
            for row in plan["changes"]:
                if choice := choice_changes.get(row["path"]):
                    action = f"{choice['choice_id'][:3]} · {operations[choice['operation']]}"
                else:
                    action = "Remove" if row["after"] is None else "Add" if row["before"] is None else "Replace"
                changes.append(f"{action} {row['path']}")
            messagebox.showinfo("Player mods plan", "\n".join(changes) or "No file changes.", parent=box)
        except (OSError, ValueError, v1.Blocked) as error:
            status.set(str(error))

    def save_choices():
        nonlocal saved
        try:
            save(destination, selections())
        except (OSError, ValueError, v1.Blocked) as error:
            status.set(str(error))
            return
        saved = True
        box.destroy()

    if release is not None:
        ttk.Button(bar, text="Preview changes", command=show_preview).pack(side="left", padx=(0, 8))
    ttk.Button(bar, text="Save choices", command=save_choices).pack(side="left", padx=(0, 8))
    ttk.Button(bar, text="Cancel", command=box.destroy).pack(side="left")
    box.grab_set()
    root.wait_window(box)
    return saved
