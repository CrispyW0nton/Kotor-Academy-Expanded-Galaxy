"""Player-facing status for the existing Setup actions."""
import json
import queue
import re
import shutil
import subprocess
import threading
import time
from pathlib import Path


SOURCE_MARKERS = {
    'k1': 'swkotor.exe', 'k2': 'swkotor2.exe', 'ja': 'GameData/jasp.exe',
    'swtor': 'swtor/retailclient/swtor.exe',
}
VERSION = re.compile(r'v\d+\.\d+\.\d+')
ECHOES = 'echoes_of_the_republic_095d.zip'
QUIET_SECONDS = 60


class DownloadCancelled(Exception):
    pass


class DownloadControl:
    """The UI can request a stop until the worker commits to installation."""
    def __init__(self):
        self.lock = threading.Lock()
        self.cancelled = False
        self.applying = False
        self.skip = threading.Event()   # LINUX85-P5: "Skip this file" while Setup waits for a browser download

    def cancel(self):
        with self.lock:
            if self.applying:
                return False
            self.cancelled = True
            return True

    def check(self):
        with self.lock:
            if self.cancelled:
                raise DownloadCancelled()

    def begin_install(self):
        with self.lock:
            if self.cancelled:
                raise DownloadCancelled()
            self.applying = True


def download_lines(proc, control):
    """Keep cancellation responsive when the owned downloader sends no stdout."""
    pending = queue.Queue(maxsize=128)
    stopped = threading.Event()

    def send(item):
        while not stopped.is_set():
            try:
                pending.put(item, timeout=.15)
                return
            except queue.Full:
                pass

    def read():
        try:
            with proc.stdout:
                for line in proc.stdout:
                    if stopped.is_set():
                        break
                    send(line)
        finally:
            send(None)

    threading.Thread(target=read, daemon=True).start()
    try:
        while True:
            control.check()
            try:
                line = pending.get(timeout=.15)
            except queue.Empty:
                continue
            if line is None:
                while True:
                    control.check()
                    try:
                        proc.wait(timeout=.15)
                        return
                    except subprocess.TimeoutExpired:
                        pass
            yield line
    except DownloadCancelled:
        if proc.poll() is None:
            try:
                proc.terminate()
            except OSError:
                if proc.poll() is None:
                    raise
        proc.wait()
        raise
    finally:
        stopped.set()


def read_object(path, limit=256 << 10):
    try:
        with open(path, 'rb') as f:
            raw = f.read(limit + 1)
        doc = json.loads(raw) if len(raw) <= limit else None
        return doc if isinstance(doc, dict) else None
    except (OSError, ValueError):
        return None


def free_bytes(path):
    if not path:
        return None
    try:
        folder = Path(path).absolute()
        while not folder.is_dir() and folder != folder.parent:
            folder = folder.parent
        return shutil.disk_usage(folder).free
    except (OSError, ValueError):
        return None


def report_identity(path):
    try:
        stat = Path(path).stat()
        return stat.st_ino, stat.st_size, stat.st_mtime_ns
    except OSError:
        return None


def file_bytes(count):
    return f'{count:,} bytes'


def detected_source(role, path, auto, detect_gog, supports_gog):
    if not path:
        return 'Choose folder'
    source = Path(path)
    if role == 'ja' and source.name.casefold() == 'gamedata':
        source = source.parent
    if not (source / SOURCE_MARKERS[role]).is_file():
        return 'Game files missing'
    if role in ('k1', 'k2') and detect_gog(str(source)):
        return 'GOG detected · Steam required' if role == 'k2' and not supports_gog else 'GOG detected'
    if (source.parent.name.casefold(), source.parent.parent.name.casefold()) == ('common', 'steamapps'):
        return 'Steam library folder'
    return 'Auto-detected' if path == auto else 'Game files found'


def archive_help(name, originals):
    if name == ECHOES and originals:
        return ('Echoes of the Republic 0.95d needs attention. Use version 0.95d on the author’s page. '
                'If you downloaded it in a browser, wait for it to finish and put the original ZIP in '
                'Downloaded mod archives. If Windows reports a file error, close any app using that ZIP '
                'and check the folder is writable. Then choose Resume download.')
    if name.startswith('('):
        return 'Setup could not confirm the download result. Check KJA_SETUP_LOG.txt, then choose Resume download.'
    folder = 'Downloaded mod archives' if originals else 'the Setup folder'
    return (f'Could not verify {name}. Check the connection and the free space in {folder}. '
            'If the downloader asks for a click or sign-in, finish it there, then choose Resume download.')


def display_name(name):
    if (not name or not name.isprintable() or re.search(r'[:/\\?]|[0-9a-fA-F]{24,}', name)
            or name in ('.', '..')):
        return 'the listed archive'
    return name if len(name) <= 82 else name[:56] + '…' + name[-24:]


class Progress:
    # The spans are estimates. Only observed counts move a step, never the clock.
    spans = {'setup': (0, 98), 'packs': (0, 25), 'mods': (25, 50), 'package': (0, 15),
             'check': (50, 60), 'files': (60, 87), 'compress': (87, 91),
             'finish': (91, 94), 'launch': (94, 98), 'save': (98, 99)}

    def __init__(self, action, clock=time.monotonic):
        self.action, self.clock = action, clock
        self.started = self.last = clock()
        self.phase = {'download': 'Checking the release and folders', 'update': 'Checking the update package',
                      'install': 'Checking your game folders', 'verify': 'Checking your game files',
                      'finish': 'Preparing the launcher', 'setup': 'Checking for a newer Setup'}[action]
        self.detail = self.target = self.issue = self.headroom = self.cutscene_note = self.release_note = self.left_note = ''
        self.used_retail_cutscenes = self.originals = self.waiting = self.ready = False
        self.step = 'start'
        self.overall = self.percent = self.pending = self.placed = 0
        self.current = ''
        self.sizes, self.samples, self.clicks = {}, {}, {}
        self.verified = set()
        self.passed = set()

    def advance(self, step, phase, done=0, total=0):
        if step != self.step:
            self.step, self.percent = step, 0
            self.detail = ''
        self.phase = phase
        if total:
            self.percent = max(self.percent, min(100, 100 * done // total))
        lo, hi = self.spans[step]
        if self.action == 'verify':
            lo, hi = 0, 99
        elif self.action in ('install', 'finish', 'update') and step != 'package':
            base = 91 if self.action == 'finish' else 50
            start = 15 if self.action == 'update' else 0
            lo, hi = (start + (x - base) * (100 - start) / (100 - base) for x in (lo, hi))
        self.overall = max(self.overall, min(99, int(lo + (hi - lo) * self.percent / 100)))

    def transfer(self, name, received, total, observed=None):
        if name in self.verified or name not in self.sizes:
            return
        total = self.sizes.get(name) or total
        if total and received > total:
            return
        now = self.clock() if observed is None else observed
        first, at, previous, _, _ = self.samples.get(name, (received, now, -1, None, None))
        if received <= previous:
            return
        self.last = now
        self.samples[name] = first, at, received, total, now
        self.current = name
        self.clicks.pop(name, None)
        self.download_status()

    def download_status(self):
        step = self.step
        if self.current:
            name = self.current
            _, _, received, total, _ = self.samples[name]
            item = list(self.sizes).index(name) + 1
            if step == 'setup':
                title = 'Downloading the new Setup'
            elif self.originals:
                title = f'Downloading mod {item} of {self.download_total}: {display_name(name)}'
            else:
                title = f'Downloading Kotor Academy files: part {item} of {self.download_total}'
            if total and received == total:
                title = 'Checking ' + (display_name(name) if self.originals else
                                       'the new Setup' if step == 'setup' else f'downloaded part {item}')
        elif self.waiting and self.clicks:
            name = next(iter(self.clicks))
            where = 'on the Nexus page' if self.clicks[name] else 'in the download window'
            title = f'Waiting for you: click Download {where} for {display_name(name)}'
        elif self.waiting:
            title = 'Waiting for you: continue in the download window'
        else:
            title = 'Checking downloaded mods' if self.originals else 'Checking Kotor Academy files'
        # Concurrent files and cached hits each contribute at most their listed size.
        count = sum(self.sizes[n] for n in self.verified if n in self.sizes)
        count += sum(s[2] for s in self.samples.values())
        self.advance(step, title, count, self.download_bytes)
        self.detail = (f'{len(self.verified)} of {self.download_total} files checked'
                       if step != 'setup' else '')

    def event(self, kind, *args):
        if kind == 'transfer':
            self.transfer(*args)
            return
        if kind == 'engine':
            if self.engine_line(args[0]):
                self.last = self.clock()
            return
        self.last = self.clock()
        if kind == 'target':
            self.target = args[0] if VERSION.fullmatch(args[0]) else ''
        elif kind == 'release-note':
            self.release_note = args[0]
        elif kind == 'phase':
            title, detail = args
            self.current = ''
            self.waiting = False
            if title == 'Installing files':
                self.pending = int(detail.split()[0].replace(',', ''))
                self.installing(0)
            elif title == 'Finishing installation':
                self.advance('finish', 'Checking the install')
                self.detail = 'Checking game records and preparing the launcher.'
            elif title == 'Verifying local update files':
                counts = [int(x.replace(',', '')) for x in re.findall(r'[\d,]+', detail)]
                self.advance('package', 'Checking update files', *(counts if len(counts) == 2 else (0, 0)))
                self.detail = detail
            else:
                self.advance('check', 'Checking your game files')
                self.detail = detail
        elif kind == 'checked':
            done, total = args
            self.advance('check', 'Checking your game files', done, total)
            self.detail = f'{done:,} of {total:,} files checked'
        elif kind == 'batch':
            label, self.originals, self.download_total, self.download_bytes, self.sizes = args
            self.waiting = False
            self.issue = self.current = ''
            self.verified.clear()
            self.samples.clear()
            self.clicks.clear()
            step = 'setup' if self.action == 'setup' else 'mods' if self.originals else 'packs'
            self.advance(step, label)
        elif kind == 'archive-ready':
            name = args[0]
            self.verified.add(name)
            self.samples.pop(name, None)
            self.clicks.pop(name, None)
            if self.current == name:
                self.current = next(reversed(self.samples), '')
            self.waiting = self.waiting and bool(self.clicks)
            self.download_status()
        elif kind == 'needs-click':
            if args[0] not in self.verified:
                self.clicks[args[0]] = args[1]
                if self.waiting or not self.current:
                    self.waiting = True
                    self.download_status()
        elif kind == 'clicks':
            self.waiting = True
            self.current = ''
            self.download_status()
        elif kind == 'linux-page':   # LINUX85-P5: the page is open in the player's own browser
            login = 'If Nexus Mods asks you to log in, do that first, a free account is enough. ' if 'nexusmods.com' in args[0].lower() else ''   # LINUX89-P19
            self.detail = (f'File {args[1]} of {args[2]}. Download it on the page in your browser. {login}Setup takes it from your '
                           'Downloads folder by itself, then opens the next page.')
        elif kind == 'linux-other':   # LINUX89-P16
            self.detail = (f'The page gave another version of {display_name(args[0])} than Kotor Academy needs. Please report it to us. '
                           '"Skip this file" goes on with the next page.')
        elif kind == 'archive-failed':
            name = display_name(args[0]) if args[0] in self.sizes else '(unknown archive)'
            self.issue = archive_help(name, self.originals)
        elif kind == 'headroom':
            available, budget = args
            self.headroom = f'{available / 1e9:.1f} GB free · {budget / 1e9:.1f} GB needed'
        elif kind == 'left-files':
            self.left_note = (f'{args[0]} file(s) that this update does not change differ from ours on this PC and stay as they '
                              f'are: {args[1]}.')
        elif kind == 'placement-failed':
            self.issue = (f'Setup could not place {args[0]} ({args[1]}). Check free space and the original game folders.'
                          if len(args) >= 2 else 'Setup could not place a game file. Check free space and the original game folders.')
        elif kind == 'cutscenes-unavailable':
            self.cutscene_note = 'Setup will try the original KOTOR II cutscenes.'
        elif kind == 'placed':
            self.installing(args[0])
        elif kind == 'extract':
            self.advance('files', f'Unpacking mod {args[0]} of {args[1]}: {display_name(args[2])}')
        elif kind == 'pack':
            self.advance('files', f'Unpacking Kotor Academy files: part {args[0]} of {args[1]}')
        elif kind == 'backlog':
            self.before_wait = self.phase
            self.phase = 'Compressing files to save space'
        elif kind == 'resume-placement':
            self.phase = self.before_wait
        elif kind == 'mods':
            self.advance('save', 'Restoring your mod choices')

    def installing(self, placed):
        self.placed = max(self.placed, placed)
        title = f'Installing files ({self.placed:,} of {self.pending:,})' if self.pending else 'No files need replacing'
        self.advance('files', title, self.placed, self.pending)
        self.detail = self.headroom

    def engine_line(self, line):
        text = re.sub(r'^\d{2}:\d{2}:\d{2} ', '', line)
        if m := re.fullmatch(r'verified (\d+) of (\d+) files; (\d+) wrong or missing', text):
            self.event('checked', int(m[1]), int(m[2]))
        elif m := re.fullmatch(r'.+: (\d+) files; (\d+) to place, [\d.]+ GB', text):
            self.pending = int(m[2])
            self.advance('check', 'Checking available space', 1, 1)
            self.detail = f'{self.pending:,} files to install'
        elif m := re.fullmatch(r'Pack .+ done; (\d+) files placed, [\d.]+ GB', text):
            self.installing(int(m[1]))
        elif text.startswith('Looking for '):
            self.advance('files', 'Checking your original game files')
        elif text.startswith('Checking ') and text.endswith(' original downloads'):
            self.advance('files', 'Checking downloaded mod archives')
        elif text.startswith('Finishing file compression'):
            self.advance('compress', 'Compressing files to save space')
        elif text.startswith('Compressed '):
            self.advance('compress', 'Finishing file compression', 1, 1)
        elif text.startswith('RESULT COMPLETE | placed '):
            self.advance('finish', 'Checking the install')
        elif text.startswith('Enroll:'):
            self.advance('launch', 'Checking that both games can launch')
        elif m := re.match(r'Launch check (K[12]): READY_\1(?:\s|$)', text):
            self.passed.add(m[1])
            self.advance('launch', 'Checking that both games can launch', len(self.passed), 2)
            self.detail = 'KOTOR ' + ('I' if m[1] == 'K1' else 'II') + ' passed its launch check.'
        elif m := re.fullmatch(r'RESULT READY TO PLAY \| version (v\d+\.\d+\.\d+)', text):
            self.ready, self.target = True, m[1]
            self.advance('save', 'Saving installation details')
        elif m := re.fullmatch(r"Upscaled cutscenes .+ -> the game's original cutscenes are used \((\d+) of \d+\)", text):
            if int(m[1]):
                self.used_retail_cutscenes = True
                self.cutscene_note = 'Setup supplied original cutscenes from KOTOR II.'
        else:
            return False
        return True

    def view(self):
        now = self.clock()
        elapsed, silent = int(now - self.started), int(now - self.last)
        detail = self.detail
        if self.current:
            first, at, received, total, seen = self.samples[self.current]
            if not total or received < total:
                rate = (received - first) / (seen - at) if seen > at and now - seen < 5 else 0
                speed = f'{rate / 1e6:.2f} MB/s' if rate else 'Measuring speed'
                eta = f'about {max(1, round((total - received) / rate))} s left for this file' if rate and total else 'estimating time left'
                detail = f'{received / 1e6:.1f} MB received · {speed} · {eta}'
        for note in filter(None, (self.cutscene_note, self.release_note, self.left_note)):
            detail += ' ' + note
        activity = f'{elapsed} s elapsed'
        if silent >= QUIET_SECONDS:
            activity += f' · No new progress for {silent} s. Setup is still open.'
        return self.phase, detail.strip(), activity

    def result(self, code, message, shortcut, launcher):
        if code == 10:
            return 'Download stopped', 'Choose Resume download to check saved files and continue.', 'download'
        if code == 0:
            self.overall = self.percent = 100
            if self.action == 'verify':
                return 'Verification complete', 'The installed files passed Setup’s check.', None
            if self.ready:
                detail = ('Open Kotor Academy from the Desktop or Start menu.' if shortcut is not False else
                          'Setup could not create a shortcut. Open the launcher from your installation folder.')
                if self.action == 'update':
                    detail = 'Open the existing Kotor Academy shortcut.'
                if shortcut == 'steam':   # LINUX85-P5
                    detail = 'Close Setup, then press Play on the same entry in Steam. From now on it starts Kotor Academy.'
                if self.used_retail_cutscenes:
                    detail += ' ' + self.cutscene_note
                if self.release_note:
                    detail += ' ' + self.release_note
                return f'Done: Kotor Academy {self.target} is ready', detail, None
            return 'Setup finished', 'Check KJA_SETUP_LOG.txt for the result.', None

        # Never echo arbitrary exceptions, archive diagnostics or paths into a status label.
        message = str(message)
        if message.startswith('Not enough free space') or 'Errno 28' in message or 'WinError 112' in message:
            retry = 'update' if self.action == 'update' else 'download' if self.step in ('packs', 'mods') else 'install'
            button = 'repair' if retry == 'install' else retry
            return 'More disk space needed', f'{self.headroom} Free space, then choose Resume {button}.'.strip(), retry
        if message.startswith("Setup's downloader needs Microsoft .NET 9 Desktop Runtime"):   # NET49: was shown as 'Download stopped'
            return ('Microsoft .NET 9 is missing', 'Setup\'s downloader needs Microsoft .NET 9 Desktop Runtime (x64). Get '
                    '".NET Desktop Runtime 9 (x64)" from dotnet.microsoft.com/download/dotnet/9.0, install it, then choose Resume download. '
                    'A newer .NET does not replace .NET 9: they install side by side.', 'download')
        if self.issue and self.step in ('packs', 'mods'):
            return 'Download needs attention', self.issue, 'download'
        if code in (2, 3):
            reason = 'Setup could not register the games' if code == 2 else 'The launch check failed'
            return reason, 'Check KJA_SETUP_LOG.txt, fix the reported issue, then run Finish only.', 'finish'
        if message.startswith('Choose a short install folder'):
            return 'Check the install folder', 'Choose a short folder name using letters, digits, - or _ with no spaces.', None
        if 'already holds a Kotor Academy install' in message:
            return 'An installation already exists', 'Choose the existing Kotor Academy folder inside the selected folder.', None
        if message.startswith('Kotor Academy is not out for the GOG version'):
            return 'Not ready for the GOG version yet', message, None
        if message.startswith('Player mods are applied'):
            return 'Player mods are active', 'Unapply your extra mods before updating Kotor Academy.', None
        if message.startswith(('KJA currently supports English game files.', 'Setup could not check the game language.',
                               'Setup needs the original game folders.', 'Select your English ', 'GOG version. ', 'Linux and SteamOS. ',
                               'The KOTOR II folder is mixed.', 'This install was made from the GOG version',
                               'Some original game files are missing', 'Your KOTOR ', 'Your Jedi Academy ',
                               'The file list is missing.', 'Update stopped. Run Kotor Academy Setup',
                               'Choose Download and install in Kotor Academy Setup', 'Kotor Academy is not installed in that folder.')):
            if not re.search(r'[:\\\r\n]|(?<! )/|/(?! )|[0-9a-fA-F]{12,}|Traceback', message):
                return 'Setup needs attention', message, None
        if self.action == 'verify':
            return ('File check failed', 'Select the original game folders and choose Install / Repair. '
                    'If the check fails again, share KJA_SETUP_LOG.txt with support.', None)
        if self.action == 'update':
            return 'Update stopped', 'Close the game, check KJA_SETUP_LOG.txt, then choose Resume update.', 'update'
        if self.action == 'download' and self.step in ('start', 'packs', 'mods'):
            return 'Download stopped', 'Check your connection and free space, then choose Resume download.', 'download'
        if self.step == 'save':
            return 'Setup could not finish', 'Review your mod choices and KJA_SETUP_LOG.txt before running Install / Repair.', None
        if code == 1:
            return 'Installation incomplete', (self.issue or 'Some required files are missing.') + ' Choose Resume repair.', 'install'
        if 'not found' in message or 'folder' in message.lower():
            return 'Setup could not use a game folder', 'Select each original game folder and a separate install folder, then try again.', None
        if 'PermissionError' in message or 'WinError 5' in message:
            return 'Setup could not write a file', 'Close the game and check folder permissions, then try again.', None
        return f'{self.phase} — Setup stopped', 'Check the selected folders and KJA_SETUP_LOG.txt, then try again.', None
