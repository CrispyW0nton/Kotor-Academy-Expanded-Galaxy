"""Kotor Academy Setup (beta): window front-end and command line for the direct engine; v019: Download and install; v020: kja-dl 0.4 download window lines; v021: engine v014 (KOTOR II originals without .modsync). v022: pack index refreshed when the release changes. v023: "Upscaled cutscenes" tick box; a missing upscaled-cutscene archive no longer stops the install (engine v015). v024: Install / Repair and Finish only refuse pack files from another release with a plain message. v025: Setup updates itself from the release (signed KJA_SETUP_LATEST.json), refuses to install when older than the release's minimum, and takes changed mod download pages from KJA_MOD_SOURCES.json (kja-dl v010)."""
import argparse, base64, glob, gzip, hashlib, json, os, queue, re, shutil, subprocess, sys, threading, time

import kja_direct_setup_v020c as engine  # v029i Dec 6 2026: engine v020c = v020b + the shortcut step bounded (GitHub #20), nothing else. v029a: v029a Dec 5 2026: engine v020b = v020 (compression while installing + movies stored once, NTFS) + own record before the launch check + plain non-NTFS line. v027k: v027k Dec 5 2026: engine v019b = v019 + rename retry + allocation-unit space check. v027h: v027h Dec 4 2026: Defender time-stamp fix (engine v019) + .NET check fix. v027g Dec 4 2026: originals from KOTORModSync's backup (v027f: GOG variant version + hashed GOG rows)
import kja_direct_update_v010q as updater  # v029c: v010q on engine v015q (Setup's record before the launch check) + refusals that say what to do. v027h: its engine is kja_direct_setup_v015p (v015 + the time-stamp fix)
from http.client import HTTPException
from pathlib import Path
import zipfile
import kja_usermods_v003 as usermods  # v027a Dec 4 2026: AUTOMERGE engine (lane cj_d8b0f59685d94a1b92f9) on BUILTINMODS v002
import kja_k1_choose_v002 as k1choose
import kja_k1_recipes_v002 as k1recipes
import kja_setup_feedback_v001 as feedback_ui
import kja_language_v001 as languages
import kja_k1_community_v001 as community

if engine.is_wine():   # LINUX85-P9: Proton flags every Linux mount point (/, /home, an SD card) as a reparse point without link data
    def _checked(path, check=usermods.v1.checked):
        try:
            return check(path)
        except usermods.Blocked:
            try:
                os.readlink(path)
            except OSError as error:
                if getattr(error, 'winerror', None) == 4390:   # not a link: a plain folder
                    return path.lstat()
            raise
    usermods.v1.checked = _checked

    def _file_tree(root):   # LINUX85-P11: one listing per folder instead of two questions per file (Wine: 1 to 2 ms each, 110,000 files)
        if usermods.v1.checked(root) is None:
            return
        with os.scandir(root) as found:
            rows = sorted(found, key=lambda entry: entry.name.casefold())
        for entry in rows:
            item, linked = root / entry.name, entry.stat(follow_symlinks=False).st_file_attributes & 0x400
            if (usermods.v1.checked(item).st_file_attributes & 0x10) if linked else entry.is_dir(follow_symlinks=False):
                yield from _file_tree(item)
            else:
                yield item
    usermods.v1.file_tree = _file_tree

UI_FONT = engine.UI_FONT   # LINUX85-P7
FROZEN = getattr(sys, 'frozen', False)
HERE = os.path.dirname(os.path.abspath(sys.executable if FROZEN else __file__))
BG, PANEL, GOLD, TEXT, DIM = '#101216', '#1a1d23', '#d4af37', '#e6e1d3', '#8d8a80'
ROLES = (('k1', 'KOTOR I folder'), ('k2', 'KOTOR II folder'), ('ja', 'Jedi Academy folder'),
         ('swtor', 'Star Wars: The Old Republic folder'), ('originals', 'Downloaded mod archives'),
         ('dest', 'Install Kotor Academy to'))

if os.name == 'nt':
    class QuietPopen(subprocess.Popen):
        def __init__(self, *a, **k):
            k.setdefault('creationflags', 0x08000000)
            super().__init__(*a, **k)
    subprocess.Popen = QuietPopen


def wine_home():
    """The Linux home folder as a Wine path (Z:\\home\\<user>) under Wine / Proton, else ''. Wine sets WINEHOMEDIR
    (as \\??\\Z:\\home\\<user>) in every Windows process it starts (LINUX64-P1)."""
    value = os.environ.get('WINEHOMEDIR', '')
    if value.startswith('\\??\\'):
        value = value[4:]
    return value if len(value) > 2 and value[1] == ':' else ''


def from_unix(path):
    """A Unix path from a Linux libraryfolders.vdf ("/home/deck/...") as the Wine Z: path; other paths unchanged."""
    return 'Z:' + path.replace('/', '\\') if path.startswith('/') else path


def steam_libraries():
    found = []
    home = wine_home()
    if home:  # Linux / SteamOS Steam seen from Proton: native, the ~/.steam link, Flatpak
        found += [os.path.join(home, '.local', 'share', 'Steam'), os.path.join(home, '.steam', 'steam'),
                  os.path.join(home, '.var', 'app', 'com.valvesoftware.Steam', '.local', 'share', 'Steam')]
    try:
        import winreg
        for hive, key, value in ((winreg.HKEY_CURRENT_USER, r'Software\Valve\Steam', 'SteamPath'),
                                 (winreg.HKEY_LOCAL_MACHINE, r'SOFTWARE\WOW6432Node\Valve\Steam', 'InstallPath')):
            try:
                with winreg.OpenKey(hive, key) as k:
                    found.append(winreg.QueryValueEx(k, value)[0])
            except OSError:
                pass
    except ImportError:
        pass
    libs = []
    for root in found:
        libs.append(root)
        try:
            with open(os.path.join(root, 'steamapps', 'libraryfolders.vdf'), encoding='utf-8', errors='replace') as f:
                libs += [from_unix(m.group(1).replace('\\\\', '\\')) for m in re.finditer(r'"path"\s+"([^"]+)"', f.read())]
        except OSError:
            pass
    seen, out = set(), []
    for lib in libs:
        key = os.path.normcase(os.path.abspath(lib))
        if key not in seen:
            seen.add(key)
            out.append(os.path.abspath(lib))
    return out


WORKSHOP_APP = '208580'   # v029b: KOTOR II (KOTOR I has no Steam Workshop)
WORKSHOP_PAGE = 'https://steamcommunity.com/my/myworkshopfiles/?appid=208580&browsefilter=mysubscriptions'
WORKSHOP_REFUSE = True   # v029d: True = install buttons refuse while items are found (director 08:58); False = a notice only
WORKSHOP_BLOCKS = ('download', 'install', 'finish', 'update') if WORKSHOP_REFUSE else ()


def workshop_items(k2=None):
    """v029b: downloaded KOTOR II Steam Workshop items (item folders that hold files) in every Steam library. Steam loads them
    into the KOTOR II game Kotor Academy runs through. Only folder names are read; nothing is changed or deleted.
    v047: none count when k2 is the GOG version, its game program has no Workshop loader."""
    items = []
    if k2 and k2_store(k2) == 'gog':
        return items
    test = os.environ.get('KJA_SETUP_TEST_WORKSHOP_LIBS')   # rehearsal only: the click-through's fake Steam library
    for lib in (test.split(';') if test else steam_libraries()):
        base = os.path.join(lib, 'steamapps', 'workshop', 'content', WORKSHOP_APP)
        try:
            names = sorted(os.listdir(base))
        except OSError:
            continue
        for name in names:
            folder = os.path.join(base, name)
            try:
                if os.path.isdir(folder) and any(files for _, _, files in os.walk(folder)):
                    items.append(folder)
            except OSError:
                continue
    return items


def workshop_text(items):
    ids = ', '.join(os.path.basename(p) for p in items[:12]) + (' and %d more' % (len(items) - 12) if len(items) > 12 else '')
    return ('Steam Workshop mods for KOTOR II are installed (%d item%s: %s). Kotor Academy runs through Steam\'s KOTOR II, so '
            'Steam loads these mods into it, and they can break Kotor Academy. Unsubscribe from them in Steam (Open my '
            'subscriptions), start Steam once so it removes them, then press Check again. Setup does not change or delete your '
            'Workshop files.' % (len(items), '' if len(items) == 1 else 's', ids))


GOG_NAMES = (('k2', 'knights of the old republic ii'), ('k1', 'knights of the old republic'), ('ja', 'jedi academy'))
GOG_MARKERS = (('k2', 'swkotor2.exe'), ('k1', 'swkotor.exe'), ('ja', os.path.join('GameData', 'jasp.exe')))
GOG_SHELVES = (r'GOG Games', r'Program Files (x86)\GOG Galaxy\Games', r'Program Files\GOG Galaxy\Games')
GOG_K2_EXE = 6590360, '777bee235a9e8bdd9863f6741bc3ac54bb6a113b62b1d2e4d12bbe6db963a914'   # v047: the GOG KOTOR II game program


def gog_games():
    """v026: GOG installs from the registry: {role: folder}. KOTOR II is matched before KOTOR I (its name contains KOTOR I's).
    v047: then GOG's usual folders on every drive (moved games, offline installers)."""
    out = {}
    try:
        import winreg
    except ImportError:
        return out
    for base in (r'SOFTWARE\WOW6432Node\GOG.com\Games', r'SOFTWARE\GOG.com\Games'):
        try:
            parent = winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, base)
        except OSError:
            continue
        with parent:
            for number in range(min(winreg.QueryInfoKey(parent)[0], 2048)):
                try:
                    with winreg.OpenKey(parent, winreg.EnumKey(parent, number)) as entry:
                        name = str(winreg.QueryValueEx(entry, 'gameName')[0]).casefold()
                        path = str(winreg.QueryValueEx(entry, 'path')[0]).strip().strip('"')
                except OSError:
                    continue
                for role, words in GOG_NAMES:
                    if words in name:
                        out.setdefault(role, path)
                        break
    out = {role: path for role, path in out.items() if os.path.isfile(os.path.join(path, dict(GOG_MARKERS)[role]))}
    import ctypes
    for letter in 'CDEFGHIJKLMNOPQRSTUVWXYZ':
        if ctypes.windll.kernel32.GetDriveTypeW(letter + ':\\') != 3:   # DRIVE_FIXED: a network drive that is away would hold Setup up
            continue
        for shelf in GOG_SHELVES:
            base = letter + ':\\' + shelf
            try:
                names = sorted(os.listdir(base))
            except OSError:
                continue
            for name in names:
                for role, marker in GOG_MARKERS:
                    if os.path.isfile(os.path.join(base, name, marker)):
                        out.setdefault(role, os.path.join(base, name))
    return out


def is_gog(folder):
    """v026: GOG game folders carry goggame-<id>.info files; Steam folders do not. v047: KOTOR II also by its game program."""
    try:
        return bool(folder) and (any(n.casefold().startswith('goggame-') and n.casefold().endswith('.info')
                                     for n in os.listdir(folder)) or k2_store(folder) == 'gog')
    except OSError:
        return False


def k2_store(folder):
    """Identify the selected KOTOR II root independently of the other retail sources."""
    try:
        if not folder or not os.path.isfile(os.path.join(folder, 'swkotor2.exe')):
            return 'unknown'
        gog = any(re.fullmatch(r'goggame-[0-9]+\.info', n, re.I) and os.path.isfile(os.path.join(folder, n))
                  for n in os.listdir(folder))
        steam = os.path.isfile(os.path.join(folder, 'steam_api.dll'))
        if gog != steam:
            return 'gog' if gog else 'steam'
        # v047: the store files of both, or of neither (a copied folder): the game program decides, GOG has exactly one
        program = os.path.join(folder, 'swkotor2.exe')
        if os.path.getsize(program) == GOG_K2_EXE[0] and engine.sha_file(program) == GOG_K2_EXE[1]:
            return 'gog'
    except OSError:
        return 'unknown'
    return 'mixed' if gog else 'unknown'


def swtor_registry():
    out = []
    try:
        import winreg
        for hive in (winreg.HKEY_LOCAL_MACHINE, winreg.HKEY_CURRENT_USER):
            for view in (winreg.KEY_WOW64_32KEY, winreg.KEY_WOW64_64KEY):
                try:
                    with winreg.OpenKey(hive, r'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall', 0,
                                        winreg.KEY_READ | view) as parent:
                        for number in range(min(winreg.QueryInfoKey(parent)[0], 4096)):
                            try:
                                with winreg.OpenKey(parent, winreg.EnumKey(parent, number)) as entry:
                                    title = winreg.QueryValueEx(entry, 'DisplayName')[0]
                                    if re.sub(r'[^a-z0-9]', '', str(title).casefold()) == 'starwarstheoldrepublic':
                                        out.append(str(winreg.QueryValueEx(entry, 'InstallLocation')[0]).strip().strip('"'))
                            except OSError:
                                continue
                except OSError:
                    continue
    except ImportError:
        pass
    return out


def detect():
    common = [os.path.join(lib, 'steamapps', 'common') for lib in steam_libraries()]
    want = {'k1': (('swkotor',), 'swkotor.exe'), 'k2': (('Knights of the Old Republic II',), 'swkotor2.exe'),
            'ja': (('Jedi Academy',), os.path.join('GameData', 'jasp.exe')),
            'swtor': (('Star Wars - The Old Republic',), os.path.join('swtor', 'retailclient', 'swtor.exe'))}
    result, gog = {}, gog_games()
    for role, (names, marker) in want.items():
        places = [os.path.join(c, n) for c in common for n in names]
        if role == 'swtor':
            places += swtor_registry() + [r'C:\Program Files (x86)\Electronic Arts\BioWare\Star Wars - The Old Republic']
        places += [p for r, p in gog.items() if r == role]          # v026: GOG after Steam
        for place in places:
            if place and os.path.isfile(os.path.join(place, marker)):
                result[role] = place
                break
    best, room = None, 0
    for letter in 'CDEFGHIJKLMNOPQRSTUVWXYZ':
        try:
            free = shutil.disk_usage(letter + ':\\').free
        except OSError:
            continue
        if free > room:
            best, room = letter, free
    home = wine_home()  # Linux / SteamOS: ~/KotorAcademy, not C: (inside the Proton bottle)
    result['dest'] = (last_install() or found_install() or (home and os.path.join(home, 'KotorAcademy'))
                      or (best or 'C') + r':\KotorAcademy')
    result['originals'] = os.path.join(HERE, 'originals')
    return result


# LINUX89-P19: GB to download with / without (HD cutscenes, HD textures), measured on the file list of v0.2.89
LINUX_LOADS = {(True, True): 55.6, (True, False): 49.6, (False, True): 32.2, (False, False): 26.3}
LINUX_NOTE = ''


def linux_missing(values):
    """LINUX89-P19: the games Setup did not find, in one sentence."""
    names = [label.removesuffix(' folder') for role, label in ROLES if role in ('k1', 'k2', 'ja', 'swtor') and not values[role]]
    if not names:
        return ''
    return ('Not found in Steam: %s. Install %s in Steam, wait until the download is finished, then open Setup again.'
            % (', '.join(names), 'it' if len(names) == 1 else 'them') + LINUX_NOTE)


def linux_space(values):
    """LINUX89-P19: one sentence when a drive has too little room, before anything is loaded; '' when there is enough. Files already
    loaded count. An install that was begun is left to the engine, which knows exactly what is still missing."""
    import kja_profile_ui_v001

    def drive(path):
        folder = os.path.abspath(path)
        while not os.path.isdir(folder) and os.path.dirname(folder) != folder:
            folder = os.path.dirname(folder)
        use = shutil.disk_usage(folder)
        return use.total, use.free

    def loaded(folder, pattern):
        try:
            return sum(e.stat().st_size for e in os.scandir(folder) if e.is_file() and re.search(pattern, e.name))
        except OSError:
            return 0

    if is_install(values['dest']):
        return ''
    off = {'full': (), 'lite': ('hd', 'renderer', 'hdtex')}.get(values.get('profile'), [k for k in (values.get('off') or '').split(',') if k])
    load = LINUX_LOADS['hd' not in off, 'hdtex' not in off] * 1e9
    load = max(0, load - loaded(HERE, r'^KJA[-_].*\.zip$') - loaded(values['originals'], r'(?<!\.part)$'))
    place = kja_profile_ui_v001.size_of(off) * 1e9 + (30 << 30)   # the engine's own margin for a new install
    try:
        here, there = drive(HERE), drive(values['dest'])
    except OSError:
        return ''
    one = here[0] == there[0] and abs(here[1] - there[1]) < 1 << 30   # Setup and the install on the same drive
    two = [(there[1], place, 'The drive with the install folder needs about %.0f GB of free space'),
           (here[1], load, 'The drive with Setup needs about %.0f GB of free space for the downloads')]
    for free, need, what in [(there[1], place + load, 'Kotor Academy needs about %.0f GB of free space on this drive')] if one else two:
        if free < need:
            return ((what + ', and it has %.0f GB. Free %.0f GB or more, then press Download and install again.')
                    % (need / 1e9, free / 1e9, max(1, (need - free) / 1e9 + 0.5)))
    return ''


def linux_native_k2():
    """LINUX85-P5: on Linux, Steam installs KOTOR II's own Linux version unless Proton is forced. It has no swkotor2.exe."""
    if wine_home():
        for lib in steam_libraries():
            folder = os.path.join(lib, 'steamapps', 'common', 'Knights of the Old Republic II')
            if os.path.isdir(folder) and not os.path.isfile(os.path.join(folder, 'swkotor2.exe')):
                return ('Steam has installed the Linux version of KOTOR II. Kotor Academy needs the Windows version. In Steam: '
                        'right-click KOTOR II, Properties, Compatibility, tick "Force the use of a specific Steam Play '
                        'compatibility tool", choose Proton. Steam downloads the Windows version. Then start Setup again.')
    return ''


def keep_proton_log(dest):
    """LINUX85-P7: Steam overwrites Proton's log at every start. Keep the one of this Setup run (first 2 MB, last 8 MB) next to
    Setup's records, so one package after playing tells everything. It exists only with PROTON_LOG=1 in Steam's launch options."""
    if not wine_home():
        return
    try:
        with open(os.path.join(wine_home(), 'steam-%s.log' % os.environ.get('SteamGameId', '')), 'rb') as log:
            head, size = log.read(2 << 20), log.seek(0, 2)
            log.seek(max(len(head), size - (8 << 20)))
            tail = log.read()
        with open(os.path.join(dest, '.kja-setup', 'proton_setup.log'), 'wb') as copy:
            copy.write(head + (b'\n\n[... shortened by Setup ...]\n\n' if size > 10 << 20 else b'') + tail)
    except OSError:
        pass


def linux_play(root, dest):
    """LINUX85-P5: the Steam entry that installed Kotor Academy also plays it: same Proton prefix, nothing to change in Steam.
    With a finished install the launcher starts after a few seconds (a controller cannot press Setup's buttons), or the player
    opens Setup. The Setup copy inside the install was opened by the launcher for a repair, so it never asks. True: Setup closes."""
    game = os.path.join(os.path.abspath(dest or '.'), 'game')
    launcher = os.path.join(game, '.kja', 'runtime', 'launcher', 'KotorAcademyExpandedGalaxy.exe')
    inside = os.path.normcase(HERE + '\\').startswith(os.path.normcase(os.path.dirname(game) + '\\'))
    fresh = os.path.join(HERE, 'KJA-Setup.new.exe')   # Setup has just updated itself: the player pressed "Open Setup" a moment ago
    if (not engine.is_wine() or inside or update_folder() or not dotnet_desktop9() or not os.path.isfile(launcher)
            or (os.path.isfile(fresh) and time.time() - os.path.getmtime(fresh) < 300)
            or not os.path.isfile(os.path.join(os.path.dirname(game), '.kja-setup', 'installed.json'))):
        return False
    import tkinter as tk
    box, answer, left = tk.Toplevel(root), [], [8]
    box.withdraw()
    box.title('Kotor Academy')
    box.configure(bg=BG, highlightbackground=GOLD, highlightcolor=GOLD, highlightthickness=1)
    box.resizable(False, False)
    if getattr(root, 'lockup', None):
        tk.Label(box, image=root.lockup, bg=BG, bd=0).pack(padx=28, pady=(12, 6))
    text = tk.StringVar(value='Kotor Academy starts in %d seconds.' % left[0])
    tk.Label(box, textvariable=text, fg=TEXT, bg=BG, font=(UI_FONT, 12)).pack(padx=28, pady=12)

    def close(value):
        if not answer:
            answer.append(value)
            box.destroy()

    def tick():
        left[0] -= 1
        if left[0] <= 0:
            close(True)
        elif not answer:
            text.set('Kotor Academy starts in %d second%s.' % (left[0], '' if left[0] == 1 else 's'))
            box.after(1000, tick)
    row = tk.Frame(box, bg=BG)
    row.pack(pady=(0, 18))
    play = tk.Button(row, text='Play now', bg=GOLD, fg='#101216', relief='flat', padx=26, pady=10, font=(UI_FONT, 12, 'bold'),
                     command=lambda: close(True))
    play.pack(side='left', padx=6)
    tk.Button(row, text='Open Setup', bg='#2a2e37', fg=TEXT, relief='flat', padx=26, pady=10, font=(UI_FONT, 12, 'bold'),
              command=lambda: close(False)).pack(side='left', padx=6)
    box.bind('<Return>', lambda e: close(True))
    box.bind('<Escape>', lambda e: close(False))
    box.protocol('WM_DELETE_WINDOW', lambda: close(False))
    root.withdraw()
    box.update_idletasks()
    box.geometry('+%d+%d' % ((box.winfo_screenwidth() - box.winfo_reqwidth()) // 2,
                             (box.winfo_screenheight() - box.winfo_reqheight()) // 3))
    dark_title(box)
    box.deiconify()
    box.lift()
    play.focus_set()
    box.after(1000, tick)
    root.wait_window(box)
    if answer and answer[0]:
        try:
            import ctypes
            ctypes.windll.kernel32.SetDllDirectoryW(None)   # the launcher must not look for DLLs in Setup's temporary folder
            env = {k: v for k, v in clean_env().items() if not k.startswith('_PYI_') and k != '_MEIPASS2'}
            subprocess.Popen([launcher, 'launch', '--game', game, '--mode', 'player'], cwd=os.path.dirname(launcher), env=env)
            place_log(None, 'started the launcher: %s' % launcher)
            return True
        except OSError as error:
            place_log(None, 'the launcher did not start (%s): %s' % (_why(error), launcher))
    root.deiconify()
    return False


DOTNET9 = (   # LINUX85-P5: Microsoft's own .NET 9 files: name, address, bytes, SHA-512 (Microsoft's release list, Nov 10 2026)
    ('dotnet-runtime-9.0.23-win-x64.zip',
     'https://builds.dotnet.microsoft.com/dotnet/Runtime/9.0.23/dotnet-runtime-9.0.23-win-x64.zip', 35994557,
     '9d8a933589fa79a381d1b831f07ef79793de3f406262bc076b969ea01a85744d6bb45dd64458ee8949e0d69574fb0f0b8949eb3b939afcecf9d071f9615c6acf'),
    ('windowsdesktop-runtime-9.0.23-win-x64.zip',
     'https://builds.dotnet.microsoft.com/dotnet/WindowsDesktop/9.0.23/windowsdesktop-runtime-9.0.23-win-x64.zip', 39127835,
     '565f8d5f0b7e38270dcc58dbe3bc1790dbde3d3aa8b07c2d923352c1073556e6d1e6340d198a535444461b9bf4f06e51906688416f8fc96247959c3c2c277763'))


def linux_dotnet(say, feedback=None):
    """LINUX85-P5: the downloader and the launcher run on .NET 9 Desktop (x64). Under Proton Setup unpacks Microsoft's two zip files
    into the prefix (Program Files\\dotnet, where the .NET host looks), so the player installs nothing by hand."""
    if not engine.is_wine() or dotnet_desktop9():
        return
    import io
    target = os.path.join(os.environ.get('ProgramW6432') or os.environ.get('ProgramFiles') or r'C:\Program Files', 'dotnet')
    say('Linux / SteamOS (Proton): adding Microsoft .NET 9 (75 MB) for the downloader and the launcher\n')
    if feedback:
        feedback('batch', 'Downloading Microsoft .NET 9', False, len(DOTNET9), sum(r[2] for r in DOTNET9), {r[0]: r[2] for r in DOTNET9})
    for name, url, size, digest in DOTNET9:
        data = fetch(url, binary=True, on_bytes=(lambda got, n=name, s=size: feedback('transfer', n, got, s)) if feedback else None)
        if len(data) != size or hashlib.sha512(data).hexdigest() != digest:
            raise SystemExit('Microsoft .NET 9 did not arrive complete. Check your connection and try again.')
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            z.extractall(target)
        if feedback:
            feedback('archive-ready', name)
    say('.NET Desktop Runtime %s\n' % dotnet_summary())


def linux_downloads(dest):
    """LINUX85-P5: where a Linux browser saves files: the desktop's download folder, ~/Downloads, and Setup's archive folder."""
    home, places = wine_home(), [dest]
    if home:
        try:
            with open(os.path.join(home, '.config', 'user-dirs.dirs'), encoding='utf-8', errors='replace') as f:
                m = re.search(r'^XDG_DOWNLOAD_DIR="([^"]+)"', f.read(), re.M)
            if m:
                places.append(from_unix(m[1]) if m[1].startswith('/') else m[1].replace('$HOME', home))
        except OSError:
            pass
        places.append(os.path.join(home, 'Downloads'))
    return list(dict.fromkeys(os.path.normpath(p) for p in places))


def linux_same_name(a, b):
    """LINUX89-P16: the same file name, also the way browsers write it: "name (1).7z", other separators."""
    plain = [re.sub(r'[^a-z0-9]', '', re.sub(r'\s*\(\d+\)(?=\.[^.]+$)', '', n.lower())) for n in (a, b)]
    return plain[0] == plain[1]


def linux_pickup(rows, missing, dest, done, sink, feedback=None, control=None):
    """LINUX85-P5: the files kja-dl could not fetch by itself. Each page opens in the player's browser; a file in the browser's
    download folder with the right size and SHA-256 is linked (or copied) into the archive folder. Returns (done, still missing)."""
    import webbrowser
    left = [r for r in rows if r['name'] in missing and str(r.get('page', '')).startswith('http')]
    names = {r['name'] for r in left}
    rest = [n for n in missing if n not in names]
    folders, wrong, total, current = linux_downloads(dest), set(), len(left), None
    seen = {}   # LINUX89-P16: files with a wanted name and other content, as they looked in the round before
    if left:
        sink('%s  %d file(s) need your click. Their pages open in your browser one after the other; Setup looks for the files in: %s\n'
             % (time.strftime('%H:%M:%S'), total, ', '.join(folders)))
        if feedback:
            feedback('clicks', total)
    while left:
        if control:
            control.check()
        sizes = {}
        for row in left:
            sizes.setdefault(row['bytes'], []).append(row)
        for folder in folders:
            try:
                entries = [e for e in os.scandir(folder) if e.is_file()]
            except OSError:
                continue
            for entry in entries:
                try:
                    st = entry.stat()
                    key = entry.path, st.st_size, st.st_mtime_ns
                    other = next((r for r in left if linux_same_name(entry.name, r['name'])), None)   # LINUX89-P16
                    if key in wrong or not st.st_size or (st.st_size not in sizes and not other):
                        continue
                    digest = engine.sha_file(entry.path) if st.st_size in sizes else ''
                    row = next((r for r in sizes.get(st.st_size, ()) if r['sha256'] == digest), None)
                    if not row or row not in left:
                        if not other or current is None or seen.get(entry.path) == key:   # unchanged since the last round: complete
                            wrong.add(key)
                            if other:
                                sink('%s  %s in %s is another version (%d bytes, needed: %d bytes)\n'
                                     % (time.strftime('%H:%M:%S'), entry.name, folder, st.st_size, other['bytes']))
                                if feedback and current is not None:
                                    feedback('linux-other', other['name'])
                        seen[entry.path] = key
                        continue
                    target = os.path.join(dest, row['name'])
                    if os.path.normcase(entry.path) != os.path.normcase(target):
                        try:
                            os.link(entry.path, target + '.part')
                        except OSError:
                            shutil.copyfile(entry.path, target + '.part')
                        os.replace(target + '.part', target)
                except OSError as error:   # still being written, or gone again: look again in the next round
                    sink('%s  could not take %s yet (%s)\n' % (time.strftime('%H:%M:%S'), entry.name, type(error).__name__))
                    continue
                left.remove(row)
                done += 1
                sink('%s  %s verified (taken from %s)\n' % (time.strftime('%H:%M:%S'), row['name'], folder))
                if feedback:
                    feedback('archive-ready', row['name'])
        if left and control and control.skip.is_set():
            control.skip.clear()
            rest.append(left.pop(0)['name'])
            sink('%s  skipped by the player: %s\n' % (time.strftime('%H:%M:%S'), rest[-1]))
            continue
        if left and left[0] is not current:
            current = left[0]
            if feedback:
                feedback('needs-click', current['name'], 'nexusmods.com' in current['page'].lower())
                feedback('linux-page', current['page'], total - len(left) + 1, total)
            sink('%s  page opened for %s: %s\n' % (time.strftime('%H:%M:%S'), current['name'], current['page']))
            webbrowser.open(current['page'])
        if left:
            time.sleep(1.5)
    return done, rest


def memory_file():
    return os.path.join(os.environ.get('LOCALAPPDATA') or os.path.expanduser('~'), 'KotorAcademy', 'setup.json')


def last_install():
    try:
        with open(memory_file(), encoding='utf-8') as f:
            dest = json.load(f).get('dest')
    except (OSError, ValueError):
        return None
    # v027k: a stopped install counts too (the folder is remembered when an install starts)
    # (a remembered folder is never the parent of an install: run_engine refuses that before it remembers anything)
    return dest if dest and (is_install(dest) or (os.path.isdir(dest) and not child_install(dest))) else None


def is_install(folder):
    # v027k: a finished install (.kja-setup/installed.json) or one that stopped part-way (.kja-setup-work), with its game folder
    return (os.path.isdir(os.path.join(folder, 'game')) and
            (os.path.isfile(os.path.join(folder, '.kja-setup', 'installed.json')) or os.path.isdir(os.path.join(folder, '.kja-setup-work'))))


def child_install(folder):
    # v027k: an install one folder below `folder` (for example F:\KotorAcademy\Install), when `folder` itself is not one
    if not folder or is_install(folder):
        return None
    try:
        children = sorted(e.path for e in os.scandir(folder) if e.is_dir() and not e.name.startswith('.'))
    except OSError:
        return None
    return next((os.path.normpath(c) for c in children if is_install(c)), None)


def found_install():
    # v027k: nothing remembered (Setup v32 and older remembered only finished installs): look beside Setup and in X:\KotorAcademy
    places = [HERE] + [letter + r':\KotorAcademy' for letter in 'CDEFGHIJKLMNOPQRSTUVWXYZ']
    if wine_home():   # LINUX85-P5: a new Proton prefix remembers nothing; the install itself is still in the home folder
        places.insert(1, os.path.join(wine_home(), 'KotorAcademy'))
    for place in places:
        try:
            if not os.path.isdir(place):
                continue
        except OSError:
            continue
        if is_install(place):
            return place
        inner = child_install(place)
        if inner:
            return inner
    return None


def remember(dest):
    try:
        os.makedirs(os.path.dirname(memory_file()), exist_ok=True)
        with open(memory_file(), 'w', encoding='utf-8') as f:
            json.dump({'dest': os.path.abspath(dest)}, f)
    except OSError:
        pass


def update_folder():
    folder = os.path.join(HERE, 'update')
    return folder if os.path.isfile(os.path.join(folder, 'update-manifest-v2.json')) else None


def update_version():
    try:
        with open(os.path.join(update_folder(), 'update-manifest-v2.json'), encoding='utf-8') as f:
            return str(json.load(f).get('version') or '')
    except (OSError, ValueError, TypeError):
        return ''


def _desktop_folders(root):
    folder = os.path.join(root, 'shared', 'Microsoft.WindowsDesktop.App')
    try:
        return {n for n in os.listdir(folder) if os.path.isdir(os.path.join(folder, n)) and n[:1].isdigit()}
    except OSError:
        return set()


def dotnet_desktop_versions():
    """v027h: Microsoft.WindowsDesktop.App versions on this PC, {'x64': set, 'x86': set}. x64 is what the launcher needs; looks where
    its .NET host looks (DOTNET_ROOT_X64 / DOTNET_ROOT, the registered x64 InstallLocation, Program Files) + the installers' version list."""
    x64, x86 = set(), set()
    roots = [os.environ.get('DOTNET_ROOT_X64') or '', os.environ.get('DOTNET_ROOT') or '']
    try:
        import winreg
        for view in (winreg.KEY_WOW64_32KEY, winreg.KEY_WOW64_64KEY):
            try:
                with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r'SOFTWARE\dotnet\Setup\InstalledVersions\x64', 0,
                                    winreg.KEY_READ | view) as key:
                    roots.append(str(winreg.QueryValueEx(key, 'InstallLocation')[0]))
            except OSError:
                pass
            try:
                with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE,
                                    r'SOFTWARE\dotnet\Setup\InstalledVersions\x64\sharedfx\Microsoft.WindowsDesktop.App', 0,
                                    winreg.KEY_READ | view) as key:
                    i = 0
                    while True:
                        try:
                            name = winreg.EnumValue(key, i)[0]
                        except OSError:
                            break
                        if name[:1].isdigit():
                            x64.add(name)
                        i += 1
            except OSError:
                pass
    except ImportError:
        pass
    roots.append(os.path.join(os.environ.get('ProgramW6432') or os.environ.get('ProgramFiles') or r'C:\Program Files', 'dotnet'))
    for root in roots:
        if root:
            x64 |= _desktop_folders(root)
    x86 |= _desktop_folders(os.path.join(os.environ.get('ProgramFiles(x86)') or r'C:\Program Files (x86)', 'dotnet'))
    return {'x64': x64, 'x86': x86}


def _vkey(v):
    return [int(p) if p.isdigit() else 0 for p in re.split(r'[.-]', v)[:3]]


def dotnet_summary(found=None):
    found = found or dotnet_desktop_versions()
    return ' | '.join('%s: %s' % (arch, ', '.join(sorted(found[arch], key=_vkey)) or 'none') for arch in ('x64', 'x86'))


def dotnet_desktop9():
    return any(v.startswith('9.') for v in dotnet_desktop_versions()['x64'])


def dotnet_note():
    """None when the launcher's runtime (.NET 9 Desktop Runtime x64) is there, else the text Setup shows."""
    found = dotnet_desktop_versions()
    if any(v.startswith('9.') for v in found['x64']) or engine.is_wine():   # LINUX85-P5: linux_dotnet() adds it
        return None
    have = []
    if found['x64']:
        have.append('.NET Desktop Runtime ' + ', '.join(sorted(found['x64'], key=_vkey)) + ' (x64)')
    if found['x86']:
        have.append(', '.join(sorted(found['x86'], key=_vkey)) + ' (x86 - the launcher needs x64)')
    return ('The Kotor Academy launcher needs Microsoft .NET 9 Desktop Runtime (x64). Found on this PC: %s. '
            'A newer .NET (10) does not replace .NET 9 - they install side by side. Get ".NET Desktop Runtime 9 (x64)" from '
            'https://dotnet.microsoft.com/download/dotnet/9.0 before you press Play.' % ('; '.join(have) or 'no .NET Desktop Runtime'))


def manifest_path():
    # Either the Setup folder layout (manifest/, packs/, tools/) or every release file in one flat folder.
    rows = sorted(glob.glob(os.path.join(HERE, 'manifest', '*.json.gz'))) + sorted(glob.glob(os.path.join(HERE, 'KJA_*.json.gz')))
    # v030: the newest release, not the last name (an old installer's list can sort after a newer one's)
    return max(rows, key=lambda r: (release_number(list_version(r)), os.path.dirname(r) == HERE)) if len(rows) > 1 else rows[0] if rows else None


LIST_VERSIONS = {}


def list_version(path):
    """v030: the release a file list installs ('v0.2.25'), or ''."""
    try:
        stamp = os.stat(path)
    except OSError:
        return ''
    key = path, stamp.st_size, stamp.st_mtime_ns
    if key not in LIST_VERSIONS:
        try:
            with gzip.open(path, 'rt', encoding='utf-8') as f:
                version = str(json.load(f).get('version') or '')
        except (OSError, ValueError, AttributeError, EOFError):
            version = ''
        LIST_VERSIONS[key] = version if re.fullmatch(r'v?\d{1,9}\.\d{1,9}\.\d{1,9}', version) else ''
    return LIST_VERSIONS[key]


def old_list(dest):
    """Compare the full set with the list Repair actually selects, including interrupted updates."""
    latest = release_number(FULL_TAG or SETUP_INFO.get('tag'))
    if not latest or engine.is_wine():   # LINUX89-P15: prepare_steam looks after the newest files
        return ''
    chosen = install_manifest(dest, manifest_path(), preview=True)
    ours = list_version(chosen) if chosen else ''
    if release_number(ours) >= latest:
        return ''
    version = 'v' + '.'.join(map(str, latest))
    local = ('Repair would install %s.' % ours if ours else 'Setup needs a local file list to repair this installation.')
    return '%s Download and install Kotor Academy %s instead?' % (local, version)


def pack_folder():
    folder = os.path.join(HERE, 'packs')
    if os.path.isfile(os.path.join(folder, 'INDEX.json')) and os.path.dirname(manifest_path() or '') != HERE:
        return folder
    flat = os.path.join(HERE, 'KJA_PACK_INDEX.json')
    if os.path.isfile(flat):
        try:
            index = os.path.join(HERE, 'INDEX.json')
            # v022: refresh the index when the release's pack index changed (a Setup folder from an earlier installer keeps
            # its old INDEX.json, which points at the old packs).
            if not os.path.isfile(index) or open(index, 'rb').read() != open(flat, 'rb').read():
                shutil.copyfile(flat, index)
            return HERE
        except OSError:
            pass
    return HERE if os.path.isfile(os.path.join(HERE, 'INDEX.json')) else folder


def stale_packs():
    """v024: KJA_PACK_*.zip files beside Setup whose size differs from this release's pack index (an earlier release's pack, or a
    partial copy). Install / Repair reads packs without downloading, so such a file used to stop the install with a KeyError."""
    try:
        folder = pack_folder()
        parts = json.load(open(os.path.join(folder, 'INDEX.json'), encoding='utf-8')).get('parts') or {}
    except (OSError, ValueError, TypeError, AttributeError):
        return []
    bad = []
    for name, part in sorted(parts.items()):
        path = os.path.join(folder, name)
        if os.path.isfile(path) and part.get('bytes') and os.path.getsize(path) != part['bytes']:
            bad.append(name)
    return bad


def tools_folder():
    folder = os.path.join(HERE, 'tools')
    packed = os.path.join(HERE, 'KJA-tools.zip')
    if not os.path.isfile(os.path.join(folder, '7z.exe')) and os.path.isfile(packed):
        try:
            import zipfile
            with zipfile.ZipFile(packed) as z:
                for name in z.namelist():
                    if re.fullmatch(r'tools/[A-Za-z0-9_.\- ]{1,60}', name):
                        z.extract(name, HERE)
        except (OSError, ValueError, zipfile.BadZipFile):
            pass
    return folder


def own_archives():
    # Our own archives (no download page) come as one bundle with the release; unpack it once beside Setup.
    folder = os.path.join(HERE, 'kja_archives')
    packed = os.path.join(HERE, 'KJA-own-archives.zip')
    if os.path.isfile(packed) and not os.path.isfile(os.path.join(folder, '.complete')):
        try:
            import zipfile
            os.makedirs(folder, exist_ok=True)
            with zipfile.ZipFile(packed) as z:
                for info in z.infolist():
                    name = info.filename
                    if info.is_dir() or '/' in name or chr(92) in name or name in ('', '.', '..') or ':' in name:
                        continue
                    with z.open(info) as source, open(os.path.join(folder, name), 'wb') as target:
                        shutil.copyfileobj(source, target, 1 << 20)
            open(os.path.join(folder, '.complete'), 'w').close()
        except (OSError, ValueError, zipfile.BadZipFile):
            pass
    return folder


def original_folders(chosen):
    rows, seen = [], set()
    for folder in (chosen, own_archives(), HERE):
        key = os.path.normcase(os.path.abspath(folder)) if folder else ''
        if key and key not in seen and os.path.isdir(folder):
            seen.add(key)
            rows.append(folder)
    return rows or [chosen]


REPO = 'CrispyW0nton/Kotor-Academy-Expanded-Galaxy'
UA = {'User-Agent': 'KotorAcademySetup/0.2', 'Accept': 'application/vnd.github+json'}
OURS = re.compile(r'(KJA_PACK_[A-Z]\d{3}\.zip|KJA_PACK_INDEX\.json|KJA_live-[A-Za-z0-9._-]+\.json\.gz|KJA-own-archives\.zip|KJA-tools\.zip|SHA256SUMS_[A-Za-z0-9._-]+\.txt)')


# v047: a release with a GOG set carries KJA-GOG-setup.json (signed). It names every file of the set with its size, SHA-256 and the
# release it is on: a complete file list, the pack index, the packs of the last full release and the packs with everything newer.
# The names stay clear of KJA_*.json.gz / KJA_PACK_INDEX.json, which mark a Steam set.
GOG_DISCOVERY = 'KJA-GOG-setup.json'
GOG_MANIFEST = 'KJA-GOG-list.json.gz'
GOG_INDEX = 'KJA-GOG-packs.json'
GOG_PACK = re.compile(r'KJA-GOG-pack-[0-9a-f]{8}\.zip|KJA_PACK_[A-Z][0-9]{3}\.zip')
GOG_REQUIRED = {GOG_MANIFEST, GOG_INDEX, 'KJA-own-archives.zip', 'KJA-tools.zip'}
GOG_EXES = {'game/swkotor2.exe', 'k1game/swkotor2.exe'}
GOG_DROP = {'game/steam_api.dll', 'k1game/steam_api.dll'}

SETUP_VERSION = 49   # v049 (Dec 25 2026, COORD: Setup 49 for Nexus): LINK93 + LINK93b own copies, the .NET 9 text shown, no antivirus-exception advice, no Linux mark, version in the file properties. Was: v048 (Dec 23 2026): GOG support + withdrawn files leave the whole install (apply_gog85 3baaccc9). Was: v047 (Dec 22 2026): an update keeps a missing SWTOR folder recorded at install (SWTOR47 log line, backend --swtor-optional); v0.2.80-v0.2.84 in PUBLIC_DESCENDANTS (Lite/Custom). v046 (Dec 21 2026, a player ticket: Setup closed ~5 s after start, then Windows could not open KJA-Setup.exe): when the self-update cannot copy itself over the old Setup or cannot start it, this verified copy runs in place, says why and logs it to KJA_SETUP_PLACE.txt; every window start is logged there too. Was: v045 (Dec 20 2026, director: "build it as Setup 45"): v044 + Lite also leaves out the HD texture packs (kja_profile_v003 part hdtex: 17 archives not downloaded, original textures used, 9 names from the base mods; only on a release whose game helper knows the part, else Lite keeps them) + "HD textures" in Custom + measured sizes + a .NET 9 message when the downloader cannot start. Was: v044 (Dec 20 2026): v043 + kja-dl 0.1.15 (one Nexus download at a time, its page stays until the file is checked, "Done / Next" line, stopped downloads keep their place with the reason, the window's page loads / presses / pop-ups / downloads in the log; Nexus advert pop-ups no longer replace the page) + archives an earlier run left in another "Downloaded mod archives" folder are reused (earlier_archives) + no bundled built-in provenance file (it matched one old release only). Was: v043 (Dec 17 2026, director: "setup retries the downloads on its own if they stop"): kja-dl 0.1.13 (downloader_v013) resumes an interrupted browser download up to 3 times (5/15/45 s), else puts it back at the end of the queue for a new click, and opens the next page only once bytes arrive; the "interrupted" lines go to this log. Was: v042 (Dec 17 2026, ticket a player ticket): Setup run from Downloads, Desktop, Documents, OneDrive, a zip / temp folder or a folder with other files offers one button that moves it to <drive>:\KJA_Setup and restarts it there; update path unchanged; Mods skip desktop.ini / Thumbs.db / *.nss loose files. Was 41: v040 (Dec 16 2026): Mods: TSLPatcher mods patch our text-form 2DAs (appearance/placeables/repute) and skip unknown columns like TSLPatcher; engine v020d: a folder with no install record is checked by hash. Was 39: v023 (Dec 16 2026): Mods page, K1 community, feedback, language safety, v023 cards A/B/C. Was 38: v030 (Dec 11 2026): = v029i + Install / Repair never puts an older release back, every releases page is read, kja-dl 0.1.12 (Echoes .95d)
LATEST, SOURCES = 'KJA_SETUP_LATEST.json', 'KJA_MOD_SOURCES.json'
RELEASE_KEY_SPKI = 'MIIBojANBgkqhkiG9w0BAQEFAAOCAY8AMIIBigKCAYEAqoi2U60fd6KqXg+2ElCND8NCWmZeKQYO2EyjrIGMoAi8euqrgjHWuGaDcTJYHWzhse25j2JOo9EGYFoodxdKs4nztCoV3j7QlaPAVOs4hBJOrZ3nfJ/dhx6UWrYFZClAedIzW7btEXYxlfRcX9N138TyEkr6vF71H03ooip7YJF4TVvarfb4+Zjql/pEja/tKLNjQFE/ypv54yZ9x9vZBSnglmLNrx53866D230L1+ZKkokdWbeYr1z7q7XLHtCMyc06aGjKR9hqttbTKcCauGwLQiCKdFMDYa4LIiyFU57hjrzJ6d08uTeuQiwzPzBfTnQUIaN6G8E4fw+vOCmKadiQmnO6R1sg5+g1fNGdHMHTHOymyP9TlJDGHrGY/4iCC6//EnmtTh8FpSR5yLcerlrFG0RDCtEeujDka2vejmtLrO6PWMYEFdnRLtK1O/LBVkedE3/eLxwwIS9i2sLk3Ppsc3Ro9KBQfWn7y0ufgNLN0KpE77mN9SUNI8AwjX7bAgMBAAE='   # trust_v002/release_service_v001.json (fc239d1b...)
SETUP_INFO = {}
RELEASES_PAGE = 'https://github.com/%s/releases/latest' % REPO


def own_version():
    try:
        return int(os.environ.get('KJA_SETUP_TEST_VERSION') or SETUP_VERSION)
    except ValueError:
        return SETUP_VERSION


def clean_env():
    """the environment for a Setup this one starts: test switches are never passed on"""
    return {k: v for k, v in os.environ.items() if not k.startswith('KJA_SETUP_TEST_')}


TLS_PATH = []   # v027d: the certificate stores the last successful fetch used ('windows' or 'bundled roots')


def _tls_context(bundled):
    """Windows certificate store; with bundled=True also the Mozilla root list shipped inside Setup (certifi). Verification and host
    name checks stay on in every case. Test switch KJA_SETUP_TEST_EMPTY_STORE starts from a store with no roots at all, so a test
    proves the bundled list alone is enough."""
    import ssl
    if os.environ.get('KJA_SETUP_TEST_EMPTY_STORE'):
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    else:
        ctx = ssl.create_default_context()
    if bundled:
        import certifi
        ctx.load_verify_locations(certifi.where())
    return ctx


def _certificate_error(error):
    import ssl
    return isinstance(error, ssl.SSLCertVerificationError) or isinstance(getattr(error, 'reason', None), ssl.SSLCertVerificationError)


def fetch(url, binary=False, on_bytes=None):
    """v027d (Discord a player ticket: CERTIFICATE_VERIFY_FAILED, 'unable to get local issuer certificate'): Windows adds most root
    certificates only when a browser first needs them, so a PC that never opened github.com in Edge / Chrome can lack the root that
    Python checks against. First try the Windows store; on a certificate failure (only that), try again with the Windows store plus
    the bundled Mozilla root list. Never without verification."""
    import urllib.request
    for bundled in (False, True):
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=60, context=_tls_context(bundled)) as r:
                if on_bytes:
                    data = bytearray()
                    while block := r.read(256 << 10):
                        data.extend(block)
                        on_bytes(len(data))
                else:
                    data = r.read()
            break
        except Exception as error:
            if bundled or not _certificate_error(error):
                raise
            print('Secure connection: Windows could not confirm the certificate of %s; checking it with the root list in Setup.'
                  % url.split('/')[2])
    path = 'bundled roots' if bundled else 'windows'
    if TLS_PATH[-1:] != [path]:
        TLS_PATH.append(path)
        if bundled:
            print('Secure connection confirmed with the root list in Setup.')
    return data if binary else json.loads(data)


def net_check(argv):
    """v027d: 'KJA-Setup.exe net-check [out.txt]': reach the release and its signed Setup version file; writes the result and the
    certificate path used (default KJA_NET_CHECK.txt beside Setup). For support: a player can run it and send the file."""
    out = argv[0] if argv else os.path.join(HERE, 'KJA_NET_CHECK.txt')
    info, reason = setup_check()
    lines = [time.strftime('%Y-%m-%d %H:%M:%S') + ' Kotor Academy Setup v%d net-check' % SETUP_VERSION,
             ('release %s reached; Setup version file signed, setup_version %d' % (info['tag'], info['setup_version'])) if info
             else 'release NOT reached: ' + reason,
             'certificate path: ' + (' then '.join(TLS_PATH) or 'none'),
             '.NET Desktop Runtime ' + dotnet_summary()]
    with open(out, 'w', encoding='utf-8') as f:
        f.write(chr(10).join(lines) + chr(10))
    return 0 if info else 1


UPDATE_STOP = 'Update stopped. Run Kotor Academy Setup and choose Download and install.'
NEWEST = ['']   # v047: the newest release of any kind that full_release saw, to tell a GOG owner when its GOG files are not out yet
FULL_TAG = ''  # Display hint only. Never use this to authorize a Setup self-update.


def plain_net(error):
    """v048: one plain sentence for a connection problem, or '' when the error is something else."""
    import socket, ssl, urllib.error
    if isinstance(error, urllib.error.HTTPError):
        if error.code in (403, 429):
            return ('GitHub is limiting downloads from your connection for now. Wait about an hour, then press the same button again; '
                    'files already downloaded are kept.')
        if error.code >= 500:
            return 'GitHub is not answering right now (error %d). Try again in a few minutes; files already downloaded are kept.' % error.code
        return 'GitHub refused the request (error %d). Try again later; files already downloaded are kept.' % error.code
    reason = getattr(error, 'reason', None) if isinstance(error, urllib.error.URLError) else error
    if isinstance(reason, ssl.SSLError) or _certificate_error(error):
        return ('Windows could not confirm the secure connection to GitHub. Check the date and time of the PC, or a firewall or antivirus '
                'that checks web traffic, then press the same button again.')
    if isinstance(reason, socket.gaierror):
        return ('Setup cannot reach the internet: the name github.com could not be looked up. Check your connection, then press the same '
                'button again; files already downloaded are kept.')
    if isinstance(reason, TimeoutError):
        return 'The connection to GitHub timed out. Check your connection, then press the same button again; files already downloaded are kept.'
    if isinstance(reason, (ConnectionError, HTTPException)):
        return 'The connection to GitHub was cut. Press the same button again; Setup continues where it stopped.'
    if isinstance(error, urllib.error.URLError):
        return ('Setup cannot reach GitHub (%s). Check your connection, then press the same button again; files already downloaded are kept.'
                % type(reason).__name__)
    return ''


RELEASE_CACHE = os.path.join(HERE, 'kja_download_work', 'release_cache_v048.json')


def _release_cache():
    try:
        with open(RELEASE_CACHE, encoding='utf-8') as f:
            data = json.load(f)
        return data if isinstance(data, dict) else {}
    except (OSError, ValueError):
        return {}


def _save_release_cache(key, value):
    data = _release_cache()
    data[key] = value
    try:
        os.makedirs(os.path.dirname(RELEASE_CACHE), exist_ok=True)
        with open(RELEASE_CACHE + '.tmp', 'w', encoding='utf-8') as f:
            json.dump(data, f)
        os.replace(RELEASE_CACHE + '.tmp', RELEASE_CACHE)
    except OSError:
        pass


def full_release(marker='KJA_PACK_INDEX.json'):
    """v048: the lookup below online; without a connection the release it found last time (its files are then checked on disk)."""
    try:
        found = _full_release_online(marker)
    except SystemExit:
        raise
    except Exception as error:
        plain = plain_net(error)
        cached = _release_cache().get('release:' + marker)
        if not plain:
            raise
        if not cached:
            raise SystemExit(plain)
        print('No connection to GitHub: %s Setup continues with the release it found last time (%s); every file it needs is checked on '
              'your disk.' % (plain.split('. ')[0] + '.', cached['tag']))
        return cached['tag'], cached['names']
    _save_release_cache('release:' + marker, {'tag': found[0], 'names': found[1]})
    return found


def _full_release_online(marker='KJA_PACK_INDEX.json'):
    """The newest published release that carries a full install set (KJA_PACK_INDEX.json; v047: GOG_DISCOVERY for the GOG set)."""
    best = None
    test = os.environ.get('KJA_SETUP_TEST_RELEASES')
    for page in range(1, 11):   # v030: every page (it read only the newest 30 releases)
        rows = fetch(test or 'https://api.github.com/repos/%s/releases?per_page=100&page=%d' % (REPO, page))
        for rel in rows:
            if rel.get('draft') or rel.get('prerelease'):
                continue
            names = {a['name']: a for a in rel.get('assets', [])}
            tag = rel.get('tag_name', '')
            if 'update-manifest-v2.json' in names and re.fullmatch(r'beta-v\d{1,9}\.\d{1,9}\.\d{1,9}', tag):
                NEWEST[0] = max(NEWEST[0], tag, key=release_number)
            if marker in names and re.fullmatch(r'(?:(?:installer|beta)-)?v?\d{1,9}\.\d{1,9}\.\d{1,9}', tag):
                if best is None or release_number(tag) > release_number(best[0]):
                    best = tag, names
        if test or len(rows) < 100:
            break
    if best:
        return best
    if marker == GOG_DISCOVERY:
        raise SystemExit('Kotor Academy is not out for the GOG version of KOTOR II yet. Nothing was changed. '
                         'Open Setup again after the next release, it looks for the GOG files each time.')
    if marker == STEAM_DISCOVERY:   # LINUX93-P22
        raise SystemExit(LINUX_NOT_HERE)
    raise SystemExit('No full install set found on the Kotor Academy releases page. Check your internet connection.')


def setup_check():
    """v025: (info, reason). info = the release's KJA_SETUP_LATEST.json after its signature checked out (plus 'tag' and 'assets'),
    or None and the reason it could not be checked."""
    global FULL_TAG
    FULL_TAG = ''
    try:
        tag, assets = full_release()
        FULL_TAG = tag
        if LATEST not in assets or LATEST + '.sig' not in assets:
            return None, 'the release has no Setup version file yet'
        data = fetch(assets[LATEST]['browser_download_url'], binary=True)
        sig = fetch(assets[LATEST + '.sig']['browser_download_url'], binary=True)
    except SystemExit as stop:
        return None, str(stop.code)
    except Exception as error:
        return None, 'no connection (%s)' % type(error).__name__
    n, e = updater.spki_numbers(base64.b64decode(RELEASE_KEY_SPKI))
    if not updater.rsa_verify(data, sig, n, e):
        return None, 'its version file is not signed with the Kotor Academy release key'
    try:
        info = json.loads(data.decode('utf-8'))
        info['setup_version'], info['min_setup_version'] = int(info['setup_version']), int(info['min_setup_version'])
        info['bytes'], info['sha256'] = int(info['bytes']), str(info['sha256']).lower()
    except (ValueError, KeyError, TypeError, UnicodeDecodeError):
        return None, 'its version file is unreadable'
    info['tag'], info['assets'] = tag, assets
    SETUP_INFO.clear()
    SETUP_INFO.update(info)
    return info, ''


def fetch_setup(info, sink, feedback=None):
    """v025: the release's Setup beside this one as KJA-Setup.new.exe, after its size and SHA-256 match the signed version file."""
    name = info.get('name') or 'KJA-Setup.exe'
    asset = info['assets'].get(name)
    if not asset:
        raise SystemExit('The release has no %s.' % name)
    sink('Downloading the current Setup (v%d, %.1f MB)\n' % (info['setup_version'], info['bytes'] / 1e6))
    if feedback:
        size = info['bytes']
        feedback('batch', 'Downloading the new Setup', False, 1, size, {name: size})
        data = fetch(asset['browser_download_url'], binary=True, on_bytes=lambda n: feedback('transfer', name, n, size))
    else:
        data = fetch(asset['browser_download_url'], binary=True)
    if len(data) != info['bytes'] or hashlib.sha256(data).hexdigest() != info['sha256']:
        raise SystemExit('The downloaded Setup does not match the signed version file. Nothing was changed.')
    new = os.path.join(HERE, 'KJA-Setup.new.exe')
    with open(new, 'wb') as f:
        f.write(data)
    return new


def finish_self_update(argv):
    """v025: 'KJA-Setup.new.exe setup-self-update <old exe> <old pid>': wait for the old Setup to close, copy this file over it,
    start it. The started Setup removes KJA-Setup.new.exe (a byte-identical copy of itself)."""
    target, pid = argv[0], int(argv[1])
    if os.name == 'nt':
        import ctypes
        handle = ctypes.windll.kernel32.OpenProcess(0x00100000, False, pid)   # SYNCHRONIZE
        if handle:
            ctypes.windll.kernel32.WaitForSingleObject(handle, 60000)
            ctypes.windll.kernel32.CloseHandle(handle)
    error = None
    for _ in range(60):
        try:
            shutil.copyfile(sys.executable, target + '.part')
            os.replace(target + '.part', target)
            break
        except OSError as failure:
            error = failure
            time.sleep(1)
    else:
        return self_update_in_place(target, 'Windows did not let Setup replace %s (%s)' % (target, _why(error)))
    try:
        subprocess.Popen([target], cwd=os.path.dirname(target), env=clean_env())
    except OSError as failure:
        return self_update_in_place(target, 'Windows could not start the updated %s (%s)' % (target, _why(failure)))
    place_log(None, 'self-update: replaced and started %s' % target)
    return 0


def _why(error):
    if error is None:
        return 'unknown reason'
    return '%s%s' % (type(error).__name__, ', Windows error %d' % error.winerror if getattr(error, 'winerror', None) else '')


def self_update_in_place(target, why):
    """v046 (Dec 21 2026, a player report): the updated Setup could not take the old one's place (antivirus or a file lock). This copy
    (KJA-Setup.new.exe, the same verified Setup) runs as Setup from where it is, after one message that says why."""
    place_log(None, 'self-update fallback: %s; running %s instead' % (why, sys.executable))
    text = ('Setup updated itself to v%d, but %s.\n\nAnother program is holding or blocking the file, often a security program. '
            'Setup will run from KJA-Setup.new.exe this time.\n\nPlease tell us which program stopped it (Discord or GitHub). '
            'You can also download KJA-Setup.exe again into a folder of its own, for example C:\\KJA_Setup.' % (SETUP_VERSION, why))   # AV49
    if os.name == 'nt':
        try:
            import ctypes
            ctypes.windll.user32.MessageBoxW(None, text, 'Kotor Academy Setup', 0x30)
        except Exception:
            pass
    window()
    return 0


SETUP_HOME = 'KJA_Setup'
SETUP_DIRS = {'manifest', 'packs', 'tools', 'kja_archives'}
SETUP_NAMES = {'kja-own-archives.zip', 'kja-tools.zip', 'kja_mod_sources.json', 'kja_pack_index.json', 'index.json', 'kja_setup_latest.json',
               'kja_setup_latest.json.sig', 'license-gpl-3.0.txt', 'read_me_first.txt', 'third_party_notices.md', 'kja_setup_place.txt'}
SETUP_PATTERN = re.compile(r'^(kja_pack_.*\.zip|kja_.*\.json\.gz|kja_openjk_source_.*\.zip|player_downloads_.*\.csv|sha256sums_.*\.txt|kja-setup.*\.exe)$')
SETUP_KEEPS_WORK = ('originals', 'kja_download_work')   # Setup already works here: a move would leave this behind
KNOWN_FOLDERS = (('Downloads', '{374DE290-123F-4565-9164-39C4925E467B}'), ('Desktop', '{B4BFCC3A-DB2C-424C-B029-7FE99A87C641}'),
                 ('Documents', '{FDD39AD0-238F-46AF-ADB4-6C85480369C7}'))


def _known_folder(guid):
    """v042: a Windows known folder (follows OneDrive / redirected Desktop and Documents), '' when unknown."""
    try:
        import ctypes, uuid
        from ctypes import wintypes

        class GUID(ctypes.Structure):
            _fields_ = [('d1', wintypes.DWORD), ('d2', wintypes.WORD), ('d3', wintypes.WORD), ('d4', ctypes.c_ubyte * 8)]
        u = uuid.UUID(guid)
        g = GUID(u.fields[0], u.fields[1], u.fields[2], (ctypes.c_ubyte * 8)(*u.bytes[8:]))
        out = ctypes.c_void_p()
        if ctypes.windll.shell32.SHGetKnownFolderPath(ctypes.byref(g), 0, None, ctypes.byref(out)) != 0:
            return ''
        path = ctypes.wstring_at(out.value)
        ctypes.windll.ole32.CoTaskMemFree(out)
        return path or ''
    except Exception:
        return ''


def _is_setup_own(name):
    """v042: a name from a Kotor Academy installer set (the release's own asset names), not just any kja* file."""
    low = name.lower()
    return low in SETUP_DIRS or low in SETUP_NAMES or bool(SETUP_PATTERN.match(low))


SYSTEM_FOLDERS = (('Program Files', ('ProgramFiles', 'ProgramFiles(x86)', 'ProgramW6432'), (r'C:\Program Files', r'C:\Program Files (x86)')),
                  ('Windows', ('SystemRoot', 'windir'), (r'C:\Windows',)),
                  ('ProgramData', ('ProgramData', 'ALLUSERSPROFILE'), (r'C:\ProgramData',)))


def system_folder(here=None):
    """v042 (Dec 17 2026, a player ticket): 'Program Files' / 'Windows' / 'ProgramData' when Setup is inside one, else ''.
    Setup never writes its downloads and work folders there: it moves out, or it closes."""
    norm = os.path.normcase(os.path.abspath(here or HERE))
    for label, names, defaults in SYSTEM_FOLDERS:
        for top in [os.environ.get(n, '') for n in names] + list(defaults):
            top = os.path.normcase(os.path.abspath(top)) if top else ''
            if top and (norm == top or norm.startswith(top.rstrip('\\') + '\\')):
                return label
    return ''


def setup_place_problem(here=None):
    """v042 (Dec 17 2026, ticket a player ticket: Setup closed by itself ~10 s after start): why Setup should not run from its
    folder, or ''. Downloads, Desktop, Documents, OneDrive and zip / temp folders are where antivirus and sync tools most often
    block or close a program; a folder full of other files makes Setup's own files hard to find."""
    here = os.path.abspath(here or HERE)
    norm = os.path.normcase(here)
    parent, name = os.path.split(norm)
    if name == os.path.normcase(SETUP_HOME) and os.path.splitdrive(parent)[1] in ('', '\\'):
        return ''
    if name == '.kja-setup' or os.path.isfile(os.path.join(here, '.kja-setup', 'installed.json')) \
            or os.path.isfile(os.path.join(here, 'KotorAcademy.exe')):
        return ''
    system = system_folder(here)
    if system:   # before the work-folder check: a Setup that already made originals here must still move out
        return 'it is in the %s folder' % system
    if any(os.path.exists(os.path.join(here, n)) for n in SETUP_KEEPS_WORK):
        return ''

    def inside(top):
        top = os.path.normcase(os.path.abspath(top)) if top else ''
        return bool(top) and (norm == top or norm.startswith(top.rstrip('\\') + '\\'))
    import tempfile
    if inside(tempfile.gettempdir()) or inside(os.environ.get('TEMP', '')) or '.zip\\' in norm + '\\':
        return 'it is running from inside a zip file or a temporary folder'
    for var in ('OneDrive', 'OneDriveConsumer', 'OneDriveCommercial'):
        if inside(os.environ.get(var, '')):
            return 'it is in a OneDrive folder'
    if '\\onedrive' in norm:
        return 'it is in a OneDrive folder'
    for label, guid in KNOWN_FOLDERS:
        if inside(_known_folder(guid)) or inside(os.path.join(os.path.expanduser('~'), label)):
            return 'it is in your %s folder' % label
    try:
        other = [n for n in os.listdir(here) if not _is_setup_own(n)]
    except OSError:
        return ''
    if other:
        return 'its folder also holds %d other file(s)' % len(other)
    return ''


def _setup_files():
    """v042: what a move copies: this Setup (as KJA-Setup.exe) and Setup's own files beside it, never other copies of Setup."""
    exe = os.path.normcase(os.path.abspath(sys.executable))
    rows = [(sys.executable, 'KJA-Setup.exe')]
    for name in sorted(os.listdir(HERE)):
        path = os.path.join(HERE, name)
        low = name.lower()
        if os.path.normcase(os.path.abspath(path)) == exe or not _is_setup_own(name) or low in SETUP_KEEPS_WORK or low == 'kja_setup_place.txt':
            continue
        if low.startswith('kja-setup') and low.endswith('.exe'):
            continue
        rows.append((path, name))
    return rows


def _tree_bytes(path):
    if os.path.isfile(path):
        return os.path.getsize(path)
    total = 0
    for top, _, names in os.walk(path):
        for n in names:
            try:
                total += os.path.getsize(os.path.join(top, n))
            except OSError:
                pass
    return total


def setup_home(need):
    """v042: C:/KJA_Setup when C: has room, else the first other fixed drive with room; '' when none has."""
    import ctypes
    for letter in 'CDEFGHIJKLMNOPQRSTUVWXYZ':
        drive = letter + ':\\'
        try:
            if ctypes.windll.kernel32.GetDriveTypeW(drive) != 3:   # DRIVE_FIXED
                continue
            if shutil.disk_usage(drive).free >= need + (256 << 20):
                return drive + SETUP_HOME
        except (OSError, AttributeError):
            continue
    return ''


def place_log(folder, text):
    """v042: one line per decision, KJA_SETUP_PLACE.txt beside the moved Setup (or in the temp folder when Setup stayed)."""
    try:
        import tempfile
        with open(os.path.join(folder or tempfile.gettempdir(), 'KJA_SETUP_PLACE.txt'), 'a', encoding='utf-8') as f:
            f.write('%s Setup v%d %s\n' % (time.strftime('%Y-%m-%d %H:%M:%S'), SETUP_VERSION, text))
    except OSError:
        pass


def place_box(root, reason, target, need, required=False):
    """v042: a plain message in the Setup look with one button. True when the player pressed it. Closing it keeps Setup here,
    or, when required (a system folder), closes Setup."""
    import tkinter as tk
    box, answer = tk.Toplevel(root), []
    box.withdraw()
    box.title('Move Setup')
    box.configure(bg=BG, highlightbackground=GOLD, highlightcolor=GOLD, highlightthickness=1)
    box.resizable(False, False)
    box.transient(root)
    tk.Frame(box, bg='#7a1612', height=2).pack(fill='x', padx=24, pady=(14, 0))
    if required:
        text = ('Setup cannot work from here: %s. Windows protects this folder, so Setup cannot keep its downloads and files '
                'there.\n\nSetup will copy itself (%d MB) to %s and start again from there. Your games and saves stay as they '
                'are. Files Setup already made here are no longer used; you can delete this folder later. Closing this message '
                'closes Setup.' % (reason, max(1, need >> 20), target))
    else:
        text = ('Setup should not run from here: %s. Windows, antivirus and sync tools often block or close programs started '
                'from such folders.\n\nSetup will copy itself (%d MB) to %s and start again from there. Your games, saves and '
                'downloads stay as they are.' % (reason, max(1, need >> 20), target))
    tk.Label(box, text=text, fg=TEXT, bg=BG, font=(UI_FONT, 11), wraplength=460, justify='center').pack(padx=28, pady=16)

    def close(value):
        answer.append(value)
        box.destroy()
    button = tk.Button(box, text='Move Setup to %s and restart' % target, bg=GOLD, fg='#101216', relief='flat', padx=18, pady=6,
                       font=(UI_FONT, 10, 'bold'), command=lambda: close(True))
    button.pack(pady=(0, 18))
    box.bind('<Escape>', lambda e: close(False))
    box.protocol('WM_DELETE_WINDOW', lambda: close(False))
    box.update_idletasks()
    box.geometry('+%d+%d' % (root.winfo_rootx() + (root.winfo_width() - box.winfo_reqwidth()) // 2,
                             root.winfo_rooty() + max(20, (root.winfo_height() - box.winfo_reqheight()) // 3)))
    dark_title(box)
    box.deiconify()
    box.grab_set()
    button.focus_set()
    root.wait_window(box)
    return bool(answer and answer[0])


def offer_setup_move(root):
    """v042: True when this Setup was copied to <drive>:/KJA_Setup and started there (this window then closes). Any failure
    keeps Setup running where it is; the update path is unchanged."""
    if not FROZEN or os.name != 'nt' or os.environ.get('KJA_SETUP_NO_MOVE') or engine.is_wine():   # LINUX85-P5a
        return False
    try:
        reason = setup_place_problem()
        if not reason:
            return False
        required = bool(system_folder())
        rows = _setup_files()
        need = sum(_tree_bytes(src) for src, _ in rows)
        target = setup_home(need)
    except Exception as error:
        place_log(None, 'place check failed (%s) in %s' % (type(error).__name__, HERE))
        return False
    if not target:
        place_log(None, '%s in %s: %s; no fixed drive has %d MB free' % ('closed' if required else 'stayed', HERE, reason, need >> 20))
        return required and place_stop(root, 'no drive has %d MB free for it' % max(1, need >> 20))
    root.update()
    if not place_box(root, reason, target, need, required):
        place_log(None, '%s in %s: %s; the player closed the move message' % ('closed' if required else 'stayed', HERE, reason))
        return required
    try:
        os.makedirs(target, exist_ok=True)
        for src, name in rows:
            dst = os.path.join(target, name)
            if os.path.isdir(src):
                shutil.copytree(src, dst, dirs_exist_ok=True)
            else:
                shutil.copyfile(src, dst + '.part')
                os.replace(dst + '.part', dst)
        new = os.path.join(target, 'KJA-Setup.exe')
        place_log(target, 'moved from %s to %s: %s (%d file(s), %d MB)' % (HERE, target, reason, len(rows), need >> 20))
        subprocess.Popen([new], cwd=target, env=clean_env())
        return True
    except Exception as error:
        place_log(None, 'move from %s to %s failed (%s: %s); Setup %s' % (HERE, target, type(error).__name__, error,
                                                                      'closed' if required else 'stayed'))
        return required and place_stop(root, 'copying it to %s failed (%s)' % (target, type(error).__name__))


def place_stop(root, why):
    """v042: Setup in a system folder could not move: say what to do, then Setup closes (True)."""
    try:
        from tkinter import messagebox
        messagebox.showerror('Move Setup', 'Setup cannot work from %s, and it could not move itself: %s.\n\nCopy KJA-Setup.exe '
                             'to a folder of its own, for example C:\\KJA_Setup, and start it from there.' % (HERE, why), parent=root)
    except Exception:
        pass
    return True


def drop_update_copy():
    """v025: after a self-update, KJA-Setup.new.exe beside this Setup is the same file as this one: remove it."""
    new = os.path.join(HERE, 'KJA-Setup.new.exe')
    if not FROZEN or os.path.normcase(sys.executable) == os.path.normcase(new) or not os.path.isfile(new):
        return
    try:
        if os.path.getsize(new) == os.path.getsize(sys.executable) and engine.sha_file(new) == engine.sha_file(sys.executable):
            os.remove(new)
    except OSError:
        pass


def mod_sources(assets, sink):
    """v025: mod download pages that changed after the build, from KJA_MOD_SOURCES.json on the release; used only when its SHA-256
    is the one in the signed Setup version file."""
    if not SETUP_INFO:
        setup_check()
    want = (SETUP_INFO.get('mod_sources_sha256') or '').lower()
    if not want or SOURCES not in assets:
        return {}
    try:
        data = fetch(assets[SOURCES]['browser_download_url'], binary=True)
    except Exception as error:
        sink('Mod source list not read (%s): the pages in the build are used.\n' % type(error).__name__)
        return {}
    if hashlib.sha256(data).hexdigest() != want:
        sink('Mod source list does not match the signed version file: the pages in the build are used.\n')
        return {}
    rows = json.loads(data.decode('utf-8')).get('sources') or {}
    sink('Mod source list: %d download page(s) changed since the build\n' % len(rows))
    return rows


def downloader():
    for folder in (getattr(sys, '_MEIPASS', ''), HERE, os.path.join(HERE, 'tools')):
        if folder and os.path.isfile(os.path.join(folder, 'kja-dl.exe')):
            return os.path.join(folder, 'kja-dl.exe')
    raise SystemExit('kja-dl.exe (the downloader) is missing next to Setup.')


def run_downloader(rows, dest, sink, label, feedback=None, control=None, *, strict=False, work=None):
    """rows: [{name, sha256, bytes, page}]. Returns (verified, missing names)."""
    os.makedirs(dest, exist_ok=True)
    work = work or os.path.join(HERE, 'kja_download_work')
    os.makedirs(work, exist_ok=True)
    listfile, report = os.path.join(work, label + '_list.json'), os.path.join(work, label + '_report.json')
    with open(listfile, 'w', encoding='utf-8') as f:
        json.dump(rows, f)
    listed = {r['name']: r for r in rows if str(r.get('page', '')).startswith('http')}
    require_report = feedback or strict
    previous_report = feedback_ui.report_identity(report) if require_report else None
    failed = {}
    if control:
        control.check()
    if feedback:
        feedback('batch', 'Downloading mod archives' if label == 'mods' else 'Downloading Kotor Academy files',
                 label == 'mods', len(listed), sum(row['bytes'] for row in listed.values()),
                 {n: row['bytes'] for n, row in listed.items()})
    proc = subprocess.Popen([downloader(), '--list', listfile, '--dest', os.path.abspath(dest), '--report', report, '--json']
                            + (['--no-browser'] if engine.is_wine() else []),   # LINUX85-P5: no WebView2 under Proton
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding='utf-8', errors='replace')
    total, done, last = len(listed), 0, 0
    confirmed = set()
    for line in feedback_ui.download_lines(proc, control) if control else proc.stdout:
        try:
            ev = json.loads(line)
        except ValueError:
            continue
        if not isinstance(ev, dict):
            continue
        kind, name = ev.get('event'), ev.get('name') or ''
        if not isinstance(name, str):
            continue
        if feedback and name in listed and kind == 'progress':
            got, size = ev.get('bytes'), ev.get('total')
            if type(got) is int and got >= 0:
                feedback('transfer', name, got, size if type(size) is int and size >= got else None)
        if kind == 'verified':
            if name in listed and name not in confirmed:
                confirmed.add(name)
                done += 1
                if feedback:
                    feedback('archive-ready', name)
            sink('%s  %s verified%s\n' % (time.strftime('%H:%M:%S'), name, ' (already here)' if ev.get('reason') == 'already present' else ''))
        elif kind == 'window-open':
            sink('%s  A download window has opened. Files that need your click wait there: sign in to Nexus Mods once (a free account '
                 'is fine), then press Slow download for each. Automatic downloads continue meanwhile.\n' % time.strftime('%H:%M:%S'))
        elif kind == 'needs-click':
            if feedback and name in listed:
                nexus = re.match(r'https?://(?:[\w-]+\.)*nexusmods\.com(?:[/?:]|$)', listed[name]['page'], re.I)
                feedback('needs-click', name, bool(nexus))
            sink('%s  added to the download window (needs your click): %s\n' % (time.strftime('%H:%M:%S'), name))
            row = next((r for r in rows if r.get('name') == name), None)
            here = os.path.join(dest, name)
            try:   # v027k: a same-named file that is not the build's (another program wrote it, or a browser download did not finish)
                if row and os.path.isfile(here) and os.path.getsize(here) != row.get('bytes'):
                    sink('%s  Note: %s in the download folder is a different file (%s bytes; the right one is %s bytes). Setup never '
                         'keeps a file that does not match, so it asks for it again. This happens when a browser download into that '
                         'folder did not finish, or another program changed the file.\n'
                         % (time.strftime('%H:%M:%S'), name, format(os.path.getsize(here), ','), format(row.get('bytes'), ',')))
            except (OSError, TypeError, ValueError):
                pass
        elif kind == 'waiting-for-clicks':
            if feedback:
                count = ev.get('missing')
                feedback('clicks', count if type(count) is int and count > 0 else None)
            sink('%s  Automatic downloads are done. Waiting for you: %s file(s) need your click in the download window. '
                 'Setup continues by itself when they are in.\n' % (time.strftime('%H:%M:%S'), ev.get('missing') or '?'))
        elif kind == 'interrupted':   # v043: kja-dl 0.1.13 browser download stopped; it resumes by itself or goes back in the queue
            sink('%s  download of %s stopped: %s\n' % (time.strftime('%H:%M:%S'), name, ev.get('reason') or ''))
        elif kind == 'note':   # v044: kja-dl 0.1.15 says what its window did (page loads, presses, pop-ups, downloads)
            reason = ev.get('reason')
            if isinstance(reason, str) and reason:
                sink('%s  download window: %s\n' % (time.strftime('%H:%M:%S'), reason[:300]))
        elif kind == 'failed':
            failed.setdefault(name, len(failed))
            sink('%s  NOT downloaded: %s (%s)\n' % (time.strftime('%H:%M:%S'), name, ev.get('reason') or ''))
        elif kind == 'progress' and time.time() - last > 20:
            last = time.time()
            got, size = ev.get('bytes') or 0, ev.get('total') or 0
            if type(got) is int and type(size) is int:
                sink('%s  downloading %s  %.0f / %.0f MB\n' % (time.strftime('%H:%M:%S'), name, got / 1048576, size / 1048576))
    proc.wait()
    try:
        if require_report and feedback_ui.report_identity(report) == previous_report:
            raise ValueError('No new report')
        with open(report, encoding='utf-8') as f:
            result = json.load(f)
        missing = [r['name'] for r in result.get('missing', [])]
        if require_report and (not isinstance(result.get('missing'), list) or any(not isinstance(n, str) for n in missing)):
            raise ValueError('Invalid downloader report')
        if require_report and proc.returncode != 0 and not missing:
            missing = ['(downloader stopped)']
    except (OSError, ValueError, TypeError, KeyError, AttributeError):
        missing = ['(no current download report)'] if require_report or proc.returncode else []
        if missing and not dotnet_desktop9():
            # v045: kja-dl runs on .NET 9 Desktop Runtime (x64). Without it, it stops before writing a report.
            sink('%s  The downloader could not start: %s\n' % (time.strftime('%H:%M:%S'), dotnet_summary()))
            raise SystemExit('Setup\'s downloader needs Microsoft .NET 9 Desktop Runtime (x64), which this PC does not have. Get '
                             '".NET Desktop Runtime 9 (x64)" from https://dotnet.microsoft.com/download/dotnet/9.0, then press '
                             'Download and install again. (A newer .NET does not replace .NET 9: they install side by side.)')
    if missing and label == 'mods' and engine.is_wine():   # LINUX85-P5
        done, missing = linux_pickup(rows, missing, dest, done, sink, feedback, control)
    if feedback and missing:
        missing = sorted(missing, key=lambda name: failed.get(name, len(failed)))
    if feedback and strict and missing and label != 'mods':
        feedback('archive-failed', missing[0])
    return done, missing


def gog_require(condition, message):
    if not condition:
        raise SystemExit('GOG version. ' + message[0].upper() + message[1:])   # kja_setup_feedback_v001.py shows texts that start like this


def gog_digest(value):
    return isinstance(value, str) and re.fullmatch(r'[0-9a-f]{64}', value)


def gog_discovery(raw, sig):
    """v047: the signed description of a release's GOG set."""
    n, e = updater.spki_numbers(base64.b64decode(RELEASE_KEY_SPKI))
    gog_require(updater.rsa_verify(raw, sig, n, e), 'the release description is not signed with the Kotor Academy release key.')
    doc = json.loads(raw)
    gog_require((doc['schema'], doc['repository']) == ('kja.setup.gog.discovery.v2', REPO) and
                re.fullmatch(r'v\d{1,9}\.\d{1,9}\.\d{1,9}', doc['version']) and
                isinstance(doc['candidate'], str) and doc['candidate'].strip() and
                len(doc['gog']) == 2 and all(map(gog_digest, doc['gog'])) and gog_digest(doc['k2_exe_sha256']),
                'the release description is not one this Setup can read. Use the newest Setup.')
    pins = doc['assets']
    gog_require(GOG_REQUIRED <= pins.keys() and any(map(GOG_PACK.fullmatch, pins)) and
                all((name in GOG_REQUIRED or GOG_PACK.fullmatch(name)) and type(pin['bytes']) is int and pin['bytes'] > 0 and
                    gog_digest(pin['sha256']) and re.fullmatch(r'(?:installer|beta|hotfix)-v\d{1,9}\.\d{1,9}\.\d{1,9}', pin['tag'])
                    for name, pin in pins.items()), 'the release description has an incomplete file set.')
    return doc


def gog_retail(folder, doc):
    gog_require(engine.sha_file(os.path.join(folder, 'swkotor2.exe')) == doc['k2_exe_sha256'],
                'your KOTOR II game program (swkotor2.exe) is not the original GOG one. In GOG Galaxy choose Manage installation, '
                'Verify / Repair. Without Galaxy, install the game again. Then press Download and install.')


def gog_tracks(dest):
    tracks = []
    for name in ('.kja-setup/manifest.json.gz', '.kja-setup-work/manifest_variant.json.gz'):
        path = usermods.inside(dest, name)
        if path.is_file():
            with gzip.open(path, 'rt', encoding='utf-8') as f:
                doc = json.load(f)
            tracks.append(doc)
    return tracks


def gog_destination(dest):
    """v047: a GOG install is continued, repaired or brought to a newer release, as a Steam one is. Only an install made from the
    Steam version is refused: its game program and patches do not fit."""
    tracks = gog_tracks(dest)
    gog_require(all((track.get('variant') or {}).get('name') == 'gog' for track in tracks) and
                (tracks or not any(usermods.inside(dest, name).exists() for name in ('game', 'k1game', '.kja-setup/installed.json'))),
                'this folder holds a Kotor Academy install made from the Steam version of KOTOR II. Choose a new install folder.')


def gog_media(media, doc):
    """The complete GOG file list and {object: pack file} from the files beside Setup. Every object is hashed again when it is placed."""
    pins = doc['assets']

    def checked(name):
        raw = usermods.inside(media, name).read_bytes()
        gog_require((len(raw), hashlib.sha256(raw).hexdigest()) == (pins[name]['bytes'], pins[name]['sha256']),
                    name + ' beside Setup is not from this release. Press Download and install.')
        return raw

    manifest = json.loads(gzip.decompress(checked(GOG_MANIFEST)))
    paths = {row[0].casefold(): row[2] for row in manifest['files']}
    gog_require(manifest['schema'] == 'kja.direct.manifest.v1' and
                (manifest['version'], manifest['candidate']) == (doc['version'], doc['candidate']) and
                [manifest['release_index'], engine.rows_digest(manifest['files'])] == list(doc['gog']) and
                (manifest.get('variant') or {}).get('name') == 'gog' and not GOG_DROP & paths.keys() and GOG_EXES <= paths.keys(),
                'the file list does not belong to this release.')
    for name in GOG_EXES:
        source = manifest['sources'][paths[name]]
        gog_require(source[:2] == ['X', doc['k2_exe_sha256']] and source[3] in manifest['exe_patches'],
                    'the file list does not fit the GOG game program.')
    index = json.loads(checked(GOG_INDEX))['objects']
    packs = set(index.values())
    gog_require(all(GOG_PACK.fullmatch(name) and name in pins for name in packs) and
                all(sha in index for sha, source in manifest['sources'].items() if source[0] == 'P'),
                'the pack index does not cover the file list.')
    for name in sorted(packs | GOG_REQUIRED):
        path = usermods.inside(media, name)
        gog_require(path.is_file() and path.stat().st_size == pins[name]['bytes'],
                    name + ' beside Setup is missing or incomplete. Press Download and install.')
    places = {name: str(usermods.inside(media, name)) for name in packs}   # once per pack, not once per object (slow under Wine)
    return manifest, {sha: places[name] for sha, name in index.items()}


def prepare_gog(action, values, dest, sink, feedback=None, control=None):
    """v047: (file list, {object: pack file}) for the GOG version. Download and install first fetches the newest release's set."""
    media, names = Path(HERE), (GOG_DISCOVERY, GOG_DISCOVERY + '.sig')
    gog_destination(dest)
    if action == 'download':
        if control:
            control.check()
        roots = [values.get(role) for role in ('k1', 'k2', 'ja', 'swtor')]
        media = usermods.install_location(media, [*roots, dest])
        usermods.install_location(Path(values['originals']), [*roots, dest])
        tag, assets = full_release(GOG_DISCOVERY)
        gog_require(names[1] in assets, 'the release has no signature for its GOG files.')
        try:
            signed = [fetch(assets[name]['browser_download_url'], binary=True) for name in names]
            doc = gog_discovery(*signed)
        except SystemExit:
            raise
        except Exception as error:   # v048 GOG: no connection, the two signed files of the last download are beside Setup
            kept = [usermods.inside(media, name) for name in names]
            if not plain_net(error) or not all(path.is_file() for path in kept):
                raise
            signed = [path.read_bytes() for path in kept]
            doc = gog_discovery(*signed)
            tag = doc['version']
            sink('No connection: Setup uses the GOG file list it saved last time (%s) and checks the files already downloaded.\n' % tag)
        gog_require(release_number(doc['version']) == release_number(tag), 'release %s describes another version.' % tag)
        gog_retail(values['k2'], doc)
        if feedback:
            feedback('target', doc['version'])
        if release_number(NEWEST[0]) > release_number(tag):
            note = ('The GOG files for %s are not out yet, so Setup installs %s. The launcher brings the next update by itself.'
                    % (NEWEST[0].rsplit('-', 1)[-1], doc['version']))
            sink(note + '\n')
            if feedback:
                feedback('release-note', note)
        rows = [{'name': name, 'bytes': pin['bytes'], 'sha256': pin['sha256'],
                 'page': 'https://github.com/%s/releases/download/%s/%s' % (REPO, pin['tag'], name)}
                for name, pin in sorted(doc['assets'].items())]
        for name in [*doc['assets'], *names, 'kja_download_work']:
            usermods.inside(media, name)
        sink('%s Kotor Academy release %s for the GOG version\n' % (time.strftime('%Y-%m-%d %H:%M:%S'), tag))
        sink('Downloading the Kotor Academy files (%d, %.1f GB)\n' % (len(rows), sum(r['bytes'] for r in rows) / 1e9))
        _, missing = run_downloader(rows, str(media), sink, 'gog', feedback, control, strict=True)
        gog_require(not missing, 'could not download: ' + ', '.join(missing[:5]) + '. Press Download and install again to continue.')
        for name, raw in zip(names, signed):
            usermods.inside(media, name).write_bytes(raw)
    else:
        paths = [usermods.inside(media, name) for name in names]
        if not all(path.is_file() for path in paths):
            kept = usermods.inside(dest, '.kja-setup/manifest.json.gz')
            if action == 'verify' and kept.is_file():
                return str(kept), {}
            raise SystemExit('The file list is missing. Choose Download and install.')
        doc = gog_discovery(*(path.read_bytes() for path in paths))
        gog_retail(values['k2'], doc)
    manifest, objects = gog_media(media, doc)
    if action == 'download':
        if values.get('no_hd_textures') and not engine.profiles.hdtex_ready(manifest['files']):
            values['no_hd_textures'] = False   # as in download_all
            sink(engine.profiles.HDTEX_OLD + '\n')
        missing = download_originals(values, sink, full_release()[1], manifest['originals'], feedback, control, strict=True)
        gog_require(not missing, 'mod archives are missing: ' + ', '.join(missing[:5]) +
                    '. Download them from their pages into the "Downloaded mod archives" folder, then press Install / Repair.')
    for name in ('manifest_variant.json.gz', 'manifest_variant.json.gz.tmp'):
        usermods.inside(dest, '.kja-setup-work/' + name)
    return engine.write_variant_manifest(manifest, dest), objects


STEAM_DISCOVERY, STEAM_LIST, STEAM_INDEX = 'KJA-STEAM-setup.json', 'KJA-STEAM-list.json.gz', 'KJA-STEAM-packs.json'   # LINUX89-P15
STEAM_PACK = re.compile(r'KJA-(?:GOG|STEAM)-pack-[0-9a-f]{8}\.zip|KJA_PACK_[A-Z][0-9]{3}\.zip')
STEAM_OTHER = {STEAM_LIST, STEAM_INDEX, 'KJA-own-archives.zip', 'KJA-tools.zip'}
STEAM_TAG = r'(?:installer|beta|hotfix)-v\d{1,9}\.\d{1,9}\.\d{1,9}'


def steam_require(condition, message):
    if not condition:
        raise SystemExit('Linux and SteamOS. ' + message[0].upper() + message[1:])   # kja_setup_feedback_v001.py shows texts that start like this


def steam_discovery(raw, sig):
    """LINUX89-P15: the signed description of a release's complete Steam set."""
    n, e = updater.spki_numbers(base64.b64decode(RELEASE_KEY_SPKI))
    steam_require(updater.rsa_verify(raw, sig, n, e), 'the release description is not signed with the Kotor Academy release key.')
    return steam_document(raw)


def steam_document(raw):
    doc = json.loads(raw)
    pins = doc['assets']
    steam_require((doc['schema'], doc['repository']) == ('kja.setup.steam.discovery.v1', REPO) and
                  re.fullmatch(r'v\d{1,9}\.\d{1,9}\.\d{1,9}', doc['version']) and len(doc['steam']) == 2 and all(map(gog_digest, doc['steam'])) and
                  STEAM_OTHER <= pins.keys() and any(map(STEAM_PACK.fullmatch, pins)) and
                  all((name in STEAM_OTHER or STEAM_PACK.fullmatch(name)) and type(pin['bytes']) is int and pin['bytes'] > 0 and
                      gog_digest(pin['sha256']) and re.fullmatch(STEAM_TAG, pin['tag']) for name, pin in pins.items()),
                  'the release description is not one this Setup can read. Use the newest Setup.')
    return doc


def steam_online():
    """LINUX89-P15: the description of the newest release that has a complete Steam set."""
    tag, assets = full_release(STEAM_DISCOVERY)
    steam_require(STEAM_DISCOVERY + '.sig' in assets, 'the release has no signature for its files.')
    raw, sig = (fetch(assets[name]['browser_download_url'], binary=True) for name in (STEAM_DISCOVERY, STEAM_DISCOVERY + '.sig'))
    doc = steam_discovery(raw, sig)
    steam_require(release_number(doc['version']) == release_number(tag), 'release %s describes another version.' % tag)
    for name, data in ((STEAM_DISCOVERY, raw), (STEAM_DISCOVERY + '.sig', sig)):
        Path(HERE, name).write_bytes(data)
    return doc


def steam_beside():
    """LINUX89-P15: the description a download left beside Setup, or None."""
    paths = [Path(HERE, name) for name in (STEAM_DISCOVERY, STEAM_DISCOVERY + '.sig')]
    return steam_discovery(*(path.read_bytes() for path in paths)) if all(path.is_file() for path in paths) else None


def steam_media(doc):
    """LINUX89-P15: the complete file list and {object: pack file} from the files beside Setup. Every object is hashed again when it is placed."""
    pins = doc['assets']

    def checked(name):
        path = Path(HERE, name)
        raw = path.read_bytes() if path.is_file() else b''
        steam_require((len(raw), hashlib.sha256(raw).hexdigest()) == (pins[name]['bytes'], pins[name]['sha256']),
                      name + ' beside Setup is missing or not from this release. Press Download and install.')
        return raw

    manifest = json.loads(gzip.decompress(checked(STEAM_LIST)))
    steam_require(manifest['schema'] == 'kja.direct.manifest.v1' and manifest['version'] == doc['version'] and not manifest.get('variant') and
                  [manifest['release_index'], engine.rows_digest(manifest['files'])] == list(doc['steam']), 'the file list does not belong to this release.')
    index = json.loads(checked(STEAM_INDEX))['objects']
    packs = set(index.values())
    steam_require(all(STEAM_PACK.fullmatch(name) and name in pins for name in packs) and
                  all(source[0] != 'P' or sha in index for sha, source in manifest['sources'].items()), 'the pack index does not cover the file list.')
    for name in sorted(packs | STEAM_OTHER):
        path = Path(HERE, name)
        steam_require(path.is_file() and path.stat().st_size == pins[name]['bytes'], name + ' beside Setup is missing or incomplete. Press Download and install.')
    places = {name: os.path.join(HERE, name) for name in packs}
    return manifest, {sha: places[name] for sha, name in index.items()}


def prepare_steam(action, values, dest, sink, feedback=None, control=None):
    """LINUX89-P15 (Linux and SteamOS only): (file list, {object: pack file}) of the complete newest release for the Steam version, as prepare_gog does."""
    if action == 'download':
        if control:
            control.check()
        try:
            doc = steam_online()
        except SystemExit:
            raise
        except Exception as error:   # no connection: what the last download left beside Setup
            doc = steam_beside() if plain_net(error) else None
            if not doc:
                raise
            sink('No connection: Setup uses the file list it saved last time (%s) and checks the files already downloaded.\n' % doc['version'])
        if feedback:
            feedback('target', doc['version'])
        rows = [{'name': name, 'bytes': pin['bytes'], 'sha256': pin['sha256'], 'page': 'https://github.com/%s/releases/download/%s/%s' % (REPO, pin['tag'], name)}
                for name, pin in sorted(doc['assets'].items())]
        sink('%s Kotor Academy release %s, complete files for Linux and SteamOS\n' % (time.strftime('%Y-%m-%d %H:%M:%S'), doc['version']))
        sink('Downloading the Kotor Academy files (%d, %.1f GB)\n' % (len(rows), sum(r['bytes'] for r in rows) / 1e9))
        _, missing = run_downloader(rows, HERE, sink, 'steam', feedback, control, strict=True)
        steam_require(not missing, 'could not download ' + ', '.join(missing[:5]) + '. Press Download and install again to continue.')
    else:
        doc = steam_beside()
        kept = usermods.inside(dest, '.kja-setup/manifest.json.gz')
        if not doc and action == 'verify' and kept.is_file():
            return str(kept), {}
        steam_require(doc, 'the file list is missing. Choose Download and install.')
    manifest, objects = steam_media(doc)
    if action == 'download':
        if values.get('no_hd_textures') and not engine.profiles.hdtex_ready(manifest['files']):
            values['no_hd_textures'] = False   # as in download_all
            sink(engine.profiles.HDTEX_OLD + '\n')
        missing = download_originals(values, sink, full_release()[1], manifest['originals'], feedback, control, strict=True)
        steam_require(not missing, 'mod archives are missing, ' + ', '.join(missing[:5]) + '. Download them from their pages into the folder for downloaded mod archives, '
                      'then press Install / Repair.')
    return os.path.join(HERE, STEAM_LIST), objects


def download_all(values, sink, feedback=None, control=None):
    """Our release files beside Setup, then every mod archive into the chosen folder."""
    tag, assets = full_release()
    if control:
        control.check()
    if feedback:
        version = feedback_ui.VERSION.search(tag)
        feedback('target', version[0] if version else '')
    sink('%s Kotor Academy release %s\n' % (time.strftime('%Y-%m-%d %H:%M:%S'), tag))
    sums_name = [n for n in assets if n.startswith('SHA256SUMS_')]
    if not sums_name:
        raise SystemExit('The release has no checksum list.')
    sums = {}
    try:   # v048: the checksum list it saw last time when GitHub can't be reached
        sums_text = fetch(assets[sums_name[0]]['browser_download_url'], binary=True).decode('utf-8', 'replace')
        _save_release_cache('sums:' + tag, sums_text)
    except SystemExit:
        raise
    except Exception as error:
        sums_text = _release_cache().get('sums:' + tag)
        if not plain_net(error):
            raise
        if not isinstance(sums_text, str):
            raise SystemExit(plain_net(error))
        sink('No connection: Setup uses the checksum list it saved for %s and checks the files already downloaded.\n' % tag)
    for line in sums_text.splitlines():
        part = line.split('  ', 1)
        if len(part) == 2:
            sums[part[1].strip()] = part[0].strip()
    ours = [{'name': n, 'sha256': sums[n], 'bytes': a['size'], 'page': a['browser_download_url']}
            for n, a in sorted(assets.items()) if OURS.fullmatch(n) and n in sums and not n.startswith('SHA256SUMS_')]
    sink('Downloading the Kotor Academy files (%d, %.1f GB)\n' % (len(ours), sum(r['bytes'] for r in ours) / 1e9))
    download_options = {'feedback': feedback, 'control': control} if feedback else {}
    _, missing = run_downloader(ours, HERE, sink, 'kja', **download_options)
    if missing:
        if feedback:
            feedback('archive-failed', missing[0])
        raise SystemExit('Could not download: ' + ', '.join(missing[:5]) + '. Press Download and install again to continue.')
    LIST_VERSIONS.clear()
    selected = manifest_path()
    if not selected or release_number(list_version(selected)) < release_number(tag):
        raise SystemExit('The new file list is missing. Check your download and try again.')
    import gzip
    with gzip.open(selected) as f:
        doc = json.load(f)
    if values.get('no_hd_textures') and not engine.profiles.hdtex_ready(doc['files']):
        values['no_hd_textures'] = False   # v045: the install keeps them too (kja_profile_v003.configure)
        sink(engine.profiles.HDTEX_OLD + '\n')
    return download_originals(values, sink, assets, doc['originals'], feedback, control)


def archive_memory():
    return os.path.join(os.path.dirname(memory_file()), 'setup_archives.json')


def earlier_archives(rows, folder, sink):
    """v044 (Dec 20 2026, a player restarted Setup and was asked again for files he had already downloaded): the
    "Downloaded mod archives" folder is beside Setup, so a Setup started from another place starts with an empty one. Archives
    an earlier run left in a remembered folder, a KJA_Setup folder or a Downloads / Desktop / Documents "originals" folder are
    linked (same drive) or copied into this one when name, size and SHA-256 match. Nothing is moved or deleted."""
    try:
        with open(archive_memory(), encoding='utf-8') as f:
            places = [p for p in json.load(f).get('folders', []) if isinstance(p, str)]
    except (OSError, ValueError, AttributeError):
        places = []
    home = wine_home() or os.path.expanduser('~')   # LINUX85-P5: the Linux home folder, not the one inside the prefix
    places += [letter + r':\KJA_Setup\originals' for letter in 'CDEFGHIJKLMNOPQRSTUVWXYZ']
    places += [os.path.join(home, n, 'originals') for n in ('Downloads', 'Desktop', 'Documents')]
    here = os.path.normcase(os.path.abspath(folder))
    seen, found = {here}, 0
    for place in places:
        key = os.path.normcase(os.path.abspath(place))
        try:
            if key in seen or not os.path.isdir(place):
                continue
        except OSError:
            continue
        seen.add(key)
        for row in rows:
            name, size = row['name'], row['bytes']
            target, source = os.path.join(folder, name), os.path.join(place, name)
            try:
                if os.path.isfile(target) and os.path.getsize(target) == size:
                    continue
                if not os.path.isfile(source) or os.path.getsize(source) != size:
                    continue
                digest = hashlib.sha256()
                with open(source, 'rb') as f:
                    for block in iter(lambda: f.read(1 << 20), b''):
                        digest.update(block)
                if digest.hexdigest() != row['sha256']:
                    continue
                os.makedirs(folder, exist_ok=True)
                if os.path.exists(target):
                    continue
                try:
                    os.link(source, target)
                except OSError:
                    if shutil.disk_usage(folder).free < size + (2 << 30):
                        sink('%s  %s is in %s from an earlier run, but this drive has no room to copy it\n'
                             % (time.strftime('%H:%M:%S'), name, place))
                        continue
                    shutil.copyfile(source, target + '.part')
                    os.replace(target + '.part', target)
                found += 1
                sink('%s  found %s from an earlier run in %s\n' % (time.strftime('%H:%M:%S'), name, place))
            except OSError as error:
                sink('%s  could not use %s from %s (%s)\n' % (time.strftime('%H:%M:%S'), name, place, type(error).__name__))
    try:   # this folder is remembered for the next run
        old = places[:max(0, len(places) - 27)]
        keep = [os.path.abspath(folder)] + [p for p in old if os.path.normcase(os.path.abspath(p)) != here][:4]
        os.makedirs(os.path.dirname(archive_memory()), exist_ok=True)
        with open(archive_memory(), 'w', encoding='utf-8') as f:
            json.dump({'folders': keep}, f)
    except OSError:
        pass
    if found:
        sink('Reused %d archive(s) an earlier run had downloaded.\n' % found)
    return found


def download_originals(values, sink, assets, catalog, feedback=None, control=None, *, strict=False):
    download_options = {'feedback': feedback, 'control': control} if feedback else {}
    if strict:
        download_options.update(strict=True, control=control)
    optional = {catalog[k]['name'] for k in engine.OPTIONAL_ORIGINALS if k in catalog}
    mods = [{'name': v['name'], 'sha256': k, 'bytes': v['bytes'], 'page': v.get('page') or ''} for k, v in sorted(catalog.items())
            if not (values.get('no_hd_movies') and k in engine.OPTIONAL_ORIGINALS)
            and not (values.get('no_hd_textures') and k in engine.profiles.HDTEX)]   # v045: Lite leaves out the HD texture packs
    changed = mod_sources(assets, sink)
    for row in mods:
        if (changed.get(row['sha256']) or {}).get('page'):
            row['page'] = changed[row['sha256']]['page']
    if values.get('no_hd_textures'):
        sink('HD textures not ticked: %d HD texture archive(s) are not downloaded; the original textures are used.\n'
             % sum(1 for k in catalog if k in engine.profiles.HDTEX))
    if values.get('no_hd_movies'):
        sink('Upscaled cutscenes not ticked: %s is not downloaded; the game\'s original cutscenes are used.\n' % ', '.join(sorted(optional)))
    sink('Downloading the mod archives from their authors\' pages (%d)\n' % sum(1 for r in mods if r['page'].startswith('http')))
    earlier_archives(mods, values['originals'], sink)   # v044
    _, missing = run_downloader(mods, values['originals'], sink, 'mods', **download_options)
    late = [n for n in missing if n in optional]
    if late:
        if feedback:
            feedback('cutscenes-unavailable')
        sink('The upscaled cutscenes (%s) did not download. Setup installs with the game\'s original cutscenes. To add the upscaled '
             'ones later, put that file in the "Downloaded mod archives" folder and press Install / Repair.\n' % ', '.join(late))
    required = [n for n in missing if n not in optional]
    if feedback and required:
        feedback('archive-failed', required[0])
    return required


def check_dest(dest):
    if not re.fullmatch(r'[A-Za-z]:[\\/][A-Za-z0-9_\-\\/.]{1,38}', dest or ''):
        return 'Choose a short install folder with only letters, digits, - and _ (no spaces), for example D:\\KotorAcademy'
    return None


def release_number(version):
    """v027m: 'v0.2.12' -> (0, 2, 12)."""
    return tuple(int(n) for n in re.findall(r'\d+', str(version or '')))


KEPT_LIST = {}   # v027n: set when Install / Repair uses the install's own list (release it records)


def launcher_record(dest, field='release_index_sha256'):
    """v027o: the release index the launcher's own record names (game/.kja/current.json -> its receipt), or ''."""
    try:
        base = os.path.join(dest or '', 'game', '.kja')
        with open(os.path.join(base, 'current.json'), encoding='utf-8') as f:
            receipt = json.load(f).get('receipt') or ''
        if not receipt or '..' in receipt or os.path.isabs(receipt):
            return ''
        with open(os.path.join(base, receipt), encoding='utf-8') as f:
            return json.load(f).get(field) or ''
    except (OSError, ValueError, AttributeError):
        return ''


def update_list(dest, launcher, have):
    """v029c: (path, version) of the file list of a launcher update that stopped after Enroll and before Setup's own record:
    .kja-setup-work/update_*/manifest.json.gz whose release_index is the launcher's record and whose parent is Setup's record.
    ('', '') when there is none."""
    if not launcher or not have or launcher == have:
        return '', ''
    found = ('', '')
    for path in sorted(glob.glob(os.path.join(dest or '', '.kja-setup-work', 'update_*', 'manifest.json.gz'))):
        try:
            with gzip.open(path, 'rt', encoding='utf-8') as f:
                m = json.load(f)
        except (OSError, ValueError, EOFError):
            continue
        if isinstance(m, dict) and m.get('release_index') == launcher and m.get('parent') == have:
            found = (path, str(m.get('version') or ''))
    return found


def records_stop(dest, manifest):
    """v027p: the launcher's record names a release that is neither Setup's own list nor the one installed.json records.
    Setup cannot tell which files are right, so it does not guess: it changes nothing and says so."""
    try:
        with open(os.path.join(dest or '', '.kja-setup', 'installed.json'), encoding='utf-8') as f:
            record = json.load(f)
        with gzip.open(manifest, 'rt', encoding='utf-8') as f:
            own = json.load(f).get('release_index') or ''
    except (OSError, ValueError, AttributeError, EOFError, TypeError):
        return ''
    launcher, have = launcher_record(dest), record.get('index_sha256') or ''
    if not launcher or not have or launcher == have or launcher == own:
        return ''
    if update_list(dest, launcher, have)[0]:   # v029c: a launcher update stopped during its launch check
        return ''
    return ('This install\'s two records name different releases: the launcher records %s (%s), Setup\'s own record says %s (%s), '
            'and neither is this Setup\'s %s file list. Setup cannot tell which files are right, so it changed nothing. Open a '
            'ticket on our Discord and send KJA_SETUP_LOG.txt and .kja-setup\\installed.json from your install folder.'
            % (launcher_record(dest, 'public_version') or 'a release', launcher[:12], record.get('version') or '?', have[:12],
               (json.load(gzip.open(manifest, 'rt', encoding='utf-8')).get('version') or 'own')))


def install_manifest(dest, manifest, *, preview=False):
    """v027m (Dec 5 2026): an install the launcher has updated keeps the updated file list in .kja-setup (manifest.json.gz; the
    release it is at is in installed.json). Install / Repair and Finish repair with that list, never with an older list next to
    Setup: the older list would put back older files (launcher, tables, scripts) and record the older release."""
    state = os.path.join(dest or '', '.kja-setup')
    kept = os.path.join(state, 'manifest.json.gz')
    try:
        with open(os.path.join(state, 'installed.json'), encoding='utf-8') as f:
            record = json.load(f)
        have, have_index = record.get('version') or '', record.get('index_sha256') or ''
        if not manifest or not have or not os.path.isfile(kept) or os.path.abspath(kept) == os.path.abspath(manifest):
            return manifest
        with gzip.open(manifest, 'rt', encoding='utf-8') as f:
            own = json.load(f)
        ours, own_index = own.get('version') or '', own.get('release_index') or ''
    except (OSError, ValueError, AttributeError, EOFError):
        return manifest
    launcher = launcher_record(dest)
    if launcher and own_index and launcher == own_index and launcher != have_index:
        if preview:
            return manifest
        # v027o: a finish step stopped after Enroll and before Setup's own record: the files are the release the launcher records
        print('This install\'s two records disagree: the launcher records %s, Setup\'s own record still says %s, because an earlier '
              'Setup run stopped before it finished. The launcher\'s record is written after the files are placed, so Setup uses '
              'its %s file list and records %s in both places. The launcher can then install its updates again.'
              % (ours or 'this release', have, ours or 'own', ours or 'this release'))
        return manifest
    update, version = update_list(dest, launcher, have_index)
    if update:
        if preview:
            return update
        # v029c: a launcher update placed its files and enrolled, then stopped before Setup's own record
        print('This install\'s two records disagree: the launcher records %s, Setup\'s own record still says %s, because a launcher '
              'update was closed during its launch check. That update\'s own file list is still in the install, so Setup uses it '
              'and records %s in both places. The launcher can then install its next update.' % (version, have, version))
        KEPT_LIST['version'] = version
        return update
    if release_number(have) > release_number(ours):
        if preview:
            return kept
        print('This install was updated to %s. Setup repairs it with its own %s file list (in .kja-setup), not the %s list next '
              'to Setup, so no older files are put back. Setup can put back every file that comes from your games, your mod '
              'downloads or Setup\'s own downloads; if a file that only a Kotor Academy update brought is missing, Setup names it '
              'and places nothing older in its place.' % (have, have, ours or 'older'))
        KEPT_LIST['version'] = have
        return kept
    return manifest


def options(action, values, deep=False, gog=None):
    manifest = install_manifest(values['dest'], gog[0] if gog else values.get('manifest') or manifest_path())
    packs = [] if gog else [pack_folder()]
    return argparse.Namespace(action=action, manifest=manifest,
                              dest=values['dest'],
                              packs=packs, originals=original_folders(values['originals']),
                              k2=values['k2'], k1=values['k1'], ja=values['ja'], swtor=values['swtor'], retail=[],
                              tools=tools_folder(), report=None, deep=deep, ignore_space=False,
                              version=None, no_finish=False, no_shortcut=False, no_hd_movies=bool(values.get('no_hd_movies')),
                              profile=values.get('profile') if action == 'install' else None,
                              off=values.get('off') if action == 'install' else None,
                              gog_objects=gog[1] if gog else None)


class Writer:
    def __init__(self, sink, log=None, feedback=None):
        self.sink, self.log = sink, log
        self.feedback, self.line = feedback, ''

    def write(self, text):
        if text:
            self.sink(text)
            if self.feedback:
                self.line = (self.line + text)[-16384:]
                if '\n' in self.line:
                    *lines, self.line = self.line.split('\n')
                    for line in lines:
                        if re.match(r'^\d{2}:\d{2}:\d{2} ', line):
                            self.feedback('engine', line)
            if self.log:
                try:
                    self.log.write(text)
                    self.log.flush()
                except OSError:
                    pass
        return len(text)

    def flush(self):
        pass


def _mods_install_root():
    configured = os.environ.get('KJA_INSTALL_ROOT')
    if configured:
        return Path(configured)
    here = Path(HERE)
    for candidate in (Path.cwd(), here, here.parent):
        if (candidate / usermods.RECEIPT).is_file():
            return candidate
    remembered = last_install()
    return Path(remembered) if remembered else Path.cwd()


def _mods_console_stream(handle_id):
    # Windowed PyInstaller builds can set sys.std* to None even with inherited pipes.
    if os.name == 'nt':
        import ctypes
        import msvcrt
        from ctypes import wintypes
        api = ctypes.WinDLL('kernel32', use_last_error=True)
        api.GetStdHandle.argtypes = (wintypes.DWORD,)
        api.GetStdHandle.restype = wintypes.HANDLE
        handle = api.GetStdHandle(handle_id & 0xffffffff)
        if handle not in (None, ctypes.c_void_p(-1).value):
            fd = msvcrt.open_osfhandle(handle, os.O_WRONLY | os.O_BINARY)
            return os.fdopen(fd, 'w', encoding='utf-8', errors='replace', closefd=True)
    return open(os.devnull, 'w', encoding='utf-8')


def dispatch_mods(argv):
    if sys.stdout is None:
        sys.stdout = _mods_console_stream(-11)
    if sys.stderr is None:
        sys.stderr = _mods_console_stream(-12)
    if argv[:1] == ['community-v1']:
        return community.dispatch(argv[1:], _mods_install_root(), run_downloader)
    return usermods.cli(argv, default_root=_mods_install_root())


SETUP_LEFTOVER = re.compile(r'\.kjatmp$|\.old-\d{14}$', re.I)   # v027k: a stopped run's temp file / the in-use fallback's old copy
_foreign = usermods.Manager.foreign


def _foreign_without_setup_leftovers(self, extra_names=()):
    return [row for row in _foreign(self, extra_names) if not SETUP_LEFTOVER.search(row['path'])]


usermods.Manager.foreign = _foreign_without_setup_leftovers


def _quarantine_setup_files(manager, work, extra_names=()):
    result = manager.quarantine(work, extra_names=extra_names)
    messages = ['Player files scan: %d foreign file(s).' % len(result['files'])]
    if result['files']:
        messages.append('Moved to ' + result['aside'])
        messages.extend('  ' + row['path'] for row in result['files'])
    for message in messages:
        print(message)
    if not isinstance(sys.stdout, Writer):
        with manager.path('KJA_SETUP_LOG.txt').open('a', encoding='utf-8') as setup_log:
            setup_log.write(chr(10).join(messages) + chr(10))


def _take_out_withdrawn(setup, manager, target):
    """v048 (Dec 23 2026): what the installed release placed and the new one no longer has leaves the install, as in the launcher's
    update. A full install over an older release only did that in the game folders, much later. An old map package next to the new one made the
    start check keep JKA mode off in that area (kja_foundry, v0.2.84 -> v0.2.86). Files somebody changed since stay, and so do the
    player's own. Nothing is deleted before the new release is complete."""
    folder = os.path.join(setup.work, 'withdrawn')
    own = {name.casefold() for name in setup.m.get('soft', [])}
    count = 0
    for key, (name, length, checksum) in manager.release.files.items():
        if key in target.files or key in own:
            continue
        try:
            source = manager.path(name)
            if not source.is_file() or source.stat().st_size != length or engine.sha_file(str(source)) != checksum:
                continue
            kept = engine.lp(os.path.join(folder, name))
            os.makedirs(os.path.dirname(kept), exist_ok=True)
            os.replace(engine.lp(str(source)), kept)
            count += 1
        except (usermods.Blocked, OSError):   # on another drive through a folder link, or in use: it stays, as before
            continue
    if count:
        print('Files of the installed release that the new one no longer has: %d taken out.' % count)
    return folder


def _plan_error(plan):
    if plan['blocked']:
        raise usermods.Blocked(' '.join(row['reason'] for row in plan['blocked']))


class SetupWithPlayerMods(engine.Setup):
    def run(self):
        if self.args.action not in ('install', 'finish'):
            return super().run()
        languages.require(self.dest, self.args.k1, self.args.k2)
        # The existing Setup preflight protects the player's retail source folders.
        self.preflight()
        dest = usermods.install_location(Path(self.dest),
                                         (self.args.k1, self.args.k2, self.jka_root(), self.swtor_root()))
        if not str(dest).isascii() and not (dest / usermods.RECEIPT).is_file():
            raise usermods.Blocked('Choose an install folder whose path uses plain English letters, numbers and signs.')
        dest.mkdir(parents=True, exist_ok=True)
        manager = usermods.Manager(dest)
        target = usermods.Release.from_manifest(Path(self.args.manifest))
        initial = None if (dest / usermods.RECEIPT).is_file() else target
        with manager.locked(initial_release=initial):
            manager.require_private_idle()
            manager.stopped()
            manager.update_idle()
            manager.require_texture_trial_restored()
            previous_index = manager.release.index_sha256
            if initial is not None:
                k1choose.seed(manager)
            document = k1recipes.requests(manager)
            requested = set(document['choices'])
            owned = k1recipes.owned_ids(manager)
            guard_ids = owned | (requested if k1recipes.binding(target) == k1recipes.RELEASE else set())
            k1recipes.guard_live(manager, guard_ids)
            pending = manager.state(k1recipes.PENDING)
            if requested or owned:
                k1recipes.v1.write_json(pending, {'release': list(k1recipes.binding(target))})
            applied = bool(manager.ledger['paths'])
            if applied:
                with manager.workspace() as work:
                    _plan_error(manager.build(work, apply=True, unapply=True))
                print('Player mods suspended for Setup.')
            with manager.workspace() as work:
                _quarantine_setup_files(manager, work, target.files)
            withdrawn = _take_out_withdrawn(self, manager, target) if initial is None and self.args.action == 'install' else ''
            code = super().run()
            if withdrawn and code == 0:
                shutil.rmtree(engine.lp(withdrawn), ignore_errors=True)
            if code not in (0, 3) or getattr(self.args, 'no_finish', False):
                if applied or requested:
                    print('Player mods are suspended. Finish Repair before reapplying them.')
                return code
            if (dest / usermods.RECEIPT).is_file():
                manager.release = usermods.Release.load(dest)
                manager.initial_release = False
                # Files from a release which Setup replaced can now be classified against the new receipt.
                if code == 0 and k1recipes.binding(manager.release) != k1recipes.binding(target):
                    raise usermods.Blocked('Setup finished against a different release receipt. Run Repair.')
                if manager.release.index_sha256 != previous_index or initial is not None:
                    k1recipes.guard_live(manager, guard_ids)
                    with manager.workspace() as work:
                        _quarantine_setup_files(manager, work)
                if code != 0 and (requested or owned):
                    print('KOTOR I choices are suspended until Setup passes its launch check.')
                    return code
                if code == 0:
                    pending.unlink(missing_ok=True)
                if requested and not manager.release.launcher_aware:
                    print('KOTOR I choices saved. Open the launcher once, then use Player Mods to check and apply them.')
                    return code
                if applied or requested:
                    if getattr(self.args, 'setup_feedback', None):
                        self.args.setup_feedback('mods')
                    with manager.workspace() as work:
                        plan = manager.build(work, apply=True)
                    if plan['blocked']:
                        reasons = ' '.join(row['reason'] for row in plan['blocked'])
                        print('Repair completed. Player mods remain suspended. ' + reasons)
                        return 9
                    print('Player mods applied.')
            elif requested:
                raise usermods.Blocked('Setup did not record the verified release. Finish Repair before applying KOTOR I choices.')
            return code


def _legacy_setup_cli():
    original = engine.Setup
    engine.Setup = SetupWithPlayerMods
    try:
        def guard(args):
            if args.action != 'plan':
                message = languages.problem(args.dest, args.k1, args.k2)
                if message:
                    raise SystemExit(return_language_error(message))
            if destination_is_gog(args.dest) or k2_store(args.k2) in ('gog', 'mixed'):
                raise SystemExit('Use the Kotor Academy Setup window for the GOG version.')
        return engine.main(guard)
    except usermods.Blocked as error:
        print(str(error), file=sys.stderr)
        return 9
    finally:
        engine.Setup = original


def _upgrade_with_player_mods(argv, allow_unsigned=False, feedback=None):
    game = Path(updater.arguments(argv).game).absolute()
    languages.require(game.parent, update=True)
    if game.name.casefold() != 'game':
        raise usermods.Blocked('Choose the game folder inside your KJA portable install.')
    manager = usermods.Manager(game.parent)
    with manager.locked():
        manager.require_private_idle()
        manager.stopped()
        manager.update_idle()
        # Setup 45 (Dec 21 2026, a player ticket): the launcher-start update suspends player mods, updates and reapplies them,
        # as Install / Repair does. Only applied KOTOR I recipe choices still refuse: their release binding needs Install / Repair.
        applied = bool(manager.ledger['paths'])
        if applied and (k1recipes.requests(manager)['choices'] or k1recipes.owned_ids(manager)):
            raise usermods.Blocked('Player mods are applied with KOTOR I choices. Unapply all mods before updating '
                                   'Kotor Academy, or run Kotor Academy Setup and choose Install / Repair.')
        previous_index = manager.release.index_sha256
        if applied:
            with manager.workspace() as work:
                _plan_error(manager.build(work, apply=True, unapply=True))
            print('Player mods suspended for the update.')

        def reapply(after):
            if (manager.root / usermods.RECEIPT).is_file():
                manager.release = usermods.Release.load(manager.root)
                manager.initial_release = False
            if after != 'update' and manager.release.index_sha256 != previous_index:
                print('Player mods stay off: the update stopped part way. Finish the update, then open Mods and preview again.')
                return
            with manager.workspace() as work:
                plan = manager.build(work, apply=True)
            if plan['blocked']:
                print('Player mods stay off: ' + ' '.join(row['reason'] for row in plan['blocked']) +
                      ' Open Mods and preview again.')
            else:
                print('Player mods applied.')

        try:
            if feedback:
                code = updater.upgrade(argv, allow_unsigned=allow_unsigned, feedback=feedback)
            else:
                code = updater.upgrade(argv, allow_unsigned=allow_unsigned)
        except BaseException:
            if applied:
                try:
                    reapply('error')
                except Exception as error:   # keep the update's own error; the mods stay suspended
                    print('Player mods stay off: ' + str(error))
            raise
        if applied:
            reapply('update' if code == 0 else 'failed')
        if code == 0 and not allow_unsigned and '--tester' not in argv:
            community.mark_update(manager.root)
        return code


def open_player_mods(root, dest):
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk

    if not dest:
        messagebox.showerror('Mods', 'Choose the Kotor Academy install folder first.', parent=root)
        return
    # v027j (Dec 5 2026, director: "i get a win error when i press mods on the new installer"): Mods manages an INSTALLED Kotor
    # Academy. A folder without one (the default install folder before installing) raised a raw "[WinError 2]"; now say so and let
    # the player pick the folder Kotor Academy is installed in.
    if not (Path(dest) / usermods.RECEIPT).is_file():
        if not messagebox.askyesno('Mods', 'There is no Kotor Academy install in:\n%s\n\nMods changes the mods of an installed Kotor Academy. '
                                   'Choose the folder Kotor Academy is installed in?' % dest, parent=root):
            return
        picked = filedialog.askdirectory(parent=root, title='Choose the folder Kotor Academy is installed in')
        if not picked:
            return
        if not (Path(picked) / usermods.RECEIPT).is_file():
            messagebox.showinfo('Mods', 'There is no Kotor Academy install in:\n%s\n\nInstall Kotor Academy first (Download and install), '
                                'then open Mods.' % picked, parent=root)
            return
        dest = picked
    try:
        manager = usermods.Manager(Path(dest))
    except Exception as error:
        messagebox.showerror('Mods', 'The Mods window could not open the install in %s:\n%s' % (dest, error), parent=root)
        return
    box = tk.Toplevel(root)
    box.title('Kotor Academy Mods')
    box.transient(root)
    box.geometry('800x540')
    box.minsize(680, 450)
    dark_title(box)
    frame = ttk.Frame(box, padding=12)
    frame.pack(fill='both', expand=True)
    notebook = ttk.Notebook(frame)
    notebook.pack(fill='both', expand=True)
    player = ttk.Frame(notebook)
    notebook.add(player, text='Player mods')
    top = ttk.Frame(player)
    top.pack(fill='x', pady=(0, 8))
    campaign = tk.StringVar(value='KOTOR II')
    ttk.Label(top, text='Add to').pack(side='left')
    campaign_control = ttk.Combobox(top, textvariable=campaign, state='readonly',
                                    values=('KOTOR II', 'KOTOR I'), width=12)
    campaign_control.pack(side='left', padx=6)
    tree_box = ttk.Frame(player)
    tree_box.pack(fill='both', expand=True)
    tree = ttk.Treeview(tree_box, columns=('campaign', 'type', 'enabled', 'bytes'), selectmode='browse', height=8)
    for key, text, width in (('#0', 'Mod', 260), ('campaign', 'Campaign', 65), ('type', 'Type', 95),
                             ('enabled', 'Enabled', 70), ('bytes', 'Archive', 95)):
        tree.heading(key, text=text)
        tree.column(key, width=width, stretch=key == '#0')
    scroll = ttk.Scrollbar(tree_box, orient='vertical', command=tree.yview)
    scroll.pack(side='right', fill='y')
    tree.configure(yscrollcommand=scroll.set)
    tree.pack(side='left', fill='both', expand=True)

    controls = ttk.Frame(player)
    controls.pack(fill='x', pady=8)
    builtins = ttk.Frame(notebook)
    notebook.add(builtins, text='Built-in mods')
    listing_status = tk.StringVar()
    ttk.Label(builtins, textvariable=listing_status, wraplength=730).pack(anchor='w', padx=4)
    builtin_table = ttk.Frame(builtins)
    builtin_table.pack(fill='both', expand=True)
    builtin_tree = ttk.Treeview(builtin_table, columns=('state', 'verdict', 'reason'),
                                selectmode='browse', height=8)
    for key, label, width in (('#0', 'Archive', 260), ('state', 'Enabled', 66),
                              ('verdict', 'Verdict', 90), ('reason', 'Reason', 340)):
        builtin_tree.heading(key, text=label)
        builtin_tree.column(key, width=width, stretch=key in ('#0', 'reason'))
    builtin_tree.tag_configure('held', foreground='#747474')
    builtin_scroll = ttk.Scrollbar(builtin_table, orient='vertical', command=builtin_tree.yview)
    builtin_tree.configure(yscrollcommand=builtin_scroll.set)
    builtin_scroll.pack(side='right', fill='y')
    builtin_tree.pack(side='left', fill='both', expand=True)
    builtin_enabled = tk.BooleanVar()
    builtin_reason = tk.StringVar()

    def selected_builtin():
        selection = builtin_tree.selection()
        return state['builtins'].get(selection[0]) if selection else None

    def choose_builtin(event=None):
        row = selected_builtin()
        builtin_enabled.set(bool(row and row['enabled']))
        builtin_check.configure(state='normal' if row and row['verdict'] == 'TOGGLEABLE'
                                and not state['busy'] else 'disabled')
        if row:
            suffix = '   ·   Release files freed on disable  ' + count(row['bytes_freed'])
            builtin_reason.set(row['reason'] + (suffix if row['verdict'] == 'TOGGLEABLE' else ''))
        else:
            builtin_reason.set('')

    def set_builtin_enabled():
        if row := selected_builtin():
            if not state['busy'] and row['verdict'] == 'TOGGLEABLE':
                run('builtin-enable' if builtin_enabled.get() else 'builtin-disable', row['id'])

    def toggle_builtin_cell(event):
        if builtin_tree.identify_column(event.x) == '#1':
            row = state['builtins'].get(builtin_tree.identify_row(event.y))
            if row and row['verdict'] == 'TOGGLEABLE' and not state['busy']:
                builtin_tree.selection_set(row['id'])
                builtin_enabled.set(not row['enabled'])
                set_builtin_enabled()
                return 'break'
        return None

    def render_builtins(listing):
        previous = builtin_tree.selection()
        yview = builtin_tree.yview()[0]
        state['builtins'] = {row['id']: row for row in listing['mods']}
        builtin_tree.delete(*builtin_tree.get_children())
        for row in listing['mods']:
            toggleable = row['verdict'] == 'TOGGLEABLE'
            value = ('☑' if row['enabled'] else '☐') if toggleable else 'Yes'
            builtin_tree.insert('', 'end', iid=row['id'], text=row['name'],
                                values=(value, row['verdict'], row['reason']),
                                tags=() if toggleable else ('held',))
        if previous and builtin_tree.exists(previous[0]):
            builtin_tree.selection_set(previous[0])
            builtin_tree.yview_moveto(yview)
        unavailable = listing.get('unavailable_disabled', [])
        listing_status.set(listing.get('reason', '') or
                           ('Use Apply to commit changes.' if listing['mods'] else ''))
        if unavailable:
            listing_status.set(listing_status.get() + ' Clear saved selections for unavailable archives '
                               'with mods builtin-enable <archive SHA>.')
        choose_builtin()

    builtin_check = ttk.Checkbutton(builtins, text='Enabled', variable=builtin_enabled,
                                    command=set_builtin_enabled, state='disabled')
    builtin_check.pack(side='left', anchor='n', padx=4, pady=4)
    ttk.Label(builtins, textvariable=builtin_reason, wraplength=620).pack(
        side='left', anchor='n', padx=4, pady=4)
    builtin_tree.bind('<<TreeviewSelect>>', choose_builtin)
    builtin_tree.bind('<Button-1>', toggle_builtin_cell)
    footer = ttk.Frame(frame)
    footer.pack(fill='x', pady=(8, 0))
    enabled = tk.BooleanVar()
    chosen_option = tk.StringVar()
    sizes = tk.StringVar()
    status = tk.StringVar()
    ttk.Label(frame, textvariable=sizes).pack(fill='x')
    details = tk.Text(frame, height=9, wrap='word', state='disabled')
    details.pack(fill='both', expand=True, pady=(6, 4))
    ttk.Label(frame, textvariable=status).pack(fill='x')
    state = {'rows': [], 'builtins': {}, 'busy': False, 'plan': None}
    events = queue.Queue()

    def selected():
        selection = tree.selection()
        return next((row for row in state['rows'] if selection and row['id'] == selection[0]), None)

    def choose(event=None):
        row = selected()
        active = not state['busy']
        options = row['options'] if row else []
        picker.configure(values=tuple('%d. %s' % (i, option) for i, option in enumerate(options, 1)),
                         state='readonly' if options and active else 'disabled')
        if options:
            picker.current(row['option'] - 1)
        else:
            chosen_option.set('')
        enabled.set(bool(row and row['enabled']))
        check.configure(state='normal' if active and row and row['kind'] != 'unknown' else 'disabled')
        for control in (up, down, remove):
            control.configure(state='normal' if active and row else 'disabled')
        add.configure(state='normal' if active else 'disabled')
        campaign_control.configure(state='readonly' if active else 'disabled')
        plan = state['plan']
        apply.configure(state='normal' if active and plan and not plan['blocked'] else 'disabled')
        choose_builtin()

    def count(value):
        return 'Unavailable' if value is None else format(value, ',') + ' B'

    def render(result, rows, builtins_listing, plan):
        selected_id = selected()
        previous = result.get('mod', {}).get('id') or (selected_id or {}).get('id')
        state.update(rows=rows, plan=plan)
        tree.delete(*tree.get_children())
        for row in rows:
            tree.insert('', 'end', iid=row['id'], text=row['name'],
                        values=(row['campaign'].upper(), row['kind'], 'Yes' if row['enabled'] else 'No',
                                count(row.get('archive_bytes'))))
        if previous and tree.exists(previous):
            tree.selection_set(previous)
        sizes.set('Enabled archives  %s     Installed change  %s     Free space  %s' %
                  (count(plan['archive_bytes']), count(plan['installed_delta_bytes']), count(plan['free_bytes'])))
        messages = [row['name'] + ': ' + row['reason'] for row in rows if row.get('reason')]
        messages.extend((row.get('name', '') + ': ' if row.get('name') else '') + row['reason']
                        for row in plan['blocked'])
        messages.extend(row['path'] + ': ' + row['previous'] + ' then ' + row['later'] + ' (' +
                        row['resolution'] + ')' for row in plan['conflicts'])
        render_builtins(builtins_listing)
        choice_changes = plan['choice_changes']
        if choice_changes:
            messages.append('KOTOR I choice changes planned  %d' % len(choice_changes))
            messages.append('Open KOTOR I choices and choose Preview changes for the owned files.')
        removals = plan['builtin_removals']
        if removals:
            messages.append('Built-in removals planned  %d' % len(removals))
            for removal in removals[:12]:
                operation = 'Restore retail' if removal['action'] == 'restore' else 'Delete'
                messages.append(operation + '  ' + removal['path'])
            if len(removals) > 12:
                messages.append('See mods plan --json for the full list.')
        details.configure(state='normal')
        details.delete('1.0', 'end')
        details.insert('end', chr(10).join(messages))
        details.configure(state='disabled')
        return 'Applied.' if result.get('applied') else ('Review the messages above.' if messages else 'Ready.')

    def pump():
        try:
            result, rows, builtin_rows, plan, error = events.get_nowait()
        except queue.Empty:
            box.after(80, pump)
            return
        state['busy'] = False
        if error:
            status.set(error)
        else:
            status.set(render(result, rows, builtin_rows, plan))
        box.protocol('WM_DELETE_WINDOW', box.destroy)
        choose()

    def run(command='list', *operands, **kwargs):
        state['busy'] = True
        status.set('Checking mod files…' if command != 'apply' else 'Applying mods…')
        box.protocol('WM_DELETE_WINDOW', lambda: None)
        choose()

        def work():
            try:
                result = manager.run(command, *operands, **kwargs)
                listing = result if command == 'list' else manager.run('list')
                plan = result if command == 'apply' else manager.run('plan')
                builtins_listing = manager.run('builtin-list')
                events.put((result, listing['mods'], builtins_listing, plan, ''))
            except Exception as error:
                events.put(({}, [], {}, None, str(error)))
        threading.Thread(target=work, daemon=True).start()
        box.after(80, pump)

    def add_archive():
        path = filedialog.askopenfilename(parent=box, title='Add mod archive',
                                          filetypes=[('Mod archives', '*.zip *.7z *.rar'), ('All files', '*.*')])
        if path:
            run('add', path, campaign='k1' if campaign.get() == 'KOTOR I' else 'k2')

    def move(offset):
        row = selected()
        position = state['rows'].index(row) + 1 + offset
        if 1 <= position <= len(state['rows']):
            run('move', row['id'], position)

    def set_enabled():
        if row := selected():
            run('enable' if enabled.get() else 'disable', row['id'])

    def set_option(event):
        if row := selected():
            run('option', row['id'], picker.current() + 1)

    add = ttk.Button(top, text='Add archive…', command=add_archive)
    add.pack(side='left')

    def open_k1_choices():
        if state['busy']:
            return
        try:
            if k1choose.dialog(box, (BG, PANEL, GOLD, TEXT, DIM), dest=dest):
                box.grab_set()
                run()
        except (OSError, ValueError, usermods.Blocked) as error:
            messagebox.showerror('KOTOR I choices', str(error), parent=box)
        finally:
            if box.winfo_exists():
                box.grab_set()

    ttk.Button(top, text='KOTOR I choices…', command=open_k1_choices).pack(side='left', padx=(8, 0))
    check = ttk.Checkbutton(controls, text='Enabled', variable=enabled, command=set_enabled)
    check.pack(side='left', padx=(0, 6))
    up = ttk.Button(controls, text='Up', command=lambda: move(-1), width=5)
    down = ttk.Button(controls, text='Down', command=lambda: move(1), width=6)
    up.pack(side='left')
    down.pack(side='left', padx=(3, 8))
    ttk.Label(controls, text='Option').pack(side='left')
    picker = ttk.Combobox(controls, textvariable=chosen_option, width=23)
    picker.pack(side='left', padx=5)
    picker.bind('<<ComboboxSelected>>', set_option)
    remove = ttk.Button(controls, text='Remove', command=lambda: run('remove', selected()['id']))
    remove.pack(side='left', padx=4)
    apply = ttk.Button(footer, text='Apply', command=lambda: run('apply'))
    apply.pack(side='right')
    tree.bind('<<TreeviewSelect>>', choose)
    box.grab_set()
    run()


def keep_setup_copy(dest, say=print):
    """v026: the launcher's Mods page runs `<install>/.kja-setup/KJA-Setup.exe mods ...`: keep this Setup there (frozen only)."""
    if not getattr(sys, 'frozen', False):
        return
    try:
        target = os.path.join(dest, '.kja-setup', 'KJA-Setup.exe')
        if (os.path.isfile(target) and os.path.getsize(target) == os.path.getsize(sys.executable)
                and engine.sha_file(target) == engine.sha_file(sys.executable)):
            return
        os.makedirs(os.path.dirname(target), exist_ok=True)
        shutil.copyfile(sys.executable, target + '.part')
        os.replace(target + '.part', target)
        say('Kept a copy of Setup for the launcher Mods page:', target)
    except OSError as error:
        say('Could not keep a Setup copy for the launcher Mods page:', error)
    try:   # v026c: 7-Zip for .7z / .rar mods, so players need not install it
        source = tools_folder(); keep = os.path.join(dest, '.kja-setup', 'tools')
        for name in ('7z.exe', '7z.dll', 'License.txt'):
            src = os.path.join(source, name); dst = os.path.join(keep, name)
            if not os.path.isfile(src) or (os.path.isfile(dst) and engine.sha_file(dst) == engine.sha_file(src)):
                continue
            os.makedirs(keep, exist_ok=True); shutil.copyfile(src, dst + '.part'); os.replace(dst + '.part', dst)
    except OSError as error:
        say('Could not keep 7-Zip for the launcher Mods page:', error)


def refresh_kept_copy(dest, put):
    """v027m (Dec 5 2026): the launcher's Mods page runs the Setup copy kept in the install (.kja-setup/KJA-Setup.exe). Once this
    Setup has confirmed it is the current Setup, it brings that copy (and 7-Zip) up to date, so the Mods page shows the current
    release's built-in list with no Install / Repair. Only an existing copy in a finished install is replaced."""
    try:
        if not (FROZEN and dest and os.path.isfile(os.path.join(dest, '.kja-setup', 'installed.json'))
                and os.path.isfile(os.path.join(dest, '.kja-setup', 'KJA-Setup.exe'))):
            return
        keep_setup_copy(dest, lambda *parts: put(' '.join(str(p) for p in parts) + '\n'))
        # v027n: the launcher runs <install>/KJA-Setup.exe first when there is one; refresh that copy too (unless it is this Setup)
        root = os.path.join(dest, 'KJA-Setup.exe')
        if os.path.isfile(root) and not os.path.samefile(root, sys.executable) and not (
                os.path.getsize(root) == os.path.getsize(sys.executable) and engine.sha_file(root) == engine.sha_file(sys.executable)):
            shutil.copyfile(sys.executable, root + '.part')
            os.replace(root + '.part', root)
            put('Refreshed the Setup copy in the install folder for the launcher Mods page: %s\n' % root)
    except Exception as error:  # never stops Setup
        put('Could not refresh the launcher\'s Setup copy: %s\n' % error)


GAME_NAMES = (('game/', 'KOTOR II', 'k2', 'STAR WARS Knights of the Old Republic II'), ('k1game/', 'KOTOR I', 'k1', 'STAR WARS Knights of the Old Republic'),
              ('ja', 'Jedi Academy', 'ja', 'STAR WARS Jedi Knight: Jedi Academy'))


def explain_incomplete(values):
    """v027c Dec 4 2026 (player report: install stopped at 392 failed objects, Repair repeated it): after an INCOMPLETE install, say
    which game's own files did not match and how to put them back. Returns a short status line ('' when retail is not the cause)."""
    reports = sorted((Path(values['dest']) / '.kja-setup-work').glob('REPORT_install_*.json'), key=lambda p: p.stat().st_mtime)
    try:
        failed = json.loads(reports[-1].read_text(encoding='utf-8')).get('failed') or {} if reports else {}
    except (OSError, ValueError):
        return ''
    counts = {}
    update_only = sorted(str(item.get('first', '')) for item in failed.values()
                         if KEPT_LIST and str(item.get('why', '')).startswith('content pack part missing'))
    if update_only:   # v027n: an updated install repaired with its own list; these files exist only in Kotor Academy updates
        print()
        print('%d file(s) that a Kotor Academy update brought are missing, and Setup\'s downloads do not have the %s version of them:'
              % (len(update_only), KEPT_LIST['version']))
        for first in update_only[:12]:
            print('   ' + first)
        if len(update_only) > 12:
            print('   ... and %d more (full list: .kja-setup-work/REPORT_install_*.json in your install folder)' % (len(update_only) - 12))
        print('Setup placed nothing older in their place. Check for Updates in the launcher does not bring them back on an install '
              'that is already up to date: ask on our Discord and send KJA_SETUP_LOG.txt from your install folder.')
    for item in failed.values():
        why = str(item.get('why', ''))
        if not (why.startswith('not found in your game folders') or why.startswith('retail container')):
            continue
        first = str(item.get('first', '')).replace(chr(92), '/').lower()
        source = item.get('source') or []
        # K1 destinations can depend on K2 originals. A member names its actual store app.
        if len(source) > 1 and source[0] == 'M' and source[1] in ('208580', '32370'):
            game = GAME_NAMES[0 if source[1] == '208580' else 1]
        else:
            game = next((g for g in GAME_NAMES if first.startswith(g[0])), GAME_NAMES[0])
        counts[game] = counts.get(game, 0) + 1
    if not counts:
        return ('%d file(s) that only a Kotor Academy update brought are missing: ask on our Discord (send KJA_SETUP_LOG.txt).'
                % len(update_only)) if update_only else ''
    print()
    for (prefix, name, role, steam_name), n in sorted(counts.items(), key=lambda kv: -kv[1]):
        print('%d required original file(s) for %s could not be matched.' % (n, name))
    return ('Some original game files are missing or different. Select the original game folders. '
            'Set both KOTOR games to English and let all downloads finish before retrying. '
            'If this repeats, share the Setup log with support.')


def clear_launcher_mark(dest):
    """v048m (Dec 23 2026, COORD 15:22, ticket a player ticket): a launcher closed, killed or powered off during an update leaves
    game/.kja/launcher-update-writer-v016.pending and then refuses every start; no Setup removed it. After a complete install,
    repair or verify it goes, unless this install's update job (the launcher's, named as in SetupLifetime_v016.cs) still exists."""
    try:
        import ctypes
        game = os.path.abspath(os.path.join(dest, 'game'))
        mark = os.path.join(game, '.kja', 'launcher-update-writer-v016.pending')
        if os.name != 'nt' or not os.path.isfile(mark) or os.path.islink(mark):
            return
        identity = hashlib.sha256(json.dumps(game.casefold(), ensure_ascii=True).encode()).hexdigest()
        k = ctypes.WinDLL('kernel32', use_last_error=True)
        k.OpenJobObjectW.restype, k.OpenJobObjectW.argtypes = ctypes.c_void_p, [ctypes.c_uint32, ctypes.c_int, ctypes.c_wchar_p]
        job = k.OpenJobObjectW(4, False, 'Global\\KotorAcademySetup-v016-' + identity)
        if job or ctypes.get_last_error() != 2:
            if job:
                k.CloseHandle(ctypes.c_void_p(job))
            print('The launcher\'s update mark stays: an update of this install is still running.')
            return
        os.remove(mark)
        print('Removed the mark of an update that was stopped earlier: the launcher starts again and offers Retry update.')
    except OSError as error:
        print('Could not remove the launcher\'s update mark (%s).' % type(error).__name__)


def resume_updates(dest):
    """Only a completed user-initiated installation or repair releases this install's startup pauses."""
    local = os.environ.get('LOCALAPPDATA')
    if not local or not os.path.isabs(local):
        return
    try:
        game = os.path.abspath(os.path.join(dest, 'game')).casefold()
        identity = hashlib.sha256(json.dumps(game, ensure_ascii=True).encode()).hexdigest()
        cache = usermods.inside(Path(local), 'KotorAcademy/Launcher/SetupUpdates/' + identity)
        for path in cache.glob('*.paused'):
            if re.fullmatch(r'[a-f0-9]{64}\.paused', path.name):
                marker = usermods.inside(cache, path.name)
                if marker.is_file() and marker.stat().st_size == 0:
                    marker.unlink()
    except (OSError, usermods.Blocked):
        print('Automatic updates are still paused. Choose Retry update in the launcher.')


def destination_is_gog(dest):
    for name in ('.kja-setup/manifest.json.gz', '.kja-setup-work/manifest_variant.json.gz'):
        path = usermods.inside(Path(dest).absolute(), name)
        if path.is_file():
            try:
                with gzip.open(path, 'rt', encoding='utf-8') as f:
                    if (json.load(f).get('variant') or {}).get('name') == 'gog':
                        return True
            except (OSError, ValueError, EOFError, AttributeError):
                if name.endswith('manifest_variant.json.gz'):
                    return True
    return False


def _setup_log(values):
    try:
        dest = values.get('dest')
        return os.path.join(os.path.abspath(dest), 'KJA_SETUP_LOG.txt') if dest and os.path.isdir(dest) else ''
    except (OSError, TypeError, ValueError):
        return ''


def run_engine(action, values, sink, deep=False, feedback=None, control=None):
    """v048: _run_engine, plus the last line of KJA_SETUP_LOG.txt that says how this run ended. When the previous run left no last
    line after its start (Setup closed, PC switched off), this run says so; it checks everything again and continues."""
    path = _setup_log(values)
    if path:
        try:
            with open(path, 'rb') as f:
                f.seek(max(0, os.path.getsize(path) - 65536))
                tail = f.read().decode('utf-8', 'replace')
            start, last = tail.rfind('Kotor Academy Setup:'), tail.rfind('LAST LINE Setup')
            if last >= 0 and start > last:   # a log from before v048 has no last lines
                sink('The previous Setup run ended without finishing (Setup closed or the PC switched off). Setup checks everything again '
                     'and continues from there.\n')
                with open(path, 'a', encoding='utf-8') as log:
                    log.write('%s The previous run ended without its last line; this run checks everything again.\n' % time.strftime('%Y-%m-%d %H:%M:%S'))
        except (OSError, ValueError):
            pass
    code, text = 9, 'Setup stopped unexpectedly. Check the Setup log for details.'
    try:
        code, text = _run_engine(action, values, sink, deep, feedback, control)
        return code, text
    except BaseException as error:
        text = plain_net(error) or 'Setup stopped (%s). Check the Setup log for details.' % type(error).__name__
        raise
    finally:
        path = path or _setup_log(values)
        if path:
            try:
                with open(path, 'a', encoding='utf-8') as log:
                    log.write('%s LAST LINE Setup v%d %s: %s%s\n' % (time.strftime('%Y-%m-%d %H:%M:%S'), SETUP_VERSION, action,
                              'finished' if code == 0 else 'stopped with code %s' % code, (' | ' + str(text)[:400]) if text else ''))
            except OSError:
                pass


# LINUX93-P22: no colon, slash or address here, kja_setup_feedback_v001.py shows only plain sentences
LINUX_NOT_HERE = ('Linux and SteamOS. This Setup is the one for Windows and cannot install on Linux yet. We have a separate test version for Linux. '
                  'Open our releases page on GitHub, look for the release with "Linux" in its name and download that ZIP file. Nothing was installed.')


def _run_engine(action, values, sink, deep=False, feedback=None, control=None):
    """Returns (exit code, message)."""
    if engine.is_wine() and action != 'verify' and not any(name.startswith('kja_linux') for name in vars(engine)):   # LINUX93-P22: a Setup without all Linux parts
        return 9, LINUX_NOT_HERE
    problem = languages.problem(values['dest'], values.get('k1'), values.get('k2'), update=action == 'update')
    if problem:
        return 9, problem
    problem = check_dest(values['dest'])
    if problem:
        return 9, problem
    if action in ('download', 'install', 'finish'):
        inner = child_install(values['dest'])
        if inner:   # v027k: never install into the parent of an install (that starts a second, full install beside it)
            return 9, ('%s already holds a Kotor Academy install: %s. Choose that folder as the install folder. Setup continues '
                       'where it stopped and uses the files you already downloaded.' % (values['dest'], inner))
    store = k2_store(values.get('k2'))
    if store == 'mixed' or (is_gog(values.get('k2')) and store != 'gog'):
        return 9, ('The KOTOR II folder is mixed. It holds files of the Steam and the GOG version, or its game program (swkotor2.exe) '
                   'is missing or changed. Verify / Repair the game in GOG Galaxy, or verify its files in Steam, then try again.')
    gog = None
    if action == 'update':
        if not os.path.isfile(os.path.join(values['dest'], '.kja-setup', 'installed.json')):
            return 9, 'Kotor Academy is not installed in that folder. Choose the folder you installed it to.'
    elif store != 'gog' and action != 'download' and not (engine.is_wine() or values.get('manifest') or manifest_path() or destination_is_gog(values['dest'])):   # P15
        return 9, 'The file list is missing. Choose Download and install.'
    try:
        dest = usermods.install_location(Path(values['dest']), (values.get(role) for role in ('k1', 'k2', 'ja', 'swtor')))
        if action != 'update' and store != 'gog' and destination_is_gog(dest):
            return 9, 'This install was made from the GOG version of KOTOR II. Choose your GOG KOTOR II folder.'
        if (dest / usermods.SELECTION).is_file():
            usermods.Manager(dest)
        log_path = usermods.inside(dest, 'KJA_SETUP_LOG.txt')
        if (store == 'gog' or engine.is_wine()) and action != 'update':   # LINUX89-P15
            gog = (prepare_gog if store == 'gog' else prepare_steam)(action, values, dest, sink, feedback, control)
            if action == 'download':
                if control:
                    control.begin_install()
                if feedback:
                    feedback('phase', 'Preparing installation', 'Setup is checking the destination before placing files.')
    except feedback_ui.DownloadCancelled:
        sink('Setup stopped before file placement. Resume download checks the saved archives again.\n')
        return 10, ''
    except SystemExit as stop:
        return 9, str(stop.code)
    except (usermods.Blocked, OSError, ValueError, KeyError, TypeError, EOFError, AttributeError,
            HTTPException, zipfile.BadZipFile) as error:
        return 9, plain_net(error) or str(error)
    dest.mkdir(parents=True, exist_ok=True)
    if action in ('download', 'install', 'finish'):
        remember(values['dest'])   # v027k: from the first run on, so a stopped install opens in the same folder next time
    log = log_path.open('a', encoding='utf-8')
    old = sys.stdout, sys.stderr
    sys.stdout = sys.stderr = Writer(sink, log, feedback)
    try:
        def run_selected(selected):
            args = options(selected, values, deep, gog) if gog else options(selected, values, deep)
            args.setup_feedback = feedback
            try:
                return SetupWithPlayerMods(args).run()
            except SystemExit as stop:
                print('Setup stopped:', stop.code)
                raise

        print(time.strftime('%Y-%m-%d %H:%M:%S'), 'Kotor Academy Setup:', action)
        print('Setup v%d | .NET Desktop Runtime %s' % (SETUP_VERSION, dotnet_summary()))
        if action in ('download', 'install') and dotnet_note():   # NET49: the reason is in the log too
            print('NOTE:', dotnet_note())
        if action != 'verify':
            linux_dotnet(sys.stdout.write, feedback)   # LINUX85-P5
        workshop = workshop_items(values.get('k2'))   # v029b
        print('WORKSHOP items=%d%s' % (len(workshop), (' (' + ', '.join(os.path.basename(p) for p in workshop) + ')') if workshop else ''))
        if workshop and action in WORKSHOP_BLOCKS:
            print(workshop_text(workshop))
            return 9, workshop_text(workshop)
        if not gog and action == 'install' and not values.get('manifest'):
            if not FULL_TAG and not SETUP_INFO:
                setup_check()
            stop = old_list(values['dest'])
            if stop:   # v030
                stop += ' Press Download and install.'
                print(stop)
                return 9, stop
        if action in ('install', 'finish', 'verify'):
            stop = records_stop(values['dest'], gog[0] if gog else values.get('manifest') or manifest_path())
            if stop:   # v027p
                print(stop)
                return 9, stop
        if gog:
            action = 'install' if action == 'download' else action
            code = run_selected(action)
        elif action == 'download':
            missing = (download_all(values, sys.stdout.write, feedback, control) if feedback
                       else download_all(values, sys.stdout.write))
            if control:
                control.check()
            if missing:
                print('Still missing %d mod archive(s): %s' % (len(missing), ', '.join(missing[:8])))
                print('Download those from their pages into the "Downloaded mod archives" folder, then press Install / Repair.')
                return 1, ''
            if control:
                control.begin_install()
            if feedback:
                feedback('phase', 'Preparing installation', 'Setup is checking the destination before placing files.')
            action = 'install'
            code = run_selected(action)
        elif action == 'update':
            args = ['--game', os.path.join(values['dest'], 'game'), '--offer', update_folder()]
            code = (_upgrade_with_player_mods(args, allow_unsigned=True, feedback=feedback) if feedback
                    else _upgrade_with_player_mods(args, allow_unsigned=True))
        else:
            stale = stale_packs() if action in ('install', 'finish') else []
            if stale:
                text = ('%s in the Setup folder %s from an earlier Kotor Academy release (or only partly downloaded). '
                        'Press Download and install: it replaces %s with the file from the current release and then installs.'
                        % (', '.join(stale), 'is' if len(stale) == 1 else 'are', 'it' if len(stale) == 1 else 'them'))
                print(text)
                return 9, text
            code = run_selected(action)
        if action == 'update' and code:
            return 9, UPDATE_STOP
        if code == 1 and action in ('install', 'finish'):
            return code, explain_incomplete(values)
        if code == 0 and action in ('install', 'finish'):
            resume_updates(dest)
        if code in (0, 3) and action in ('download', 'install', 'finish', 'verify'):
            clear_launcher_mark(values['dest'])   # v048m
        if code in (0, 3):
            remember(values['dest'])
            keep_setup_copy(values['dest'])
        return code, ''
    except feedback_ui.DownloadCancelled:
        print('Setup stopped before file placement. Resume download checks the saved archives again.')
        return 10, ''
    except SystemExit as stop:
        if action == 'update' and stop.code not in (0, None):
            print('Update refused:', stop.code, file=log)
            return 9, UPDATE_STOP
        return (stop.code if isinstance(stop.code, int) else 9), ('' if isinstance(stop.code, int) else str(stop.code))
    except Exception as error:  # the log keeps the detail for the report
        import traceback
        traceback.print_exc(file=log)
        return 9, UPDATE_STOP if action == 'update' else (plain_net(error) or 'Setup stopped. Check the Setup log for details.')
    finally:
        sys.stdout, sys.stderr = old
        log.close()


def dark_title(win):
    """Dark title bar where Windows supports it."""
    try:
        import ctypes
        win.update_idletasks()
        handle = ctypes.windll.user32.GetAncestor(win.winfo_id(), 2)
        ctypes.windll.dwmapi.DwmSetWindowAttribute(handle, 20, ctypes.byref(ctypes.c_int(1)), 4)
    except (OSError, AttributeError):
        pass


def ask(root, title, text, yes, no):
    """A question in the Setup look. True when the player chose yes."""
    import tkinter as tk
    box, answer = tk.Toplevel(root), []
    box.withdraw()
    box.title(title)
    box.configure(bg=BG, highlightbackground=GOLD, highlightcolor=GOLD, highlightthickness=1)
    box.resizable(False, False)
    box.transient(root)
    if getattr(root, 'lockup', None):
        tk.Label(box, image=root.lockup, bg=BG, bd=0).pack(padx=28, pady=(12, 6))
    tk.Frame(box, bg='#7a1612', height=2).pack(fill='x', padx=24)
    tk.Label(box, text=text, fg=TEXT, bg=BG, font=(UI_FONT, 11), wraplength=440, justify='center').pack(padx=28, pady=16)
    row = tk.Frame(box, bg=BG)
    row.pack(pady=(0, 18))

    def close(value):
        answer.append(value)
        box.destroy()
    download = yes == 'Download and install'
    tk.Button(row, text=yes, bg=GOLD if download else '#2a2e37', fg='#101216' if download else TEXT, relief='flat', padx=18, pady=6, font=(UI_FONT, 10, 'bold'),
              command=lambda: close(True)).pack(side='left', padx=5)
    first = tk.Button(row, text=no, bg='#2a2e37' if download else GOLD, fg=TEXT if download else '#101216', relief='flat', padx=18, pady=6, font=(UI_FONT, 10, 'bold'),
                      command=lambda: close(False))
    first.pack(side='left', padx=5)
    box.bind('<Escape>', lambda e: close(False))
    box.protocol('WM_DELETE_WINDOW', lambda: close(False))
    box.update_idletasks()
    box.geometry('+%d+%d' % (root.winfo_rootx() + (root.winfo_width() - box.winfo_reqwidth()) // 2,
                             root.winfo_rooty() + max(20, (root.winfo_height() - box.winfo_reqheight()) // 3)))
    dark_title(box)
    box.deiconify()
    box.grab_set()
    first.focus_set()
    root.wait_window(box)
    return bool(answer and answer[0])


def workshop_box(root, items):
    """v029b: True once no KOTOR II Workshop items are left (Check again), False on Cancel. No Continue (director 08:58)."""
    import tkinter as tk
    import webbrowser
    box, answer = tk.Toplevel(root), []
    box.withdraw()
    box.title('Steam Workshop mods found')
    box.configure(bg=BG, highlightbackground=GOLD, highlightcolor=GOLD, highlightthickness=1)
    box.resizable(False, False)
    box.transient(root)
    if getattr(root, 'lockup', None):
        tk.Label(box, image=root.lockup, bg=BG, bd=0).pack(padx=28, pady=(12, 6))
    tk.Frame(box, bg='#7a1612', height=2).pack(fill='x', padx=24)
    text = tk.StringVar(value=workshop_text(items))
    tk.Label(box, textvariable=text, fg=TEXT, bg=BG, font=(UI_FONT, 11), wraplength=460, justify='center').pack(padx=28, pady=16)
    row = tk.Frame(box, bg=BG)
    row.pack(pady=(0, 18))

    def close(value):
        answer.append(value)
        box.destroy()

    def again():
        left = workshop_items()
        if not left:
            close(True)
        else:
            text.set(workshop_text(left) + chr(10) + chr(10) + 'Still installed (checked %s).' % time.strftime('%H:%M:%S'))
    tk.Button(row, text='Open my subscriptions', bg=GOLD, fg='#101216', relief='flat', padx=18, pady=6,
              font=(UI_FONT, 10, 'bold'), command=lambda: webbrowser.open(WORKSHOP_PAGE)).pack(side='left', padx=5)
    first = tk.Button(row, text='Check again', bg='#2a2e37', fg=TEXT, relief='flat', padx=18, pady=6, font=(UI_FONT, 10, 'bold'),
                      command=again)
    first.pack(side='left', padx=5)
    tk.Button(row, text='Cancel', bg='#2a2e37', fg=TEXT, relief='flat', padx=18, pady=6, font=(UI_FONT, 10, 'bold'),
              command=lambda: close(False)).pack(side='left', padx=5)
    box.bind('<Escape>', lambda e: close(False))
    box.protocol('WM_DELETE_WINDOW', lambda: close(False))
    box.update_idletasks()
    box.geometry('+%d+%d' % (root.winfo_rootx() + (root.winfo_width() - box.winfo_reqwidth()) // 2,
                             root.winfo_rooty() + max(20, (root.winfo_height() - box.winfo_reqheight()) // 3)))
    dark_title(box)
    box.deiconify()
    box.grab_set()
    first.focus_set()
    root.wait_window(box)
    return bool(answer and answer[0])


def window():
    import tkinter as tk
    from tkinter import filedialog, ttk

    engine.readable_font_under_wine()   # LINUX85-P7
    root = tk.Tk()
    root.title('Kotor Academy Setup')
    root.configure(bg=BG)
    root.geometry('900x680')
    root.minsize(820, 600)
    selftest = bool(os.environ.get('KJA_SETUP_SELFTEST'))
    if selftest:
        root.withdraw()
    dark_title(root)
    artwork = getattr(sys, '_MEIPASS', HERE)
    try:
        root.iconbitmap(os.path.join(artwork, 'GoldIcon_v004.ico'))
    except tk.TclError:
        pass
    try:
        root.lockup = tk.PhotoImage(file=os.path.join(artwork, 'setup_lockup_440.png'))
        tk.Label(root, image=root.lockup, bg=BG, bd=0).pack(pady=(8, 2))
    except tk.TclError:
        tk.Label(root, text='KOTOR ACADEMY', fg=GOLD, bg=BG, font=('Georgia', 25, 'bold')).pack(pady=(8, 2))

    def caption(parent, var, colour=TEXT, size=9, **kwargs):
        label = tk.Label(parent, textvariable=var, fg=colour, bg=parent['bg'], font=(UI_FONT, size),
                         anchor='w', justify='left', **kwargs)
        label.bind('<Configure>', lambda e: e.widget.configure(wraplength=max(1, e.width - 4)))
        return label

    def button(parent, text, command, primary=False):
        return tk.Button(parent, text=text, command=command, padx=10, pady=4, relief='flat',
                         bg=GOLD if primary else '#2a2e37', fg='#101216' if primary else TEXT,
                         font=(UI_FONT, 10), takefocus=True)

    panel = tk.Frame(root, bg=PANEL, padx=12, pady=5)
    panel.pack(fill='x', padx=18)
    found, fields, source_labels, inputs = detect(), {}, {}, []
    for row, (role, label) in enumerate(ROLES):
        tk.Label(panel, text=label, fg=TEXT, bg=PANEL, font=(UI_FONT, 10),
                 anchor='w').grid(row=row, column=0, sticky='w')
        var = fields[role] = tk.StringVar(value=found.get(role, ''))
        field = tk.Entry(panel, textvariable=var, bg='#0c0d10', fg=TEXT, insertbackground=TEXT, font=(UI_FONT, 10))
        field.grid(row=row, column=1, sticky='ew', padx=8, pady=2)
        browse = button(panel, 'Browse', lambda v=var: v.set(filedialog.askdirectory(initialdir=v.get() or HERE) or v.get()))
        browse.grid(row=row, column=2, sticky='ew', pady=1)
        inputs.extend((field, browse))
        if role in feedback_ui.SOURCE_MARKERS:
            source_labels[role] = tk.StringVar()
            caption(panel, source_labels[role], width=26).grid(row=row, column=3, padx=(6, 0), sticky='w')
    panel.columnconfigure(1, weight=1)

    import kja_profile_ui_v001
    choices = tk.Frame(root, bg=BG)
    choices.pack(fill='x', padx=18, pady=(3, 0))
    options_selected = kja_profile_ui_v001.controls(tk, choices, fields['dest'], inputs, button, BG, TEXT, GOLD)
    folders_line, mods_line = tk.StringVar(), tk.StringVar()
    for var in (folders_line, mods_line):
        caption(root, var).pack(fill='x', padx=20)
    notes = tk.StringVar(value='Lite uses the original movies and textures. Lite and Custom share matching files. Select parts, then choose Download and install.')
    caption(root, notes).pack(fill='x', padx=20)

    lines = queue.Queue()
    page = ['']   # LINUX85-P5: the page open in the player's browser
    linux_note = '' if found.get('k2') else linux_native_k2()
    if not linux_note and engine.is_wine() and is_install(found['dest']) and not dotnet_desktop9():
        linux_note = ('Kotor Academy is already in %s, but Steam has given it a new, empty Proton folder. Choose Finish only once. '
                      'After that this Steam entry starts the game again.' % found['dest'])
    active = control = resume = None
    progress = feedback_ui.Progress('setup')
    gate = {'old': False, 'checking': not selftest, 'self_update': False}
    workshop_count = len(workshop_items())
    refresh_job = None
    action_buttons = {}
    status, detail, timing = (tk.StringVar(value='Choose an install action'), tk.StringVar(), tk.StringVar())
    setup_line = tk.StringVar()
    log_panel = tk.Frame(root, bg=BG)
    tk.Label(log_panel, text='For technical details, see KJA_SETUP_LOG.txt in the install folder.',
             fg=TEXT, bg=BG, anchor='w').pack(fill='x')
    log = tk.Text(log_panel, bg='#0c0d10', fg=TEXT, font=('Consolas', 9), height=4, state='disabled', wrap='word')
    scroll = tk.Scrollbar(log_panel, command=log.yview)
    log.configure(yscrollcommand=scroll.set)
    scroll.pack(side='right', fill='y')
    log.pack(side='left', fill='both', expand=True)

    def selected_values():
        values = {role: var.get().strip().strip('"') for role, var in fields.items()}
        values.update(options_selected())
        return values

    def refresh_folders():
        nonlocal refresh_job
        refresh_job = None
        values = selected_values()
        supports_gog = True
        for role, label in source_labels.items():
            label.set(feedback_ui.detected_source(role, values[role], found.get(role), is_gog, supports_gog))
        dest = values['dest']
        state, tracked = 'Choose an install folder', ''
        if dest:
            state = 'New install folder'
            try:
                selected = Path(dest).absolute()
                receipt = usermods.inside(selected, usermods.RECEIPT)
                if receipt.is_file():
                    doc = feedback_ui.read_object(receipt) or {}
                    version = str(doc.get('version', ''))
                    state = 'Installed ' + version if feedback_ui.VERSION.fullmatch(version) else 'Existing Setup record'
                elif is_install(dest):
                    state = 'Unfinished Setup found'
                elif child_install(dest):
                    state = 'Choose the Kotor Academy folder inside this folder'
                ledger_path = usermods.inside(selected, '.kja-mods/ledger.json')
                if ledger_path.is_file():
                    ledger = feedback_ui.read_object(ledger_path, 2 << 20)
                    paths = ledger.get('paths') if ledger else None
                    if isinstance(paths, dict):
                        tracked = f' · {len(paths):,} tracked player-mod paths'
                    else:
                        tracked = ' · Player-mod record needs checking'
            except (OSError, ValueError, usermods.Blocked):
                state = 'Setup will check this folder'
            free = feedback_ui.free_bytes(dest)
            state += (' · Install drive: ' + feedback_ui.file_bytes(free) + ' free' if free is not None
                      else ' · Install-drive free space unavailable')
        archive_free = feedback_ui.free_bytes(values['originals'])
        if archive_free is not None:
            state += ' · Archives drive: ' + feedback_ui.file_bytes(archive_free) + ' free'
        folders_line.set(state)
        modsync = [label.split(' folder')[0] for role, label in ROLES[:2]
                   if values[role] and (Path(values[role]) / '.modsync').is_dir()]
        mods_line.set('KOTOR II Workshop: ' + (f'{workshop_count} detected' if workshop_count else 'none detected')
                      + (' · KOTORModSync: ' + ', '.join(modsync) if modsync else '') + tracked)

    def reread_folders(*_):
        nonlocal refresh_job
        if refresh_job is not None:
            root.after_cancel(refresh_job)
        refresh_job = root.after(250, refresh_folders)

    for var in fields.values():
        var.trace_add('write', reread_folders)
    refresh_folders()

    def hold(on):
        for widget in list(action_buttons.values()) + inputs:
            widget.configure(state='disabled' if on else 'normal')

    def start(action, deep=False):
        nonlocal progress, active, control, resume, workshop_count
        if active or gate['old'] or gate['checking']:
            return
        values = selected_values()
        missing = [label for role, label in ROLES if not values[role] and (action != 'update' or role == 'dest')]
        if missing:
            games = linux_missing(values) if engine.is_wine() else ''   # LINUX89-P19
            status.set('A game is missing' if games else 'Choose the missing folders')
            detail.set(games or ', '.join(missing))
            return
        short = linux_space(values) if engine.is_wine() and action == 'download' else ''   # LINUX89-P19
        if short:
            status.set('More disk space needed')
            detail.set(short)
            return
        old = old_list(values['dest']) if action == 'install' and not is_gog(values['k2']) else ''
        if old:
            if not ask(root, 'New full install available', old, 'Download and install', 'Cancel'):
                status.set('Install cancelled')
                return
            action, deep = 'download', False
        if action in WORKSHOP_BLOCKS:
            items = workshop_items(values['k2'])
            workshop_count = len(items)
            refresh_folders()
            if items and not workshop_box(root, items):
                status.set('Unsubscribe from the KOTOR II Workshop mods first')
                workshop_count = len(workshop_items())
                refresh_folders()
                return
            workshop_count = 0
            refresh_folders()
        if action == 'update' and not os.path.isfile(os.path.join(update_folder(), 'update-manifest-v2.sig')):
            text = ('This update package is NOT signed. Setup can check that its files are complete and fit your install. '
                    'Continue only if you got this folder from the Kotor Academy team.')
            if not ask(root, 'Unsigned update', text, 'Continue', 'Cancel'):
                status.set('Update cancelled')
                return
        retrying = resume is not None and resume == (action, values)
        progress, active = feedback_ui.Progress(action), action
        if retrying and action == 'download':
            progress.phase = 'Resuming download'
            progress.detail = 'Checking the release and the files already saved.'
        control = feedback_ui.DownloadControl() if action == 'download' else None
        resume = None
        hold(True)
        resume_button.pack_forget()
        if control:
            cancel_button.configure(state='normal')
            cancel_button.pack(side='left')
        refresh_progress()

        fresh = action in ('install', 'download', 'finish') and not (Path(values['dest']) / usermods.RECEIPT).exists()

        def work():
            try:
                code, message = run_engine(action, values, lines.put, deep, observe, control)
            except Exception as error:
                code, message = 9, 'Setup stopped. Check the Setup log for details.'
            lines.put(('done', code, message, values, fresh))

        threading.Thread(target=work, daemon=True).start()

    def observe(kind, *args):
        if kind == 'transfer':
            args = (*args, time.monotonic())
        lines.put(('progress', kind, *args))

    def show_bars():
        for meter, label, value in zip(meters, captions, (progress.overall, progress.percent)):
            meter.configure(value=value)
            label.set(f'{value}%')

    def refresh_progress():
        if gate['checking'] or active:
            show_bars()
            if control and control.cancelled:
                timing.set(progress.view()[2])
                return
            if not control or control.applying:
                cancel_button.pack_forget()
            title, body, activity = progress.view()
            status.set(title)
            detail.set(body)
            timing.set(activity)

    def cancel_download():
        if control and control.cancel():
            cancel_button.configure(state='disabled')
            status.set('Stopping download…')
            detail.set('Setup is waiting for its downloader to close.')

    def close_window():
        if not active and not gate['self_update']:
            root.destroy()
        elif active and control and not control.applying:
            cancel_download()
        else:
            status.set('Setup is still running. Leave this window open until it finishes.')

    def retry():
        if resume and selected_values() == resume[1]:
            start(resume[0])
        else:
            status.set('Folders or install options changed')
            detail.set('Review the current selection and choose an install action.')

    def toggle_log():
        logo = root.winfo_children()[0] if engine.is_wine() else None   # LINUX85-P9: a Deck screen has 800 lines, the details take the logo's place
        if log_panel.winfo_manager():
            log_panel.pack_forget()
            if logo:
                logo.pack(pady=(8, 2), before=root.pack_slaves()[0])
            details_button.configure(text='Show Setup details')
        else:
            if logo:
                logo.pack_forget()
            log_panel.pack(fill='both', expand=True, padx=18, pady=(3, 8))
            details_button.configure(text='Hide Setup details')
            log.see('end')

    bar = tk.Frame(root, bg=BG)
    bar.pack(fill='x', padx=18, pady=3)
    rows = [('Download and install', 'download', False), ('Install / Repair', 'install', False),
            ('Verify files', 'verify', True), ('Finish only', 'finish', False)]
    offer = update_folder()
    if offer:
        rows = [('Update to ' + (update_version() or 'the new build'), 'update', False)]
        if manifest_path():
            rows += [('Install / Repair', 'install', False), ('Verify files', 'verify', True)]
        rows.append(('Download and install', 'download', False))
        notes.set('Close the game before updating. Update uses the install’s recorded game folders.' +
                  ('' if os.path.isfile(os.path.join(offer, 'update-manifest-v2.sig')) else ' This package is unsigned.'))
    for label, action, deep in rows:
        item = action_buttons[action] = button(bar, label, lambda a=action, d=deep: start(a, d), action in ('download', 'update'))
        item.pack(side='left', padx=(0, 5))
    mods = button(bar, 'Mods…', lambda: open_player_mods(root, selected_values()['dest']))
    mods.pack(side='left', padx=(0, 5))
    inputs.append(mods)

    def k1_open():
        try:
            k1choose.dialog(root, (BG, PANEL, GOLD, TEXT, DIM), dest=selected_values()['dest'])
        except (OSError, ValueError, usermods.Blocked) as error:
            status.set('KOTOR I mod list unavailable')
            detail.set(str(error))

    k1_button = button(bar, 'KOTOR I mods…', k1_open)
    k1_button.pack(side='left')
    inputs.append(k1_button)
    stage = tk.Frame(root, bg=PANEL, padx=12, pady=5)
    stage.pack(fill='x', padx=18)
    for var, colour, size in ((status, GOLD, 12), (detail, TEXT, 10), (timing, TEXT, 9)):
        caption(stage, var, colour, size).pack(fill='x')
    meters, captions = [], []
    strip = tk.Frame(stage, bg=PANEL)
    strip.pack(fill='x')
    for col, name in enumerate(('Overall estimate', 'Current step')):
        x = 3 * col
        strip.columnconfigure(x + 1, weight=1, uniform='bars')
        tk.Label(strip, text=name, fg=TEXT, bg=PANEL).grid(row=0, column=x)
        bar_value = tk.StringVar(value='0%')
        meter = ttk.Progressbar(strip, maximum=100, mode='determinate')
        meter.grid(row=0, column=x+1, padx=6, sticky='ew')
        tk.Label(strip, textvariable=bar_value, fg=GOLD, bg=PANEL, width=5).grid(row=0, column=x+2)
        meters.append(meter)
        captions.append(bar_value)
    actions = tk.Frame(root, bg=BG)
    actions.pack(fill='x', padx=18, pady=3)
    details_button = button(actions, 'Show Setup details', toggle_log)
    details_button.pack(side='right')
    cancel_button = button(actions, 'Stop download', cancel_download)
    resume_button = button(actions, 'Resume', retry, True)

    def open_page():
        import webbrowser
        webbrowser.open(page[0])
    page_button = button(actions, 'Open the page again', open_page, True)   # LINUX85-P5
    skip_button = button(actions, 'Skip this file', lambda: control and control.skip.set())
    caption(root, setup_line).pack(fill='x', padx=20)
    runtime_note = dotnet_note()
    if runtime_note:
        caption(root, tk.StringVar(value=runtime_note)).pack(fill='x', padx=20)
    # v046 (Dec 21 2026, director via coordinator): where to keep Setup and the game, and the antivirus exception
    if engine.is_wine():   # LINUX85-P5
        caption(root, tk.StringVar(value='Linux / SteamOS: keep this file in its own folder and start it from Steam. '
                                         'After the install the same entry starts the game.')).pack(fill='x', padx=20)
    else:
        caption(root, tk.StringVar(value='Tip: keep Setup in a folder of its own (for example C:\\KJA_Setup) and install Kotor Academy outside '
                                     'Downloads, Desktop and OneDrive (for example C:\\Games\\KotorAcademy). If a security program stops '
                                     'Setup or the launcher, tell us which program it was (Discord or GitHub) and send KJA_SETUP_LOG.txt.')).pack(fill='x', padx=20)   # AV49
    root.protocol('WM_DELETE_WINDOW', close_window)

    def self_update(info):
        try:
            new = fetch_setup(info, lines.put, observe)
            subprocess.Popen([new, 'setup-self-update', sys.executable, str(os.getpid())], cwd=HERE, env=clean_env())
            lines.put(('setup-restart',))
        except (SystemExit, Exception) as error:
            lines.put(('setup-failed', getattr(error, 'code', None) or str(error)))

    def end_setup_check():
        gate['checking'] = False
        timing.set('')
        detail.set('')
        gate['self_update'] = False
        hold(gate['old'])
        status.set('This Setup is too old for the release' if gate['old'] else 'Choose an install action')
        if linux_note and not gate['old']:   # LINUX85-P5
            status.set('One change in Steam first' if not found.get('k2') else 'Choose Finish only')
            detail.set(linux_note)
        if gate['old']:
            detail.set('Get the current KJA-Setup.exe from the Kotor Academy releases page.')

    def startup_problem():
        values = selected_values()
        return languages.problem(values['dest'], values.get('k1'), values.get('k2'))

    def setup_checked(info, reason):
        if info is None:
            setup_line.set('Setup v%d · Update check unavailable: %s' % (own_version(), reason))
            end_setup_check()
            return
        gate['old'] = own_version() < info['min_setup_version']
        message = startup_problem()
        if message:
            end_setup_check()
            detail.set(message)
            return
        if info['setup_version'] > own_version() and FROZEN and not os.environ.get('KJA_SETUP_NO_SELF_UPDATE'):
            gate['self_update'] = True
            status.set('Updating Setup…')
            threading.Thread(target=self_update, args=(info,), daemon=True).start()
            return
        if info['setup_version'] > own_version():
            setup_line.set('Setup v%d · A newer Setup (v%d) is on %s' % (own_version(), info['setup_version'], RELEASES_PAGE))
        else:
            setup_line.set('Setup v%d · Current helper for %s' % (own_version(), info['tag']))
            threading.Thread(target=refresh_kept_copy, args=(selected_values()['dest'], lines.put), daemon=True).start()
        end_setup_check()

    if not selftest:   # v046: one line per window start, so a start that never got this far shows as a missing line
        place_log(None, 'start %s' % sys.executable)
    if not selftest and linux_play(root, found.get('dest')):   # LINUX85-P5: this Steam entry now starts the game
        root.destroy()
        return
    if not selftest and offer_setup_move(root):   # v042: Setup moved to <drive>:\KJA_Setup and restarted there
        root.destroy()
        return
    if not selftest:
        if not startup_problem():
            drop_update_copy()
        hold(True)
        status.set('Checking for a newer Setup…')
        threading.Thread(target=lambda: lines.put(('setup',) + setup_check()), daemon=True).start()

    def pump():
        nonlocal active, resume
        try:
            for _ in range(300):
                item = lines.get_nowait()
                if isinstance(item, str):
                    # Raw diagnostics belong in the on-disk log. Show only recognized milestones here.
                    continue
                if item[0] == 'progress':
                    if item[1] == 'linux-page':   # LINUX85-P5
                        page[0] = item[2]
                        page_button.pack(side='left', padx=(0, 5))
                        skip_button.pack(side='left')
                    elif item[1] in ('phase', 'batch', 'archive-failed'):
                        page_button.pack_forget()
                        skip_button.pack_forget()
                    before = progress.phase
                    progress.event(*item[1:])
                    if before == progress.phase or item[1] == 'transfer':
                        continue
                    log.configure(state='normal')
                    log.insert('end', progress.phase + '\n')
                    log.delete('1.0', 'end-1500lines')
                    log.see('end')
                    log.configure(state='disabled')
                elif item[0] == 'setup':
                    setup_checked(item[1], 'Check your connection and reopen Setup.')
                elif item[0] == 'setup-restart':
                    root.destroy()
                    return
                elif item[0] == 'setup-failed':
                    setup_line.set('Setup could not update. Check your connection and get the latest Setup from the releases page.')
                    end_setup_check()
                elif item[0] == 'done':
                    _, code, message, values, fresh = item
                    title, body, next_action = progress.result(code, message, engine.LAST_SHORTCUT, engine.LAST_LAUNCHER)
                    show_bars()
                    status.set(title)
                    detail.set(body)
                    if fresh and code == 0:
                        note = community.new_install(root, Path(values['dest']))
                        if note:
                            detail.set(body + ' ' + note)
                    timing.set('')
                    active = None
                    keep_proton_log(values['dest'])   # LINUX85-P7
                    if code == 0 and progress.action != 'verify' and linux_play(root, values['dest']):   # LINUX85-P7: one start in Steam is enough
                        root.destroy()
                        return
                    cancel_button.pack_forget()
                    page_button.pack_forget()
                    skip_button.pack_forget()
                    hold(gate['old'])
                    if next_action in action_buttons:
                        resume = next_action, values
                        labels = {'download': 'Resume download', 'install': 'Resume repair',
                                  'finish': 'Finish only', 'update': 'Resume update'}
                        resume_button.configure(text=labels[next_action])
                        resume_button.pack(side='left')
                        resume_button.focus_set()
                    elif next_action == 'finish':
                        detail.set(body + ' Use the standalone Setup window for Finish only.')
                    refresh_folders()
        except queue.Empty:
            pass
        refresh_progress()
        if not selftest:
            root.after(150, pump)

    pump()
    if selftest:
        root.update()
        root.destroy()
        return
    root.mainloop()


def return_language_error(message):
    # The windowless launcher helper cannot write a log for a language refusal.
    if FROZEN:
        import ctypes
        ctypes.windll.user32.MessageBoxW(None, message, 'Kotor Academy Setup', 0x30)
    else:
        print(message, file=sys.stderr)
    return 9


def launcher_feedback(stream):
    # Never forward the log, raw backend output, file names or exception text to the launcher.
    phases = {'Verifying local update files': 'Verifying update files',
              'Verifying files for the update': 'Verifying update files',
              'Installing files': 'Placing files', 'Finishing installation': 'Preparing the launcher'}
    previous = None
    last_check = None

    def send(kind, *values):
        nonlocal previous, last_check
        if kind == 'phase':
            text = phases.get(values[0])
        elif kind == 'checked':
            now = time.monotonic()
            if last_check is not None and now - last_check < 1 and values[0] != values[1]:
                return
            last_check = now
            text = f'Verifying update files {values[0]}/{values[1]}'
        elif kind == 'placed':
            text = f'Files placed {values[0]}'
        elif kind == 'enrolling':
            text = 'Enrolling the installation'
        elif kind == 'readback':
            text = values[0]
        else:
            return
        if text and text != previous:
            previous = text
            try:
                print('@progress ' + text, file=stream, flush=True)
            except (OSError, ValueError):
                pass  # A closed display pipe must not abort a signed update.

    return send


def upgrade_logged(argv, allow_unsigned=False):
    """The launcher starts this without a window; keep a log beside the installation."""
    game = Path(updater.arguments(argv).game).absolute()
    message = languages.problem(game.parent, update=True)
    if message:
        return return_language_error(message)
    target = None
    try:
        manager = usermods.Manager(game.parent)
        if (manager.root / usermods.RECEIPT).is_file():
            target = manager.path('KJA_SETUP_LOG.txt')
    except (usermods.Blocked, OSError, ValueError):
        return 9
    try:
        log = open(target, 'a', encoding='utf-8') if target else None
    except OSError:
        log = None
    old = sys.stdout, sys.stderr
    try:
        output = sys.stdout if sys.stdout is not None else _mods_console_stream(-11)
    except (OSError, ValueError):
        output = None
    sys.stdout = sys.stderr = Writer(lambda text: None, log)
    try:
        print(time.strftime('%Y-%m-%d %H:%M:%S'), 'Kotor Academy Setup:', 'update run by the player' if allow_unsigned else 'launcher update')
        feedback = launcher_feedback(output) if output is not None else None
        if feedback:
            feedback('phase', 'Verifying local update files')
        code = _upgrade_with_player_mods(argv, allow_unsigned=allow_unsigned, feedback=feedback)
    except usermods.Blocked as error:
        print('UPDATE REFUSED:', error)
        code = 9
    except SystemExit as stop:
        if not isinstance(stop.code, int):
            print('UPDATE REFUSED:', stop.code)
        code = stop.code if isinstance(stop.code, int) else 9
    except Exception:
        import traceback
        traceback.print_exc()
        code = 9
    finally:
        sys.stdout, sys.stderr = old
        if log:
            log.close()
    return report_stop(code)


def report_stop(code):
    if code:
        try:
            if sys.stderr is not None:
                print(UPDATE_STOP, file=sys.stderr)
            elif FROZEN:
                import ctypes
                ctypes.windll.user32.MessageBoxW(None, UPDATE_STOP, 'Kotor Academy Setup', 0x10030)
        except (OSError, ValueError):
            pass  # The launcher also handles the nonzero exit.
    return code


def main():
    if len(sys.argv) > 1:
        if sys.argv[1] == 'mods':
            return dispatch_mods(sys.argv[2:])
        if sys.argv[1] == 'launcher-upgrade':
            try:
                return upgrade_logged(sys.argv[2:])
            except (SystemExit, Exception):
                return report_stop(9)
        if sys.argv[1] == 'setup-self-update':
            return finish_self_update(sys.argv[2:])
        if sys.argv[1] == 'net-check':
            return net_check(sys.argv[2:])
        if sys.stdout is None:
            sys.stdout = sys.stderr = open(os.devnull, 'w')
        return _legacy_setup_cli()
    window()
    return 0


if __name__ == '__main__':
    sys.exit(main())
