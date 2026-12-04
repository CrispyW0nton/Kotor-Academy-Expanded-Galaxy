"""KOTOR I community mod list: the player's first-install choices (Setup, Dec 4 2026, director Dec 3 22:31: "On first install for
players I want them to be able to choose what mods they dont want").

The list is K1AUTO53's k1_selection_v002.json (198 mods, guide order, 196 on by default; the two movie packs are opt-in and exclude
each other). Unticking runs the lane's own resolver (resolve_selection_v002.resolve), so a mod whose prerequisite is off is switched off
with it and shown as such. Choices are stored as explicit untick / tick lists against the list's sha256:
  %LOCALAPPDATA%/Kotor Academy/setup/k1_mod_choices_v1.json, and after a successful install <dest>/.kja/k1_mod_choices_v1.json.
No mod is downloaded or installed from here: the K1 mod step installs a mod only once it is verified as automatic (none are yet), and
the dialog says so. A changed list (other sha256) starts again from the defaults."""
import hashlib, json, os, shutil, sys, time
from pathlib import Path

import resolve_selection_v002 as resolver

HERE = Path(getattr(sys, '_MEIPASS', Path(__file__).resolve().parent))
SELECTION, CHOICES, SCHEMA = 'k1_selection_v002.json', 'k1_mod_choices_v1.json', 'kja.k1.player-choices.v1'
_cache = {}


def load():
    if 'data' not in _cache:
        raw = (HERE / SELECTION).read_bytes()
        _cache['data'], _cache['sha'] = json.loads(raw), hashlib.sha256(raw).hexdigest()
    return _cache['data'], _cache['sha']


def choices_file():
    return Path(os.environ.get('LOCALAPPDATA') or Path.home()) / 'Kotor Academy' / 'setup' / CHOICES


def read_choices():
    _, sha = load()
    try:
        c = json.loads(choices_file().read_text(encoding='utf-8'))
        if c.get('schema') == SCHEMA and c.get('selection_sha256') == sha:
            return set(c.get('untick', [])), set(c.get('tick', []))
    except (OSError, ValueError):
        pass
    return set(), set()


def resolve(untick, tick):
    data, _ = load()
    return resolver.resolve(data, untick=sorted(untick), tick=sorted(tick))


def write_choices(untick, tick):
    data, sha = load(); res = resolve(untick, tick)
    body = {'schema': SCHEMA, 'selection': SELECTION, 'selection_sha256': sha, 'saved': time.strftime('%Y-%m-%dT%H:%M:%S'),
            'untick': sorted(untick), 'tick': sorted(tick), 'selected': res['selected'],
            'dependency_untick': res['changes']['dependency_untick'], 'status': res['status']}
    p = choices_file(); p.parent.mkdir(parents=True, exist_ok=True)
    tmp = p.with_suffix('.part'); tmp.write_text(json.dumps(body, indent=1), encoding='utf-8'); os.replace(tmp, p)
    return body


def store(dest):
    """After a successful install: keep the player's choices with the install (no choices saved = guide defaults, nothing written)."""
    src = choices_file()
    if dest and src.is_file() and os.path.isdir(dest):
        os.makedirs(os.path.join(dest, '.kja'), exist_ok=True)
        shutil.copyfile(src, os.path.join(dest, '.kja', CHOICES))
        return True
    return False


def gb(n):
    return '?' if n is None else ('%.1f GB' % (n / 1e9) if n >= 1e8 else '%d MB' % max(1, round(n / 1e6)))


def summary(untick=None, tick=None):
    data, _ = load()
    if untick is None:
        untick, tick = read_choices()
    res = resolve(untick, tick); n, total = len(res['selected']), len(data['mods'])
    auto = sum(1 for m in data['mods'] if m['automatic'] and m['id'] in set(res['selected']))
    return 'KOTOR I community mods: %d of %d chosen, about %s to download%s. %s' % (
        n, total, gb(res['download_known_bytes']), '' if res['download_bytes'] is not None else ' (some sizes not known yet)',
        'None of them installs automatically yet.' if not auto else '%d install automatically now.' % auto)


def dialog(root, colors):
    """Modal chooser. Returns True when the player saved."""
    import tkinter as tk
    from tkinter import ttk
    BG, PANEL, GOLD, TEXT, DIM = colors
    data, _ = load(); mods = {m['id']: m for m in data['mods']}; names = {i: m['display_name'] for i, m in mods.items()}
    untick, tick = read_choices(); state = {'res': resolve(untick, tick)}
    box = tk.Toplevel(root); box.title('KOTOR I mods'); box.configure(bg=BG); box.geometry('980x640'); box.transient(root)
    tk.Label(box, text='KOTOR I community mod list', fg=GOLD, bg=BG, font=('Georgia', 16, 'bold')).pack(anchor='w', padx=16, pady=(12, 0))
    tk.Label(box, fg=TEXT, bg=BG, font=('Segoe UI', 9), justify='left', anchor='w', wraplength=940,
             text='Every mod on the community list is on. Click a mod to turn it off or on. A mod that needs another mod is turned off '
                  'with it. Kotor Academy installs a mod only after it has checked that the mod works in our KOTOR I. A mod marked '
                  '"not automatic yet" is remembered and installed once it passes that check. Your choices are kept for updates.'
             ).pack(fill='x', padx=16, pady=(4, 8))
    style = ttk.Style(box)
    style.configure('K1.Treeview', background=PANEL, fieldbackground=PANEL, foreground=TEXT, rowheight=22, font=('Segoe UI', 9))
    style.configure('K1.Treeview.Heading', font=('Segoe UI', 9, 'bold'))
    style.map('K1.Treeview', background=[('selected', '#3a3f4b')])
    frame = tk.Frame(box, bg=BG); frame.pack(fill='both', expand=True, padx=16)
    tree = ttk.Treeview(frame, columns=('on', 'author', 'size', 'status'), style='K1.Treeview', selectmode='browse')
    for col, text, width, anchor in (('#0', 'Mod', 330, 'w'), ('on', 'On', 44, 'center'), ('author', 'Author', 190, 'w'),
                                     ('size', 'Download', 80, 'e'), ('status', 'Status', 290, 'w')):
        tree.heading(col, text=text, anchor=anchor); tree.column(col, width=width, anchor=anchor, stretch=col in ('#0', 'status'))
    scroll = ttk.Scrollbar(frame, orient='vertical', command=tree.yview); tree.configure(yscrollcommand=scroll.set)
    tree.pack(side='left', fill='both', expand=True); scroll.pack(side='right', fill='y')
    groups = []
    for m in sorted(data['mods'], key=lambda m: m['order']):
        if m['group'] not in groups:
            groups.append(m['group']); tree.insert('', 'end', iid='g:' + m['group'], text=m['group'], open=True, tags=('group',))
        tree.insert('g:' + m['group'], 'end', iid=m['id'], text=m['display_name'])
    tree.tag_configure('group', foreground=GOLD, font=('Segoe UI', 9, 'bold')); tree.tag_configure('off', foreground=DIM)
    detail = tk.Label(box, fg=DIM, bg=BG, font=('Segoe UI', 9), justify='left', anchor='w', wraplength=940)
    detail.pack(fill='x', padx=16, pady=(6, 0))
    line = tk.StringVar(); tk.Label(box, textvariable=line, fg=GOLD, bg=BG, font=('Segoe UI', 9, 'bold'), anchor='w').pack(fill='x', padx=16)

    def paint():
        res = state['res']; on = set(res['selected'])
        why = {d['id']: d['unticked_because_requires'] for d in res['changes']['dependency_untick']}
        for i, m in mods.items():
            if i in on:
                st = 'on, installs automatically' if m['automatic'] else 'on, not automatic yet'
            elif i in why:
                st = 'off: needs ' + ', '.join(names.get(r, r) for r in why[i])
            else:
                st = 'off' + (' (opt-in: choose at most one movie pack)' if m['conflicts'] else '')
            tree.item(i, values=('☑' if i in on else '☐', m['author'], gb(m['download_bytes']), st),
                      tags=() if i in on else ('off',))
        line.set(summary(untick, tick))

    def flip(i):
        on = i in set(state['res']['selected']); before = (set(untick), set(tick)); msg = ''
        if on:
            (tick.discard(i) if i in tick else untick.add(i))
        else:
            stack = [i]
            while stack:                       # turning a mod on turns on what it needs
                j = stack.pop(); untick.discard(j)
                if not mods[j]['default_on']:
                    tick.add(j)
                stack += [r for r in mods[j]['requires'] if r not in set(state['res']['selected'])]
        try:
            res = resolve(untick, tick)
        except ValueError as error:
            res, msg = None, str(error)
        if res is None or res['status'] == 'REFUSED':      # undo; the only refusal is both movie packs on
            untick.clear(); untick.update(before[0]); tick.clear(); tick.update(before[1])
            state['res'] = resolve(untick, tick); paint()
            line.set('Choose at most one of the two movie packs.' if res is not None else msg); return
        state['res'] = res; paint()

    def click(event):
        i = tree.identify_row(event.y)
        if i in mods and tree.identify_column(event.x) in ('#0', '#1'):
            flip(i)

    def show(_):
        i = (tree.selection() or [''])[0]
        if i in mods:
            m = mods[i]; detail.configure(text='%s by %s. %s  %s' % (m['display_name'], m['author'], m['description'],
                                                                     '' if m['automatic'] else m['reason'].replace('UNCONFIRMED: ', 'Not automatic yet: ')))
    tree.bind('<Button-1>', click); tree.bind('<space>', lambda e: flip(tree.focus()) if tree.focus() in mods else None)
    tree.bind('<<TreeviewSelect>>', show)
    saved = [False]
    bar = tk.Frame(box, bg=BG); bar.pack(fill='x', padx=16, pady=10)

    def reset():
        untick.clear(); tick.clear(); state['res'] = resolve(untick, tick); paint()

    def save():
        write_choices(untick, tick); saved[0] = True; box.destroy()
    tk.Button(bar, text='Save choices', bg=GOLD, fg='#101216', relief='flat', padx=16, pady=5, font=('Segoe UI', 10, 'bold'),
              command=save).pack(side='left', padx=(0, 8))
    tk.Button(bar, text='All back on', bg='#2a2e37', fg=TEXT, relief='flat', padx=14, pady=5, command=reset).pack(side='left', padx=(0, 8))
    tk.Button(bar, text='Cancel', bg='#2a2e37', fg=TEXT, relief='flat', padx=14, pady=5, command=box.destroy).pack(side='left')
    paint(); box.grab_set(); root.wait_window(box)
    return saved[0]


if __name__ == '__main__':      # headless check: python kja_k1_choose_v001.py [untick ids...]
    u = set(sys.argv[1:]); print(summary(u, set())); r = resolve(u, set())
    print(len(r['selected']), 'selected;', 'cascade:', [d['id'] for d in r['changes']['dependency_untick']])
