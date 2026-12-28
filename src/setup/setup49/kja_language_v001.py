"""Read-only language admission for paired Setup operations. Never infer language from Windows."""
import json
import re
from pathlib import Path


GAMES = (('k1', 'KOTOR I', '32370', 'k1game'), ('k2', 'KOTOR II', '208580', 'game'))
LANGUAGES = ('English', 'French', 'German', 'Italian', 'Spanish', 'Polish')
CODES = dict(zip(('en', 'fr', 'de', 'it', 'es', 'pl'), LANGUAGES))
UNKNOWN = 'an unknown language'


def store_language(value):
    key = value.strip().casefold().replace('_', '-').split('-')[0]
    return CODES.get(key) or next((s for s in LANGUAGES if s.casefold() == key), UNKNOWN)


def language(root, app):
    with (root / 'dialog.tlk').open('rb') as f:
        header = f.read(20)
    if len(header) != 20 or header[:8] != b'TLK V3.0':
        return UNKNOWN
    number = int.from_bytes(header[8:12], 'little')
    if number:
        return LANGUAGES[number] if number < len(LANGUAGES) else UNKNOWN
    if not app:
        return None
    # A store switch may be pending while the previous English TLK is still present.
    steam = root.parent.parent
    if steam.name.casefold() == 'steamapps':
        try:
            raw = (steam / f'appmanifest_{app}.acf').read_text(encoding='utf-8-sig')
        except FileNotFoundError:
            pass
        else:
            for block in re.findall(r'"UserConfig"\s*\{([^{}]*)\}', raw, re.I):
                for value in re.findall(r'"language"\s*"([^"]*)"', block, re.I):
                    name = store_language(value)
                    if name != 'English':
                        return name
    for info in root.glob('goggame-*.info'):
        doc = json.loads(info.read_text(encoding='utf-8-sig'))
        if 'language' in doc:
            name = store_language(doc['language'])
            if name != 'English':
                return name
    return None


def problem(dest, k1=None, k2=None, *, update=False):
    """Updates consume the recorded sources even if the Setup picker is empty."""
    dest = Path(dest)
    try:
        try:
            saved = json.loads((dest / '.kja-setup/selection.json').read_text(encoding='utf-8-sig'))
        except FileNotFoundError:
            if update:
                return 'Setup needs the original game folders. Select both English games in Setup and choose Install / Repair.'
            saved = {}
        for (key, game, app, host), selected in zip(GAMES, (k1, k2)):
            source = saved.get(key)
            if update and not source:
                return f'Select your English {game} folder in Setup and choose Install / Repair before updating.'
            for folder in dict.fromkeys((selected, source)):
                if folder:
                    try:
                        name = language(Path(folder), app)
                    except FileNotFoundError:
                        if selected and folder != selected and not update:
                            continue  # Repair can rebind a moved retail directory.
                        raise
                    if name:
                        return (f'KJA currently supports English game files. Your {game} is set to {name}. '
                                'Switch the game to English in Steam or GOG, let it update, then run Setup again.')
            try:
                name = language(dest / host, None)
            except FileNotFoundError:
                continue  # Fresh install, or a missing file to repair from verified English sources.
            if name:
                return (f'KJA currently supports English game files. The installed {game} copy uses {name}. '
                        'Keep this copy and run Setup in a new folder with English game files.')
    except (OSError, ValueError, TypeError, AttributeError, RecursionError):
        return ('Setup could not check the game language. Verify both English games in Steam or GOG, '
                'then select their original folders in Setup.')
    return None


def require(dest, k1=None, k2=None, *, update=False):
    message = problem(dest, k1, k2, update=update)
    if message:
        raise SystemExit(message)
