"""Receipt-derived compatibility contracts and minimal table overlays."""
import base64
import copy

from installer.modscan_formats_v1 import (FormatError, GffStruct, journal_merge, read_2da,
    read_gff, read_tlk, write_2da, write_gff, write_tlk)

# Source observations, not a claim of complete script/content closure. See the census.
DEPENDENCIES = {
    'appearance.2da': {'columns': ['label', 'race', 'modela', 'modeltype', 'hitradius', 'normalhead', 'backuphead']},
    'heads.2da': {'columns': ['head']},
    'portraits.2da': {'columns': ['baseresref', 'forpc']},
    'feat.2da': {'columns': ['label'], 'rows': [56, 57, 125, 201, 234, 235],
                 'labels': ['KJA_ACROBATICS', 'KJA_ACROBATICS_ADVANCED', 'KJA_ACROBATIC_STRIKES']},
    'spells.2da': {'columns': ['label', 'impactscript', 'iconresref', 'range', 'forcepoints', 'castanim', 'projmodel'],
                   'rows': [4, 8, 34, 37, 49, *range(87, 96), 159, 160, 161, 181, 186, 187, 200, *range(246, 257), 271, 272, 273]},
    'globalcat.2da': {'columns': ['name', 'type']},
    'visualeffects.2da': {'columns': ['label'], 'row_labels': ['4003', '4023', '4024', '4032', '4033', '9250']},
    'soundset.2da': {'columns': ['label']},
    'baseitems.2da': {'columns': ['label', 'weaponwield', 'weapontype', 'ammunitiontype', 'stacking'], 'rows': [1, 88]},
    'ammunitiontypes.2da': {'columns': ['label', 'model0', 'model1'], 'rows': [1]},
    'animations.2da': {'columns': ['name', 'looping', 'pause'], 'rows': [461]},
    'classes.2da': {'columns': ['label'], 'rows': [3, 4, 5]},
    'ranges.2da': {'columns': ['label', 'range'], 'rows': [19]},
    'skills.2da': {'columns': ['label', 'untrained'], 'rows': [2]},
    'keymap.2da': {'columns': ['label'], 'rows': [42]},
    'autobalance.2da': {'columns': ['vpmult'], 'rows': list(range(10))},
    'camerastyle.2da': {'columns': ['distance', 'pitch', 'height', 'viewangle'], 'fallback': 'embedded camera styles'},
}

MENU_GUIS = {'mainmenu8x6_p.gui', 'mainmenu_p.gui', 'mainmenu10x7_p.gui', 'mainmenu12x9_p.gui', 'mainmenu16x12_p.gui'}


def gui_differences(name, data):
    _, root = read_gff(data)
    found = {}
    def visit(node):
        fields = {n.casefold(): v for n, v in node.fields.items()}
        if 'tag' in fields and 'id' in fields:
            kind, value = fields['tag']
            if kind == 10:
                tag = value[4:].decode('cp1252')
                found[tag] = int.from_bytes(fields['id'][1], 'little')
        for kind, value in node.fields.values():
            if kind == 14:
                visit(value)
            elif kind == 15:
                for n in value:
                    visit(n)
    visit(root)
    small, standard = name == 'mainmenu8x6_p.gui', name == 'mainmenu_p.gui'
    expected = {'BTN_EG_K1': 16 if small else 15, 'BTN_EG_K2': 17 if small else 16,
                'BTN_NEWGAME': 6 if small else 7, 'BTN_LOADGAME': 5 if small else 6,
                'BTN_OPTIONS': 9 if small or standard else 10, 'BTN_MOVIES': 7 if small else 8,
                'BTN_EG_REPORT': 15 if small else 14, 'BTN_EXIT': 12 if small else 13}
    return [tag for tag, value in expected.items() if found.get(tag) != value]


def b64(data):
    return base64.b64encode(data).decode('ascii')


def unb64(text):
    return base64.b64decode(text, validate=True)


def build_contract(name, installed, original=None, extra=None):
    """Run on verified install/update bytes, never trust a changed player's file as KJA's contract."""
    extra = extra or {}
    name = name.casefold()
    if name.endswith('.2da'):
        table = read_2da(installed)
        before = read_2da(original) if original else None
        before_cols = {c.casefold(): i for i, c in enumerate(before.columns)} if before else {}
        dep = DEPENDENCIES.get(name, {})
        rows = {}
        owned_columns = [c for c in table.columns if c.casefold() not in before_cols]
        for i, row in enumerate(table.rows):
            cells = {}
            for c, value in zip(table.columns, row):
                if before is None or i >= len(before.rows) or c in owned_columns:
                    cells[c] = value
                else:
                    col = before_cols.get(c.casefold())
                    old = before.rows[i][col] if col is not None else None
                    if old != value:
                        cells[c] = value
            if cells:
                rows[str(i)] = {'label': table.labels[i], 'cells': cells}
        cols = {x.casefold(): x for x in table.columns}
        indices = set(dep.get('rows', [])) | set(extra.get('rows', []))
        for i, row in enumerate(table.rows):
            if table.labels[i] in dep.get('row_labels', []):
                indices.add(i)
            if 'label' in cols and row[table.column('label')].casefold() in [x.casefold() for x in dep.get('labels', [])]:
                indices.add(i)
            if name == 'globalcat.2da' and 'name' in cols and row[table.column('name')].casefold().startswith('kja_'):
                indices.add(i)
        for i in indices:
            if 0 <= i < len(table.rows):
                r = rows.setdefault(str(i), {'label': table.labels[i], 'cells': {}})
                for c in dep.get('columns', []) + extra.get('columns', []):
                    if c.casefold() in cols:
                        r['cells'][cols[c.casefold()]] = table.cell(i, c)
        return {'kind': '2da', 'rows': rows, 'columns': owned_columns,
                'basis': 'original-diff+source-selectors' if before else 'conservative-no-original',
                'coverage': 'Source selectors and owned deltas; external script/content closure needs release review.'}
    if name.endswith('.tlk'):
        table = read_tlk(installed)
        before = read_tlk(original) if original else None
        required = set(extra.get('strrefs', []))
        required |= {i for i, e in enumerate(table.entries) if before is None or i >= len(before.entries) or before.entries[i] != e}
        return {'kind': 'tlk', 'language': table.language,
                'entries': {str(i): [b64(table.entries[i].prefix), b64(table.entries[i].text), b64(table.entries[i].sound_length)]
                            for i in sorted(required) if 0 <= i < len(table.entries)}}
    if name.endswith('.jrl'):
        filetype, installed_root = read_gff(installed)
        if original:
            _, original_root = read_gff(original)
            original_cats = original_root.fields.get('Categories', (15, []))[1]
            from installer.modscan_formats_v1 import gff_key
            installed_cats = installed_root.fields.get('Categories', (15, []))[1]
            cats = [c for c in installed_cats if not any(gff_key(c) == gff_key(o) and c == o for o in original_cats)]
            required = GffStruct(installed_root.type_id, {'Categories': (15, cats)})
        else:
            required = installed_root
        return {'kind': 'jrl', 'required': b64(write_gff(filetype, required))}
    raise FormatError('No shared-file parser for this path')


def differences(contract, data, limit=6):
    diffs = []
    def add(text):
        if len(diffs) < limit:
            diffs.append(text)
    if contract['kind'] == '2da':
        table = read_2da(data)
        cols = {c.casefold() for c in table.columns}
        for c in contract['columns']:
            if c.casefold() not in cols:
                add('missing column ' + c)
        for idx, r in contract['rows'].items():
            i = int(idx)
            if i >= len(table.rows):
                add('missing row ' + idx)
                continue
            if table.labels[i] != r['label']:
                add('row ' + idx + ' moved (label ' + r['label'] + ')')
            for c, value in r['cells'].items():
                if c.casefold() not in cols:
                    add('missing column ' + c)
                elif table.cell(i, c) != value:
                    add('row ' + idx + ', ' + c + ': expected ' + value[:48])
            if len(diffs) >= limit:
                break
    elif contract['kind'] == 'tlk':
        table = read_tlk(data)
        if table.language != contract['language']:
            add('dialogue language changed')
        for idx, expected in contract['entries'].items():
            i = int(idx)
            if i >= len(table.entries):
                add('missing string ' + idx)
            else:
                e = table.entries[i]
                if [b64(e.prefix), b64(e.text), b64(e.sound_length)] != expected:
                    add('string ' + idx + ' changed')
            if len(diffs) >= limit:
                break
    elif contract['kind'] == 'jrl':
        _, player = read_gff(data)
        _, required = read_gff(unb64(contract['required']))
        if journal_merge(player, required) != player:
            add('Kotor Academy quest or journal entry changed')
    return diffs


def merge_needed(contract, data):
    """Pure preview; no game writes. Fixed-index occupied rows are never silently displaced."""
    if contract['kind'] == '2da':
        table = read_2da(data)
        # A renumbering patch can keep numeric row labels while shifting the data.
        # Detect displaced semantic identities before restoring any indexed cell.
        identities = {}
        for col in ('label', 'head', 'baseresref', 'name'):
            if col in {c.casefold() for c in table.columns}:
                ci = table.column(col)
                lookup = {}
                for n, row in enumerate(table.rows):
                    lookup.setdefault(row[ci], []).append(n)
                identities[col] = lookup
        for idx, required in contract['rows'].items():
            for c, value in required['cells'].items():
                matches = identities.get(c.casefold(), {}).get(value, [])
                if value not in ('', '****') and matches and int(idx) not in matches:
                    raise FormatError('Rows moved. A safe automatic merge cannot renumber saved characters.')
        for idx, required in contract['rows'].items():
            i = int(idx)
            if i < len(table.rows) and table.labels[i] != required['label']:
                raise FormatError('Rows moved. A safe automatic merge cannot renumber saved characters.')
            for c in required['cells']:
                if c.casefold() not in {x.casefold() for x in table.columns}:
                    table.columns.append(c)
                    for row in table.rows:
                        row.append('****')
        # Never insert: appending missing tail rows preserves every existing ordinal.
        for idx, required in sorted(contract['rows'].items(), key=lambda x: int(x[0])):
            i = int(idx)
            while len(table.rows) <= i:
                label = str(len(table.rows))
                if label in table.labels:
                    raise FormatError('Row labels collide. Review this merge manually.')
                table.labels.append(label)
                table.rows.append(['****'] * len(table.columns))
            table.labels[i] = required['label']
            for c, value in required['cells'].items():
                table.rows[i][table.column(c)] = value
        try:
            result = write_2da(table)
        except FormatError as e:
            if 'string pool is full' not in str(e):
                raise
            result = write_2da(table, binary=False)
    elif contract['kind'] == 'tlk':
        from installer.modscan_formats_v1 import TlkEntry
        table = read_tlk(data)
        if table.language != contract['language']:
            raise FormatError('Keep the selected dialogue language; this merge needs review.')
        locations = {}
        for n, e in enumerate(table.entries):
            locations.setdefault((e.prefix, e.text, e.sound_length), []).append(n)
        for idx, value in contract['entries'].items():
            matches = locations.get(tuple(unb64(x) for x in value), [])
            if matches and int(idx) not in matches:
                raise FormatError('Strings moved. A safe automatic merge cannot renumber dialogue in saves.')
        for idx, value in sorted(contract['entries'].items(), key=lambda x: int(x[0])):
            i = int(idx)
            while len(table.entries) <= i:
                table.entries.append(TlkEntry(bytes(28), b'', bytes(4)))
            table.entries[i] = TlkEntry(*(unb64(x) for x in value))
        result = write_tlk(table)
    else:
        typ, player = read_gff(data)
        _, required = read_gff(unb64(contract['required']))
        result = write_gff(typ, journal_merge(player, required))
    if differences(contract, result):
        raise FormatError('Merge preview still has a conflict')
    return result
