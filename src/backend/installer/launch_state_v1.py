"""Local identity cache, never proof of authenticity. All callers hold the install lease.

Unchanged = size, mtime_ns, native file ID and volume all equal after a byte read.
Every difference invalidates the old verdict and schedules a complete finish read.
Noncritical changed bytes are read AFTER play, never silently trusted at admission.
"""
import hashlib
import json
import os
from pathlib import Path
import sqlite3
import stat
import time

from installer.common_v1 import Refused, no_links, object_digest, relative, target, read_json, write_json

DAY = 86400


def identity(st):
    return [st.st_size, st.st_mtime_ns, st.st_ino, st.st_dev]


def state_dir(root):
    p = no_links(Path(root) / '.kja/state', writable=True)
    p.mkdir(parents=True, exist_ok=True)
    return p


def snapshot(paths):
    """One scandir per parent; Windows entry.stat includes the native file ID.

    DirEntry.stat on Windows may omit st_ino/st_dev: use os.stat for those fields.
    Reject linked ancestors once per parent, then leaf attributes on each stat.
    """
    if os.name == 'nt' and len(paths) >= 64:
        try:
            from installer.launch_identity_v1 import directory_identities
            return directory_identities(paths)
        except (OSError, Refused, ValueError):
            pass  # per-file stat preserves correctness on unsupported filesystems
    result = {}
    for p in paths:
        parent = p.parent
        if parent in result:
            continue
        try:
            no_links(parent)
            result[parent] = True
        except Refused:
            result[parent] = False
    out = {}
    for p in paths:
        if not result[p.parent]:
            out[p] = None
            continue
        try:
            st = p.lstat()
            if (not stat.S_ISREG(st.st_mode) or st.st_nlink != 1 or
                    getattr(st, 'st_file_attributes', 0) & 0x400):
                out[p] = None
                continue
            out[p] = identity(st)
        except FileNotFoundError:
            out[p] = None
    return out


class VerifiedState:
    def __init__(self, root, rec):
        self.root, self.rec = Path(root), rec
        directory = state_dir(root)
        pointer = directory / 'verified_pointer_v1.json'
        name = 'verified_v1.sqlite'
        try:
            name = read_json(pointer, 8192)['file']
            if len(relative(name)) != 1 or not name.endswith('.sqlite'):
                raise ValueError('Invalid cache pointer')
        except (FileNotFoundError, Refused, ValueError, KeyError, TypeError):
            name = 'verified_v1.sqlite'
        self.path = no_links(directory / name, writable=True)

        def open_db():
            self.db = sqlite3.connect(self.path, timeout=0.5)
            self.db.execute('PRAGMA synchronous=FULL')
            self.db.execute('CREATE TABLE IF NOT EXISTS meta (key TEXT PRIMARY KEY, value TEXT)')
            self.db.execute('CREATE TABLE IF NOT EXISTS files '
                            '(name TEXT PRIMARY KEY, expected TEXT, identity TEXT, actual TEXT)')
        try:
            open_db()
            self.db.execute('SELECT name FROM files LIMIT 1').fetchall()
        except sqlite3.DatabaseError:
            if getattr(self, 'db', None):
                self.db.close()
            # Preserve the corrupt cache intact. It is an optimization, so this
            # is a new empty cache, not Repair and never an assertion of integrity.
            self.path = no_links(directory / ('verified_rebuilt_' + str(time.time_ns()) + '.sqlite'), writable=True)
            open_db()
            write_json(pointer, {'file': self.path.name}, replace=True)
        self.binding = object_digest({k: rec.get(k) for k in
                                     ('root', 'transaction', 'receipt_sha256', 'manifest_sha256')})
        if self.get('binding') == self.binding and self.rows():
            if self.get('entries_seal') != object_digest(self.rows()):
                self.db.close()
                self.path = no_links(directory / ('verified_rebuilt_' + str(time.time_ns()) + '.sqlite'), writable=True)
                open_db()
                write_json(pointer, {'file': self.path.name}, replace=True)
        if self.get('binding') != self.binding:
            self.db.execute('DELETE FROM files')
            self.db.execute('DELETE FROM meta')
            self.set('binding', self.binding)
            self.set('suspect', '1')
        self.hashed = self.bytes = self.unchanged = 0
        self.touched = []
        self.checked = {}

    def get(self, key, default=None):
        r = self.db.execute('SELECT value FROM meta WHERE key=?', (key,)).fetchone()
        return r[0] if r else default

    def set(self, key, value):
        self.db.execute('INSERT OR REPLACE INTO meta VALUES (?,?)', (key, str(value)))

    def catalog(self, rows):
        names = set()
        for row in rows:
            name, sha = row['target'], row['sha256']
            if not name.startswith(('GAME/', 'RUNTIME/')):
                continue  # shell links retain the explicit transaction verifier
            target(self.root, name)  # preserve existing protected-path rules
            if name.casefold() in names:
                raise Refused('Duplicate launch catalog target')
            names.add(name.casefold())
            old = self.db.execute('SELECT expected FROM files WHERE name=?', (name,)).fetchone()
            if old is None or old[0] != sha:
                self.db.execute('INSERT OR REPLACE INTO files VALUES (?,?,NULL,NULL)', (name, sha))
        self.set('catalog_ready', '1')

    def rows(self):
        return list(self.db.execute('SELECT name,expected,identity,actual FROM files ORDER BY name'))

    def scan(self, progress):
        """Metadata only. Return uncertainty, never a success verdict for changed bytes."""
        rows = self.rows()
        # Paths were checked when the bound catalog was written. Validate lexical
        # tokens and linked ancestors again without 20k repeated ancestor walks.
        paths = []
        for name, *_ in rows:
            parts = relative(name)
            base = self.root if parts[0] == 'GAME' else self.root / '.kja/runtime'
            paths.append(base.joinpath(*parts[1:]))
        stats = snapshot(paths)
        changed, mismatch = [], []
        for i, ((name, expected, recorded, actual), p) in enumerate(zip(rows, paths), 1):
            progress.check()
            ident = stats[p]
            if recorded is None or ident is None or json.loads(recorded) != ident:
                changed.append(name)
                self.checked[name] = None
            else:
                self.unchanged += 1
                self.checked[name] = actual
                if actual != expected:
                    mismatch.append(name)
            progress.detail = f'{i}/{len(rows)} file identities checked'
        if changed:
            self.set('suspect', '1')
        self.touched.extend(changed)
        return dict(files=len(rows), unchanged=len(rows)-len(changed), changed=changed,
                    known_different=mismatch, payload_bytes_read=0)

    def file_hash(self, name, p, *, force=False, progress=None):
        before = snapshot([p])[p]
        if before is None:
            self.checked[name] = None
            self.set('suspect', '1')
            return None
        old = self.db.execute('SELECT expected,identity,actual FROM files WHERE name=?', (name,)).fetchone()
        if not force and old and old[1] and json.loads(old[1]) == before:
            self.unchanged += 1
            self.checked[name] = old[2]
            return old[2]
        self.set('suspect', '1')
        h = hashlib.sha256()
        with p.open('rb') as stream:
            if identity(os.fstat(stream.fileno())) != before:
                raise Refused('File changed while opening: ' + name)
            while block := stream.read(1024 * 1024):
                if progress:
                    progress.check()
                    progress.detail = f'{name}: {self.bytes:,} bytes read'
                h.update(block)
                self.bytes += len(block)
            stable = identity(os.fstat(stream.fileno())) == before
        stable = stable and snapshot([p])[p] == before
        value = h.hexdigest() if stable else None
        self.hashed += 1
        if old:
            self.db.execute('UPDATE files SET identity=?,actual=? WHERE name=?',
                            (json.dumps(before) if stable else None, value, name))
        self.checked[name] = value
        return value

    def due(self):
        age = time.time() - float(self.get('full_at', '0'))
        return self.get('suspect') == '1' or not 0 <= age < DAY

    def full(self, progress):
        # Mark due and durably commit BEFORE any cancellable work. Cancellation
        # and power loss must not bless a partially completed full read.
        self.set('suspect', '1')
        self.commit()
        differing = []
        rows = self.rows()
        for i, (name, expected, *_rest) in enumerate(rows, 1):
            progress.check()
            p = target(self.root, name)
            if self.file_hash(name, p, force=True, progress=progress) != expected:
                differing.append(name)
            progress.detail = f'{i}/{len(rows)} files; {self.bytes:,} bytes read'
        self.set('full_at', time.time())
        self.set('suspect', '0')
        self.commit()
        return dict(files=len(rows), bytes=self.bytes, different=differing)

    def commit(self):
        self.set('entries_seal', object_digest(self.rows()))
        self.db.commit()

    def close(self):
        self.commit()
        self.db.close()
