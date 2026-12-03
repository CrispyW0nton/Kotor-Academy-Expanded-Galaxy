"""Kotor Academy Setup (beta): window front-end and command line for the direct engine."""
import argparse, glob, json, os, queue, re, shutil, subprocess, sys, threading, time

import kja_direct_setup_v012 as engine
import kja_direct_update_v009 as updater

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


def steam_libraries():
    found = []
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
                libs += [m.group(1).replace('\\\\', '\\') for m in re.finditer(r'"path"\s+"([^"]+)"', f.read())]
        except OSError:
            pass
    seen, out = set(), []
    for lib in libs:
        key = os.path.normcase(os.path.abspath(lib))
        if key not in seen:
            seen.add(key)
            out.append(os.path.abspath(lib))
    return out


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
    result = {}
    for role, (names, marker) in want.items():
        places = [os.path.join(c, n) for c in common for n in names]
        if role == 'swtor':
            places += swtor_registry() + [r'C:\Program Files (x86)\Electronic Arts\BioWare\Star Wars - The Old Republic']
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
    result['dest'] = last_install() or (best or 'C') + r':\KotorAcademy'
    result['originals'] = os.path.join(HERE, 'originals')
    return result


def memory_file():
    return os.path.join(os.environ.get('LOCALAPPDATA') or os.path.expanduser('~'), 'KotorAcademy', 'setup.json')


def last_install():
    try:
        with open(memory_file(), encoding='utf-8') as f:
            dest = json.load(f).get('dest')
    except (OSError, ValueError):
        return None
    return dest if dest and os.path.isfile(os.path.join(dest, '.kja-setup', 'installed.json')) else None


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


def dotnet_desktop9():
    for base in (os.environ.get('ProgramFiles') or r'C:\Program Files', os.environ.get('DOTNET_ROOT') or ''):
        folder = os.path.join(base, 'dotnet', 'shared', 'Microsoft.WindowsDesktop.App') if base else ''
        if folder and os.path.isdir(folder) and any(name.startswith('9.') for name in os.listdir(folder)):
            return True
    return False


def manifest_path():
    # Either the Setup folder layout (manifest/, packs/, tools/) or every release file in one flat folder.
    rows = sorted(glob.glob(os.path.join(HERE, 'manifest', '*.json.gz'))) or sorted(glob.glob(os.path.join(HERE, 'KJA_*.json.gz')))
    return rows[-1] if rows else None


def pack_folder():
    folder = os.path.join(HERE, 'packs')
    if os.path.isfile(os.path.join(folder, 'INDEX.json')):
        return folder
    flat = os.path.join(HERE, 'KJA_PACK_INDEX.json')
    if os.path.isfile(flat):
        try:
            if not os.path.isfile(os.path.join(HERE, 'INDEX.json')):
                shutil.copyfile(flat, os.path.join(HERE, 'INDEX.json'))
            return HERE
        except OSError:
            pass
    return HERE if os.path.isfile(os.path.join(HERE, 'INDEX.json')) else folder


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


def check_dest(dest):
    if not re.fullmatch(r'[A-Za-z]:[\\/][A-Za-z0-9_\-\\/.]{1,38}', dest or ''):
        return 'Choose a short install folder with only letters, digits, - and _ (no spaces), for example D:\\KotorAcademy'
    return None


def options(action, values, deep=False):
    return argparse.Namespace(action=action, manifest=values.get('manifest') or manifest_path(), dest=values['dest'],
                              packs=[pack_folder()], originals=original_folders(values['originals']),
                              k2=values['k2'], k1=values['k1'], ja=values['ja'], swtor=values['swtor'], retail=[],
                              tools=tools_folder(), report=None, deep=deep, ignore_space=False,
                              version=None, no_finish=False, no_shortcut=False)


class Writer:
    def __init__(self, sink, log=None):
        self.sink, self.log = sink, log

    def write(self, text):
        if text:
            self.sink(text)
            if self.log:
                try:
                    self.log.write(text)
                    self.log.flush()
                except OSError:
                    pass
        return len(text)

    def flush(self):
        pass


def run_engine(action, values, sink, deep=False):
    """Returns (exit code, message)."""
    problem = check_dest(values['dest'])
    if problem:
        return 9, problem
    if action == 'update':
        if not os.path.isfile(os.path.join(values['dest'], '.kja-setup', 'installed.json')):
            return 9, 'Kotor Academy is not installed in that folder. Choose the folder you installed it to.'
    elif not (values.get('manifest') or manifest_path()):
        return 9, 'The file list (manifest folder) is missing next to this program.'
    os.makedirs(values['dest'], exist_ok=True)
    log = open(os.path.join(values['dest'], 'KJA_SETUP_LOG.txt'), 'a', encoding='utf-8')
    old = sys.stdout, sys.stderr
    sys.stdout = sys.stderr = Writer(sink, log)
    try:
        print(time.strftime('%Y-%m-%d %H:%M:%S'), 'Kotor Academy Setup:', action)
        if action == 'update':
            code = updater.upgrade(['--game', os.path.join(values['dest'], 'game'), '--offer', update_folder()], allow_unsigned=True)
        else:
            code = engine.Setup(options(action, values, deep)).run()
        if code in (0, 3):
            remember(values['dest'])
        return code, ''
    except SystemExit as stop:
        return (stop.code if isinstance(stop.code, int) else 9), ('' if isinstance(stop.code, int) else str(stop.code))
    except Exception as error:  # the log keeps the detail for the report
        import traceback
        traceback.print_exc()
        return 9, type(error).__name__ + ': ' + str(error)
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
    tk.Label(box, text=text, fg=TEXT, bg=BG, font=('Segoe UI', 11), wraplength=440, justify='center').pack(padx=28, pady=16)
    row = tk.Frame(box, bg=BG)
    row.pack(pady=(0, 18))

    def close(value):
        answer.append(value)
        box.destroy()
    tk.Button(row, text=yes, bg='#2a2e37', fg=TEXT, relief='flat', padx=18, pady=6, font=('Segoe UI', 10, 'bold'),
              command=lambda: close(True)).pack(side='left', padx=5)
    first = tk.Button(row, text=no, bg=GOLD, fg='#101216', relief='flat', padx=18, pady=6, font=('Segoe UI', 10, 'bold'),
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


def window():
    import tkinter as tk
    from tkinter import filedialog, font

    root = tk.Tk()
    root.title('Kotor Academy Setup')
    root.configure(bg=BG)
    root.geometry('900x680')
    root.minsize(820, 600)
    dark_title(root)
    selftest = bool(os.environ.get('KJA_SETUP_SELFTEST'))
    if selftest:
        root.withdraw()
    icon = os.path.join(getattr(sys, '_MEIPASS', HERE), 'GoldIcon_v004.ico')
    if os.path.isfile(icon):
        try:
            root.iconbitmap(icon)
        except tk.TclError:
            pass
    title = font.Font(family='Georgia', size=26, weight='bold')
    try:
        root.lockup = tk.PhotoImage(file=os.path.join(getattr(sys, '_MEIPASS', HERE), 'setup_lockup_440.png'))
        tk.Label(root, image=root.lockup, bg=BG, bd=0).pack(pady=(10, 0))
        tk.Label(root, text='Setup (beta)', fg=DIM, bg=BG, font=('Segoe UI', 11)).pack(pady=(0, 10))
    except tk.TclError:
        tk.Label(root, text='KOTOR ACADEMY', font=title, fg=GOLD, bg=BG).pack(pady=(18, 0))
        tk.Label(root, text='Expanded Galaxy  \u00b7  Setup (beta)', fg=DIM, bg=BG, font=('Segoe UI', 11)).pack(pady=(0, 12))
    panel = tk.Frame(root, bg=PANEL, padx=16, pady=12)
    panel.pack(fill='x', padx=18)
    found, fields = detect(), {}
    for row, (role, label) in enumerate(ROLES):
        tk.Label(panel, text=label, fg=TEXT, bg=PANEL, font=('Segoe UI', 10), anchor='w', width=32).grid(row=row, column=0, sticky='w', pady=3)
        var = tk.StringVar(value=found.get(role, ''))
        tk.Entry(panel, textvariable=var, bg='#0c0d10', fg=TEXT, insertbackground=TEXT, relief='flat',
                 font=('Segoe UI', 10)).grid(row=row, column=1, sticky='ew', padx=8, ipady=3)
        tk.Button(panel, text='Browse', bg='#2a2e37', fg=TEXT, relief='flat', activebackground='#3a3f4b',
                  command=lambda v=var: v.set(filedialog.askdirectory(initialdir=v.get() or HERE) or v.get())
                  ).grid(row=row, column=2, padx=2)
        fields[role] = var
    panel.columnconfigure(1, weight=1)
    note = tk.Label(root, fg=DIM, bg=BG, font=('Segoe UI', 9), justify='left', anchor='w',
                    text='Needs about 200 GB free on the install drive. Your own game folders are only read, never changed. '
                         'Close KOTOR and Jedi Academy before installing.')
    note.pack(fill='x', padx=20, pady=(8, 4))
    if not dotnet_desktop9():
        tk.Label(root, fg='#e0a040', bg=BG, font=('Segoe UI', 9, 'bold'), justify='left', anchor='w',
                 text='The Kotor Academy launcher needs Microsoft .NET 9 Desktop Runtime (x64), which is not installed on this PC. '
                      'Get it from https://dotnet.microsoft.com/download/dotnet/9.0 before you press Play.').pack(fill='x', padx=20)
    bar = tk.Frame(root, bg=BG)
    bar.pack(fill='x', padx=18, pady=4)
    status = tk.StringVar(value='Ready.')
    log = tk.Text(root, bg='#0c0d10', fg=TEXT, relief='flat', font=('Consolas', 9), height=16, state='disabled', wrap='none')
    lines = queue.Queue()
    buttons = []

    def start(action, deep=False):
        values = {role: var.get().strip().strip('"') for role, var in fields.items()}
        missing = [label for role, label in ROLES if not values[role] and (action != 'update' or role == 'dest')]
        if missing:
            status.set('Fill in: ' + ', '.join(missing))
            return
        if action == 'update' and not os.path.isfile(os.path.join(update_folder(), 'update-manifest-v2.sig')):
            if not ask(root, 'Unsigned update', 'This update package is NOT signed.' + chr(10) + chr(10) +
                                          'Setup will check that its files are complete and that it fits your installed build, '
                                          'but it cannot prove who made it. Continue only if you got this folder from the '
                                          'Kotor Academy team.', 'Continue', 'Cancel'):
                status.set('Update cancelled.')
                return
        for b in buttons:
            b.configure(state='disabled')
        status.set('Working\u2026 keep this window open.')

        def work():
            code, message = run_engine(action, values, lines.put, deep)
            lines.put(('done', code, message))
        threading.Thread(target=work, daemon=True).start()

    rows = [('Install / Repair', 'install', False, GOLD), ('Verify files', 'verify', True, '#2a2e37'),
            ('Finish only', 'finish', False, '#2a2e37')]
    if update_folder():
        rows = [('Update to ' + (update_version() or 'the new build'), 'update', False, GOLD)]
        if manifest_path():
            rows += [('Install / Repair', 'install', False, '#2a2e37'), ('Verify files', 'verify', True, '#2a2e37')]
        signed = os.path.isfile(os.path.join(update_folder(), 'update-manifest-v2.sig'))
        note.configure(text='Update: check the "Install Kotor Academy to" folder is where the game is installed, close the game, '
                            'then press Update. Saves and your settings are kept.' +
                            ('' if signed else '  THIS UPDATE PACKAGE IS UNSIGNED.'))
    for text, action, deep, colour in rows:
        b = tk.Button(bar, text=text, bg=colour, fg='#101216' if colour == GOLD else TEXT, relief='flat', padx=18, pady=6,
                      font=('Segoe UI', 10, 'bold'), command=lambda a=action, d=deep: start(a, d))
        b.pack(side='left', padx=(0, 8))
        buttons.append(b)
    tk.Label(bar, textvariable=status, fg=GOLD, bg=BG, font=('Segoe UI', 10), anchor='w').pack(side='left', padx=10)
    log.pack(fill='both', expand=True, padx=18, pady=(6, 16))

    def pump():
        try:
            while True:
                item = lines.get_nowait()
                if isinstance(item, tuple):
                    _, code, message = item
                    status.set({0: 'Done. Start the game with the "Kotor Academy" shortcut (Desktop or Start menu).',
                                1: 'Some files could not be placed. See the log; press Install / Repair to continue.',
                                2: 'Files are installed, but enrolling for the launcher failed. See the log.',
                                3: 'Installed. The launch check reported a problem. See the log.'}.get(code, message or 'Stopped.'))
                    for b in buttons:
                        b.configure(state='normal')
                else:
                    log.configure(state='normal')
                    log.insert('end', item)
                    log.see('end')
                    log.configure(state='disabled')
        except queue.Empty:
            pass
        root.after(150, pump)
    pump()
    if selftest:
        root.update()
        root.destroy()
        return
    root.mainloop()


def upgrade_logged(argv, allow_unsigned=False):
    """The launcher starts this without a window; keep a log beside the installation."""
    target = None
    if '--game' in argv[:-1]:
        target = os.path.join(os.path.dirname(os.path.abspath(argv[argv.index('--game') + 1])), 'KJA_SETUP_LOG.txt')
    try:
        log = open(target, 'a', encoding='utf-8') if target else None
    except OSError:
        log = None
    old = sys.stdout, sys.stderr
    sys.stdout = sys.stderr = Writer(lambda text: None, log)
    try:
        print(time.strftime('%Y-%m-%d %H:%M:%S'), 'Kotor Academy Setup:', 'update run by the player' if allow_unsigned else 'launcher update')
        return updater.upgrade(argv, allow_unsigned=allow_unsigned)
    except SystemExit as stop:
        if not isinstance(stop.code, int):
            print('UPDATE REFUSED:', stop.code)
            return 9
        return stop.code
    except Exception:
        import traceback
        traceback.print_exc()
        return 9
    finally:
        sys.stdout, sys.stderr = old
        if log:
            log.close()


def main():
    if len(sys.argv) > 1:
        if sys.argv[1] == 'launcher-upgrade':
            return upgrade_logged(sys.argv[2:])
        if sys.stdout is None:
            sys.stdout = sys.stderr = open(os.devnull, 'w')
        return engine.main()
    window()
    return 0


if __name__ == '__main__':
    sys.exit(main())
