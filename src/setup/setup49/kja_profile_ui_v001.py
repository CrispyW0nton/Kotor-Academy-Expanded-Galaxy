"""Compact Tk controls for the paired Setup. Estimates are for a fresh, compressed NTFS install."""
import os

import kja_profile_v003 as profiles
from kja_direct_setup_v020c import UI_FONT, is_wine

# v45: projections of the v0.2.79 file list (setup45_v001/rehearsal_v001/combos_b78_v001.json), tenths of a decimal GB.
# Was (.61): full 92.0, hd 43.6, renderer 57.9, hd+renderer 39.5. Full retains the stock placement path.
SIZES = {frozenset(): 93.1, frozenset({'hd'}): 44.6, frozenset({'renderer'}): 59.0, frozenset({'hdtex'}): 58.1,
         frozenset({'hd', 'renderer'}): 40.6, frozenset({'hd', 'hdtex'}): 39.6, frozenset({'renderer', 'hdtex'}): 54.0,
         frozenset({'hd', 'renderer', 'hdtex'}): 35.6}


# LINUX85-P7: v0.2.84 on a Linux drive, each content stored once, nothing compressed
LINUX_SIZES = {frozenset(): 88.6, frozenset({'hd'}): 70.2, frozenset({'renderer'}): 81.8, frozenset({'hdtex'}): 80.2,
               frozenset({'hd', 'renderer'}): 63.4, frozenset({'hd', 'hdtex'}): 61.8, frozenset({'renderer', 'hdtex'}): 73.5,
               frozenset({'hd', 'renderer', 'hdtex'}): 55.1}


def size_of(off):
    return (LINUX_SIZES if is_wine() else SIZES)[frozenset(off)]


def controls(tk, parent, dest, inputs, button, bg, text, gold):
    preset = tk.StringVar(value='full')
    boxes = {k: tk.BooleanVar(value=True) for k in ('hd', 'renderer', 'hdtex')}
    size = tk.StringVar()

    def missing():
        return tuple(k for k, box in boxes.items() if not box.get())

    def refresh():
        size.set(('About %.1f GB' if is_wine() else 'About %.1f GB on NTFS') % size_of(missing()))

    def select(name, off=None):
        preset.set(name)
        if off is not None or name != 'custom':
            for key, var in boxes.items():
                var.set(key not in (off if off is not None else profiles.choice(name, set())[1]))
        refresh()

    def load(*_):
        folder = dest.get().strip().strip('"')
        if is_wine() and not (folder and os.path.isdir(os.path.join(folder, '.kja-setup'))):   # LINUX89-P18: a new install on Linux
            return select('lite')
        try:
            select(*(profiles.load(folder) if folder else ('full', set())))
        except SystemExit:
            size.set('Check the saved options')

    style = dict(bg=bg, fg=text, selectcolor='#0c0d10', activebackground=bg, activeforeground=text,
                 font=(UI_FONT, 9), takefocus=True)
    for value in profiles.PRESETS:
        item = tk.Radiobutton(parent, text=value.title(), value=value, variable=preset,
                              command=lambda v=value: select(v), **style)
        item.pack(side='left')
        inputs.append(item)
    for key, label in (('hd', 'HD cutscenes'), ('renderer', 'Telos scene pack'), ('hdtex', 'HD textures')):
        item = tk.Checkbutton(parent, text=label, variable=boxes[key], command=lambda: select('custom'), **style)
        item.pack(side='left')
        inputs.append(item)
    restore = button(parent, 'Add all', lambda: select('full'))
    restore.pack(side='left', padx=5)
    inputs.append(restore)
    tk.Label(parent, textvariable=size, fg=gold, bg=bg, font=(UI_FONT, 9, 'bold')).pack(side='right')
    dest.trace_add('write', load)
    load()

    def selected():
        return dict(profile=preset.get(), off=','.join(missing()) if preset.get() == 'custom' else None,
                    no_hd_movies=not boxes['hd'].get(), no_hd_textures=not boxes['hdtex'].get())
    return selected
