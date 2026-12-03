"""Read-only SWTOR presence check. Never imports, copies or launches game data."""
import os
from pathlib import Path
import re

from installer.common_v1 import Refused, no_links
from installer import profile_v1

REQUIRED_MESSAGE = 'Kotor Academy requires Star Wars: The Old Republic to be installed on this PC'
MIN_CLIENT_BYTES = 1024 * 1024
MIN_ARCHIVE_BYTES = 1024 * 1024
MIN_ARCHIVES = 3
MIN_TOTAL_BYTES = 64 * 1024 * 1024
UNINSTALL_KEY = r'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall'


def registry_folders():
    """Only uninstall DisplayName/InstallLocation, both users and registry views."""
    found = []
    if os.name != 'nt':
        return found
    import winreg
    for hive in (winreg.HKEY_LOCAL_MACHINE, winreg.HKEY_CURRENT_USER):
        for view in (winreg.KEY_WOW64_32KEY, winreg.KEY_WOW64_64KEY):
            try:
                with winreg.OpenKey(hive, UNINSTALL_KEY, 0, winreg.KEY_READ | view) as parent:
                    count = winreg.QueryInfoKey(parent)[0]
                    if count > 4096:
                        continue
                    for number in range(count):
                        try:
                            key = winreg.EnumKey(parent, number)
                            with winreg.OpenKey(parent, key) as entry:
                                title = winreg.QueryValueEx(entry, 'DisplayName')[0]
                                if not isinstance(title, str):
                                    continue
                                normalized = re.sub(r'[^a-z0-9]', '', title.casefold())
                                if normalized != 'starwarstheoldrepublic':
                                    continue
                                folder = winreg.QueryValueEx(entry, 'InstallLocation')[0]
                                if isinstance(folder, str) and folder.strip():
                                    found.append(Path(folder.strip().strip('"')))
                        except OSError:
                            continue
            except OSError:
                continue
    return found


def inspect(folder):
    """Patch-tolerant structure/size check; no version, hash or entitlement claim."""
    folder = no_links(folder).resolve()
    if not folder.is_dir():
        raise Refused('SWTOR folder is missing')
    client = no_links(folder / 'swtor/retailclient/swtor.exe')
    if not client.is_file() or client.stat().st_size < MIN_CLIENT_BYTES:
        raise Refused('SWTOR client is missing or incomplete: swtor/retailclient/swtor.exe')
    if profile_v1.pe_machine(client) not in (0x14c, 0x8664):
        raise Refused('SWTOR client is not an x86/x64 PE')
    # A relocated (junctioned) Assets folder is still an installed game: resolve it for this read-only check.
    assets = Path(os.path.realpath(folder / 'Assets'))
    count, total = 0, 0
    if assets.is_dir():
        for path in assets.glob('swtor_main_*.tor'):
            if path.is_file() and path.stat().st_size >= MIN_ARCHIVE_BYTES:
                count += 1
                total += path.stat().st_size
                if count >= MIN_ARCHIVES and total >= MIN_TOTAL_BYTES:
                    return {'path': str(folder), 'check': 'swtor-presence-v1',
                            'qualifying_archives_seen': count, 'archive_bytes_seen': total,
                            'entitlement_verified': False}
    raise Refused('SWTOR game archives are missing or incomplete: need at least three '
                  'Assets/swtor_main_*.tor files of at least 1 MiB each, totaling at least 64 MiB')


def require_installation(folder=None, steam_roots=None):
    # An explicit user choice is authoritative. Invalid choices must not silently
    # pass by falling back to another installation.
    candidates = [(folder, 'selected folder')] if folder is not None else []
    diagnostics = []
    if folder is None:
        try:
            candidates.extend((r['path'], 'Steam app 1286830') for r in
                              profile_v1.discover(steam_roots, appids=('1286830',)))
        except (OSError, ValueError, TypeError, Refused) as e:
            diagnostics.append('Steam discovery: ' + str(e))
        candidates.extend((p, 'uninstall registry InstallLocation') for p in registry_folders())
    seen = set()
    for path, source in candidates:
        if str(path).casefold() in seen:
            continue
        seen.add(str(path).casefold())
        try:
            return inspect(path) | {'discovered_via': source}
        except (OSError, ValueError, Refused) as e:
            diagnostics.append(str(e))
    detail = '; '.join(diagnostics[:4])
    raise Refused(REQUIRED_MESSAGE + '. Install/repair SWTOR or select its install root with --swtor.'
                  + (' ' + detail if detail else ''))
