"""Bounded, standard-library KOTOR table readers. No filesystem or game writes."""
from dataclasses import dataclass
import copy
import re
import struct


class FormatError(ValueError):
    pass


def need(ok, message='File is incomplete or has an unsupported layout'):
    if not ok:
        raise FormatError(message)


def unpack(fmt, data, offset):
    need(0 <= offset <= len(data) - struct.calcsize(fmt))
    return struct.unpack_from(fmt, data, offset)


def zstring(data, offset, end=None):
    end = len(data) if end is None else end
    stop = data.find(b'\0', offset, end)
    need(0 <= offset <= stop < end, 'Table string is not terminated')
    return data[offset:stop].decode('cp1252'), stop + 1


@dataclass
class TwoDA:
    columns: list
    labels: list
    rows: list
    default: str = '****'

    def column(self, name):
        names = [c.casefold() for c in self.columns]
        return names.index(name.casefold())

    def cell(self, row, column):
        return self.rows[row][self.column(column)]


def read_2da(data):
    if data.startswith(b'2DA V2.b\n'):
        pos = data.find(b'\0', 9)
        need(pos >= 9)
        columns = data[9:pos].decode('cp1252').split('\t')
        if columns and not columns[-1]:
            columns.pop()
        count, = unpack('<I', data, pos + 1)
        need(0 < len(columns) <= 512 and count <= 100000)
        pos += 5
        labels = []
        for _ in range(count):
            end = data.find(b'\t', pos)
            need(pos <= end < pos + 512)
            labels.append(data[pos:end].decode('cp1252'))
            pos = end + 1
        cells = count * len(columns)
        need(cells <= 12000000)
        need(pos + cells * 2 + 2 <= len(data))
        offsets = struct.unpack_from('<' + str(cells) + 'H', data, pos)
        pos += cells * 2
        length, = unpack('<H', data, pos)
        pos += 2
        need(pos + length <= len(data))
        strings = {}
        for offset in set(offsets):
            need(offset < length)
            strings[offset] = zstring(data, pos + offset, pos + length)[0] or '****'
        values = [strings[o] for o in offsets]
        result = TwoDA(columns, labels, [values[n:n + len(columns)] for n in range(0, cells, len(columns))])
    else:
        text = data.decode('cp1252').splitlines()
        need(text and text[0].strip() == '2DA V2.0', 'Expected 2DA V2.b or 2DA V2.0')
        lines = [s.strip() for s in text[1:] if s.strip() and not s.lstrip().startswith('//')]
        default = '****'
        if lines and lines[0].lower().startswith('default:'):
            default = lines.pop(0).split(':', 1)[1].strip() or '****'
        need(bool(lines))
        def tokens(line):
            return [a if quoted else b for a, b, quoted in
                    ((m.group(1), m.group(2), m.group(1) is not None)
                     for m in re.finditer(r'"([^"\r\n]*)"|(\S+)', line))]
        columns = tokens(lines.pop(0))
        need(0 < len(columns) <= 512 and len(lines) <= 100000)
        labels, rows = [], []
        for line in lines:
            cells = tokens(line)
            need(len(cells) <= len(columns) + 1)
            labels.append(cells[0])
            rows.append((cells[1:] + [default] * len(columns))[:len(columns)])
        result = TwoDA(columns, labels, rows, default)
    need(len(set(c.casefold() for c in result.columns)) == len(result.columns), 'Duplicate table columns')
    need(len(set(result.labels)) == len(result.labels), 'Duplicate table row labels')
    return result


def write_2da(table, binary=True):
    need(len(table.labels) == len(table.rows))
    need(all(len(r) == len(table.columns) for r in table.rows))
    if not binary:
        def quote(s):
            need('"' not in s and '\n' not in s and '\r' not in s)
            return '"' + s + '"' if not s or any(c.isspace() for c in s) else s
        lines = ['2DA V2.0', '', '\t' + '\t'.join(map(quote, table.columns))]
        lines += [quote(label) + '\t' + '\t'.join(map(quote, row)) for label, row in zip(table.labels, table.rows)]
        return ('\n'.join(lines) + '\n').encode('cp1252')
    pool, locations, offsets = bytearray(), {}, []
    values = {('' if v == '****' else v) for row in table.rows for v in row}
    # The retail binary format permits offsets into suffixes of other strings.
    # Preserve that compression: otherwise the real 21k-row appearance table overflows uint16.
    for value in sorted(values, key=lambda v: (-len(v), v)):
        need('\0' not in value)
        encoded = value.encode('cp1252') + b'\0'
        offset = pool.find(encoded)
        if offset < 0:
            offset = len(pool)
            pool.extend(encoded)
        locations[value] = offset
    for row in table.rows:
        offsets.extend(locations['' if v == '****' else v] for v in row)
    need(len(pool) <= 65535, 'Merged table needs text format: binary string pool is full')
    return (b'2DA V2.b\n' + ('\t'.join(table.columns) + '\t').encode('cp1252') + b'\0' +
            struct.pack('<I', len(table.rows)) + ''.join(x + '\t' for x in table.labels).encode('cp1252') +
            struct.pack('<' + str(len(offsets)) + 'H', *offsets) + struct.pack('<H', len(pool)) + pool)


@dataclass
class TlkEntry:
    prefix: bytes
    text: bytes
    sound_length: bytes


@dataclass
class Tlk:
    language: int
    entries: list


def read_tlk(data):
    need(data[:8] == b'TLK V3.0', 'Expected TLK V3.0')
    language, count, offset = unpack('<III', data, 8)
    need(count <= 1000000 and 20 + 40 * count <= offset <= len(data))
    entries = []
    for i in range(count):
        pos = 20 + i * 40
        start, length = unpack('<II', data, pos + 28)
        need(offset + start + length <= len(data))
        entries.append(TlkEntry(data[pos:pos + 28], data[offset + start:offset + start + length], data[pos + 36:pos + 40]))
    return Tlk(language, entries)


def write_tlk(tlk):
    index, pool = bytearray(), bytearray()
    for e in tlk.entries:
        need(len(e.prefix) == 28 and len(e.sound_length) == 4)
        index.extend(e.prefix + struct.pack('<II', len(pool), len(e.text)) + e.sound_length)
        pool.extend(e.text)
    return b'TLK V3.0' + struct.pack('<III', tlk.language, len(tlk.entries), 20 + len(index)) + index + pool


@dataclass
class GffStruct:
    type_id: int
    fields: dict


def read_gff(data):
    need(data[4:8] == b'V3.2' and len(data) >= 56, 'Expected GFF V3.2')
    so, sc, fo, fc, lo, lc, do, ds, io, ins, lio, lis = unpack('<12I', data, 8)
    need(sc <= 100000 and fc <= 1000000 and lc <= 100000)
    for off, size in ((so, sc * 12), (fo, fc * 12), (lo, lc * 16), (do, ds), (io, ins), (lio, lis)):
        need(56 <= off <= off + size <= len(data))
    active = set()
    def node(idx, depth=0):
        need(depth < 64 and idx < sc and idx not in active, 'Invalid or cyclic GFF structure')
        active.add(idx)
        typ, offset, count = unpack('<III', data, so + idx * 12)
        need(count <= fc)
        ids = [] if count == 0 else [offset] if count == 1 else list(unpack('<' + str(count) + 'I', data, io + offset))
        fields = {}
        for field in ids:
            need(field < fc)
            kind, label, value = unpack('<III', data, fo + field * 12)
            need(label < lc)
            name = data[lo + label * 16:lo + (label + 1) * 16].split(b'\0')[0].decode('cp1252')
            need(name not in fields)
            if kind == 14:
                val = node(value, depth + 1)
            elif kind == 15:
                count2, = unpack('<I', data, lio + value)
                need(value + 4 + count2 * 4 <= lis)
                val = [node(i, depth + 1) for i in unpack('<' + str(count2) + 'I', data, lio + value + 4)]
            elif kind in (0, 1, 2, 3, 4, 5, 8):
                val = struct.pack('<I', value)
            else:
                pos = do + value
                if kind in (6, 7, 9):
                    size = 8
                elif kind in (16, 17):
                    size = 16 if kind == 16 else 12
                elif kind in (10, 12, 13):
                    size = 4 + unpack('<I', data, pos)[0]
                elif kind == 11:
                    need(pos < len(data))
                    size = 1 + data[pos]
                else:
                    raise FormatError('Unsupported GFF field type')
                need(value + size <= ds)
                val = data[pos:pos + size]
            fields[name] = (kind, val)
        active.remove(idx)
        return GffStruct(typ, fields)
    return data[:4], node(0)


def write_gff(filetype, root):
    structs, fields, labels, payload, indices, lists = [], [], [], bytearray(), bytearray(), bytearray()
    def node(n):
        idx = len(structs)
        structs.append(None)
        ids = []
        for name, (kind, val) in n.fields.items():
            if name not in labels:
                labels.append(name)
            if kind == 14:
                value = node(val)
            elif kind == 15:
                members = [node(v) for v in val]
                value = len(lists)
                lists.extend(struct.pack('<I', len(members)) + struct.pack('<' + str(len(members)) + 'I', *members))
            elif kind in (0, 1, 2, 3, 4, 5, 8):
                value, = unpack('<I', val, 0)
            else:
                value = len(payload)
                payload.extend(val)
            ids.append(len(fields))
            fields.append((kind, labels.index(name), value))
        offset = ids[0] if len(ids) == 1 else len(indices)
        if len(ids) > 1:
            indices.extend(struct.pack('<' + str(len(ids)) + 'I', *ids))
        structs[idx] = (n.type_id, offset, len(ids))
        return idx
    node(root)
    sb = b''.join(struct.pack('<III', *s) for s in structs)
    fb = b''.join(struct.pack('<III', *f) for f in fields)
    lb = b''.join(s.encode('cp1252').ljust(16, b'\0') for s in labels)
    need(all(len(s.encode('cp1252')) <= 16 for s in labels))
    so, fo = 56, 56 + len(sb)
    lo, do = fo + len(fb), fo + len(fb) + len(lb)
    io, lio = do + len(payload), do + len(payload) + len(indices)
    return filetype + b'V3.2' + struct.pack('<12I', so, len(structs), fo, len(fields), lo, len(labels), do, len(payload), io, len(indices), lio, len(lists)) + sb + fb + lb + payload + indices + lists


def gff_key(n):
    for name in ('Tag', 'ID'):
        if name in n.fields:
            return name, n.fields[name]
    return None


def journal_merge(player, required):
    """Overlay required keyed quests/entries, retaining all unrequired fields and keys."""
    out = copy.deepcopy(player)
    for name, (kind, val) in required.fields.items():
        if kind == 15:
            oldkind, old = out.fields.get(name, (15, []))
            need(oldkind == 15)
            old = copy.deepcopy(old)
            for member in val:
                key = gff_key(member)
                need(key is not None, 'Journal list needs stable Tag or ID keys')
                matches = [i for i, m in enumerate(old) if gff_key(m) == key]
                need(len(matches) <= 1, 'Journal contains duplicate keys')
                if matches:
                    old[matches[0]] = journal_merge(old[matches[0]], member)
                else:
                    old.append(copy.deepcopy(member))
            out.fields[name] = (15, old)
        elif kind == 14:
            out.fields[name] = (14, journal_merge(out.fields.get(name, (14, GffStruct(val.type_id, {})))[1], val))
        else:
            out.fields[name] = copy.deepcopy((kind, val))
    return out
