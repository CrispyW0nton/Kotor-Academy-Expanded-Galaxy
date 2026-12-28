"""Conservative three-way merges for KOTOR loose resources."""
from __future__ import annotations

import math
import re
import stat
import struct
from dataclasses import dataclass, field
from pathlib import Path, PurePosixPath

from pykotor.extract.chitin import Chitin
from pykotor.resource.formats.gff import GFF, GFFFieldType, GFFList, GFFStruct, bytes_gff, read_gff
from pykotor.resource.formats.key import read_key
from pykotor.resource.formats.ssf import SSFSound, read_ssf
from pykotor.resource.formats.tlk import read_tlk
from pykotor.resource.formats.twoda import TwoDA, bytes_2da, read_2da
from pykotor.resource.type import ResourceType


K2 = "KOTOR II retail"
K1 = "KOTOR I retail"
# Row indices can be referenced by other resources. No table has proven safe to renumber.
LABEL_KEYED = frozenset()
BINARY_2DA = b"2DA V2.b"
TEXT_2DA = b"2DA V2.0"
MISSING = object()
TOKEN = re.compile(r'"(?:[^"]|"")*"|[^\s"]+')
TLK_HEADER = struct.Struct("<8sIII")
TLK_ENTRY = struct.Struct("<28sII4s")


@dataclass
class MergeResult:
    status: str
    data: bytes | None = None
    base_used: str | None = None
    cells_changed: int = 0
    rows_added: int = 0
    columns_added: int = 0
    conflicts: list[dict] = field(default_factory=list)
    reason: str = ""

    @classmethod
    def held(cls, reason, base_used=None, conflicts=None):
        return cls("held", base_used=base_used, conflicts=conflicts or [], reason=reason)


def _choice(base, ours, theirs, row, column, conflicts, evidence=lambda value: value):
    if theirs == base or ours == theirs:
        return ours
    if ours == base:
        return theirs
    conflicts.append({"row": row, "column": column, "base": evidence(base),
                      "ours": evidence(ours), "theirs": evidence(theirs)})
    return ours


def _ordered(bases):
    return sorted(bases, key=lambda candidate: candidate[0] != K2)


def _finished(label, output, ours, theirs, cells=0, rows=0, columns=0):
    if output == ours:
        return MergeResult("same_as_ours", ours, label)
    status = "same_as_theirs" if output == theirs else "merged"
    return MergeResult(status, output, label, cells, rows, columns)


@dataclass
class Table:
    columns: list[str]
    labels: list[str]
    rows: list[list[str]]
    encoding: str | None = None
    default: str = ""
    positions: dict[str, int] = field(init=False)

    def __post_init__(self):
        self.positions = {name.casefold(): i for i, name in enumerate(self.columns)}
        if not self.columns or len(self.positions) != len(self.columns) or any(not name for name in self.columns):
            raise ValueError("2DA has empty or duplicate column names")


def _cell(value):
    return "" if value == "****" else value


def _tokens(line):
    if '"' not in line:
        return line.split()
    values = []
    end = 0
    for token in TOKEN.finditer(line):
        gap = line[end:token.start()]
        if (gap and not gap.isspace()) or (values and not gap):
            raise ValueError("malformed quoted 2DA token")
        value = token.group()
        values.append(value[1:-1].replace('""', '"') if value.startswith('"') else value)
        end = token.end()
    if line[end:].strip():
        raise ValueError("unterminated 2DA token")
    return values


def _read_text(data):
    encoding = "utf-8-sig" if data.startswith(b"\xef\xbb\xbf") else "utf-8"
    try:
        document = data.decode(encoding)
    except UnicodeDecodeError:
        if encoding == "utf-8-sig":
            raise
        encoding = "cp1252"
        document = data.decode(encoding)
    if "\0" in document:
        raise ValueError("NUL in text 2DA")
    # Split on physical lines. splitlines() would also split valid in-cell NEL.
    lines = iter(line.strip(" \t\r") for line in document.split("\n"))
    if next(lines) != TEXT_2DA.decode("ascii"):
        raise ValueError("unsupported text 2DA header")
    nonblank = (line for line in lines if line)
    header = next(nonblank, "")
    default = ""
    if header[:8].casefold() == "default:":
        tokens = _tokens(header[8:])
        if len(tokens) != 1:
            raise ValueError("invalid 2DA DEFAULT value")
        default = _cell(tokens[0])
        header = next(nonblank, "")
    columns = _tokens(header)
    labels, rows = [], []
    for index, line in enumerate(nonblank):
        values = _tokens(line)
        if not values or len(values) > len(columns) + 1:
            raise ValueError(f"invalid 2DA row {index}")
        labels.append(values[0])
        row = [_cell(value) for value in values[1:]]
        row.extend([default] * (len(columns) - len(row)))
        rows.append(row)
    return Table(columns, labels, rows, encoding, default)


def _read_binary_2da(data):
    if not data.startswith(BINARY_2DA + b"\n"):
        raise ValueError("unsupported binary 2DA header")
    end = data.index(b"\0", 9)
    headers = data[9:end].split(b"\t")
    if len(headers) < 2 or headers[-1] or not all(headers[:-1]):
        raise ValueError("invalid binary 2DA column headers")
    count = struct.unpack_from("<I", data, end + 1)[0]
    cursor = end + 5
    if cursor + count * (1 + 2 * (len(headers) - 1)) + 2 > len(data):
        raise ValueError("truncated binary 2DA rows")
    for _ in range(count):
        cursor = data.index(b"\t", cursor) + 1
    pool_start = cursor + count * (len(headers) - 1) * 2 + 2
    declared_size = struct.unpack_from("<H", data, pool_start - 2)[0]
    pool_size = len(data) - pool_start
    # Multiple shipped V2.b writers put zero in this field. The cell offsets
    # still address the NUL-terminated pool following it.
    if not 0 <= pool_size <= 65535 or declared_size not in (0, pool_size):
        raise ValueError("invalid binary 2DA string pool")
    offsets = struct.iter_unpack("<H", memoryview(data)[cursor:pool_start - 2])
    if any(offset >= pool_size or data.find(b"\0", pool_start + offset) < 0 for (offset,) in offsets):
        raise ValueError("invalid binary 2DA cell offset")
    table = read_2da(data)
    columns = table.get_headers()
    if len(columns) != len(headers) - 1:
        raise ValueError("duplicate binary 2DA column")
    return Table(columns, table.get_labels(),
                 [[_cell(row.get_string(column)) for column in columns] for row in table])


def read_table(data):
    """Read a binary or text table as positional rows and case-folded column indices."""
    if data.startswith((TEXT_2DA, b"\xef\xbb\xbf" + TEXT_2DA)):
        return _read_text(data)
    return _read_binary_2da(data)


def binary_pool_size(rows):
    return sum(len(value.encode("cp1252")) + 1 for value in {cell for row in rows for cell in row})


def _text_token(value):
    if not value or '"' in value or any(char.isspace() for char in value):
        return '"' + value.replace('"', '""') + '"'
    return value


def write_table(table):
    if table.encoding:
        lines = ["2DA V2.0", ""]
        if table.default:
            lines.append(f"DEFAULT: {_text_token(table.default)}")
        lines.append("\t".join(map(_text_token, table.columns)))
        lines.extend("\t".join([_text_token(label), *(_text_token(value) if value else "****" for value in row)])
                     for label, row in zip(table.labels, table.rows, strict=True))
        return ("\n".join(lines) + "\n").encode(table.encoding)

    if table.default:
        raise ValueError("binary 2DA cannot represent a DEFAULT value")
    if binary_pool_size(table.rows) > 65535:
        raise ValueError("binary 2DA string pool exceeds 65,535 bytes")
    if any(any(char in name for char in "\t\0") for name in (*table.columns, *table.labels)):
        raise ValueError("binary 2DA cannot represent a row or column name")
    output = TwoDA(table.columns)
    for label, row in zip(table.labels, table.rows, strict=True):
        output.add_row(label, dict(zip(table.columns, row, strict=True)))
    raw = bytes_2da(output)
    if _read_binary_2da(raw) != table:
        raise ValueError("binary 2DA could not round-trip")
    return raw


def _at(row, position):
    return "" if position is None else row[position]


def _score_2da(base, theirs):
    columns = [(base.positions.get(name), i) for name, i in theirs.positions.items()]
    changed_cells = changed_rows = 0
    for i, row in enumerate(theirs.rows):
        if i >= len(base.rows):
            changed_cells += sum(value != "" for value in row)
            changed_rows += 1
        else:
            old = base.rows[i]
            count = sum(_at(old, j) != row[k] for j, k in columns)
            changed_cells += count
            changed_rows += bool(count or base.labels[i] != theirs.labels[i])
    if len(base.rows) > len(theirs.rows):
        changed_cells += sum(bool(value) for row in base.rows[len(theirs.rows):] for value in row)
    return changed_cells, changed_rows


def _same_table(a, b):
    return (list(a.positions) == list(b.positions) and a.labels == b.labels
            and a.rows == b.rows and a.default == b.default)


def merge_2da(bases, ours, theirs):
    """Merge positional tables. Each candidate is a (label, bytes) pair."""
    bases = _ordered(bases)
    label = None
    try:
        if bases and bases[0][1] == theirs:
            # Identical retail bytes prove a zero delta without decoding a large KJA table.
            return _finished(bases[0][0], ours, ours, theirs)
        if not bases:
            if ours == theirs:
                return _finished(None, ours, ours, theirs)
            return MergeResult.held("cannot tell what the mod changes: no verified retail resource")

        mod = read_table(theirs)
        candidates = []
        for label, raw in bases:
            base = read_table(raw)
            cells, rows = _score_2da(base, mod)
            candidates.append((cells, rows, label, base))
        cells, changed_rows, label, base = min(candidates, key=lambda item: item[0])
        if ours == theirs:
            return _finished(label, ours, ours, theirs)
        if len(mod.rows) < len(base.rows):
            return MergeResult.held("cannot tell what the mod changes: mod deletes retail rows", label)
        if cells == 0 and not changed_rows and mod.default == base.default and mod.positions.keys() <= base.positions.keys():
            return _finished(label, ours, ours, theirs)
        # The prestige replacements change almost every row. When the installed
        # bytes are exactly the selected retail bytes there is no competing delta.
        if changed_rows * 2 > len(mod.rows) and not any(
                name == label and raw == ours for name, raw in bases):
            return MergeResult.held(
                f"cannot tell what the mod changes: {changed_rows} of {len(mod.rows)} rows differ from retail", label)
        local = read_table(ours)
        return _merge_tables(base, local, mod, label, ours, theirs)
    except (ValueError, TypeError, OSError, IndexError, KeyError, OverflowError, struct.error) as exc:
        return MergeResult.held(f"cannot read or write 2DA: {exc}", label)


def _merge_tables(base, local, mod, label, ours, theirs):
    columns = [*local.columns, *(name for name in mod.columns
               if name.casefold() not in local.positions and name.casefold() not in base.positions)]
    added = len(columns) - len(local.columns)
    positions = [(name, base.positions.get(name.casefold()), local.positions.get(name.casefold()),
                  mod.positions.get(name.casefold())) for name in columns]
    removed = [(name, index, mod.positions[name]) for name, index in base.positions.items()
               if name not in local.positions and name in mod.positions]
    rows, labels, conflicts = [], [], []
    cells = 0
    default = _choice(base.default, local.default, mod.default, "DEFAULT", "value", conflicts)
    for i in range(max(len(local.rows), len(mod.rows))):
        local_row = local.rows[i] if i < len(local.rows) else None
        mod_row = mod.rows[i] if i < len(mod.rows) else None
        if mod_row is None:
            rows.append(local_row + [""] * added if added else local_row)
            labels.append(local.labels[i])
            continue
        if i >= len(base.rows):
            theirs_row = [_at(mod_row, m) for _, _, _, m in positions]
            if local_row is None and len(rows) == i:
                for name, _, m in removed:
                    if mod_row[m]:
                        conflicts.append({"row": i, "column": name, "base": None,
                                          "ours": None, "theirs": mod_row[m]})
                rows.append(theirs_row)
                labels.append(mod.labels[i])
                cells += sum(bool(value) for value in theirs_row)
            elif local_row is not None:
                before = local_row + [""] * added
                if before != theirs_row or mod.labels[i] != local.labels[i] or any(mod_row[m] for _, _, m in removed):
                    conflicts.append({"row": i, "column": f"both add row {i}", "base": None,
                                      "ours": [local.labels[i], *before], "theirs": [mod.labels[i], *mod_row]})
                rows.append(before)
                labels.append(local.labels[i])
            else:
                conflicts.append({"row": i, "column": "row index", "base": None,
                                  "ours": None, "theirs": mod.labels[i]})
            continue

        base_row = base.rows[i]
        if local_row is None:
            for name, b, _, m in positions:
                if m is not None and mod_row[m] != _at(base_row, b):
                    conflicts.append({"row": i, "column": name, "base": _at(base_row, b),
                                      "ours": None, "theirs": mod_row[m]})
            if mod.labels[i] != base.labels[i]:
                conflicts.append({"row": i, "column": "row label", "base": base.labels[i],
                                  "ours": None, "theirs": mod.labels[i]})
            continue
        for name, b, m in removed:
            if base_row[b] != mod_row[m]:
                conflicts.append({"row": i, "column": name, "base": base_row[b],
                                  "ours": None, "theirs": mod_row[m]})
        labels.append(_choice(base.labels[i], local.labels[i], mod.labels[i], i, "row label", conflicts))
        row = []
        for name, b, o, m in positions:
            ancestor, before = _at(base_row, b), _at(local_row, o)
            after = before if m is None else _choice(ancestor, before, mod_row[m], i, name, conflicts)
            row.append(after)
            cells += after != before
        rows.append(row)
    if conflicts:
        return MergeResult.held("overlapping 2DA edits", label, conflicts)
    output = Table(columns, labels, rows, local.encoding, default)
    if _same_table(output, local):
        return _finished(label, ours, ours, theirs)
    if bool(output.encoding) == bool(mod.encoding) and _same_table(output, mod):
        raw = theirs
    else:
        raw = write_table(output)
    return _finished(label, raw, ours, theirs, cells, len(rows) - len(local.rows), added)


def _tlk(data):
    signature, language, count, text_start = TLK_HEADER.unpack_from(data)
    records_end = TLK_HEADER.size + TLK_ENTRY.size * count
    if signature != b"TLK V3.0" or not records_end <= text_start <= len(data):
        raise ValueError("invalid TLK header or string offset")
    entries = []
    for metadata, offset, size, duration in TLK_ENTRY.iter_unpack(
            memoryview(data)[TLK_HEADER.size:records_end]):
        start = text_start + offset
        if size and start + size > len(data):
            raise ValueError("TLK string is outside the file")
        entries.append((metadata, duration, data[start:start + size]))
    table = read_tlk(data)
    if len(table) != count or table.language.value != language:
        raise ValueError("TLK language or entry count could not be decoded")
    return language, entries


def _tlk_bytes(language, entries):
    # PyKotor 2.3.1's writer clears sound length and uses character counts for
    # text offsets. Preserve binary metadata and use encoded byte lengths.
    records, strings = bytearray(), bytearray()
    for metadata, duration, text in entries:
        records.extend(TLK_ENTRY.pack(metadata, len(strings), len(text), duration))
        strings.extend(text)
    return b"".join((TLK_HEADER.pack(b"TLK V3.0", language, len(entries),
                                    TLK_HEADER.size + len(records)), records, strings))


def _tlk_evidence(entry):
    if entry is MISSING:
        return None
    metadata, duration, text = entry
    return {"text_bytes": text.hex(), "sound": metadata[4:20].split(b"\0", 1)[0].decode("ascii", "replace"),
            "sound_length_bits": duration.hex(), "flags": int.from_bytes(metadata[:4], "little")}


def _select_records(bases, theirs, read, distance):
    # Score only comparable candidates. The stable input order breaks equal scores.
    parsed = [(label, read(raw)) for label, raw in _ordered(bases)]
    return min(parsed, key=lambda item: distance(item[1], theirs), default=(None, None))


def merge_tlk(bases, ours, theirs):
    label = None
    try:
        language, mod = _tlk(theirs)
        local_language, local = _tlk(ours)
        if local_language != language:
            return MergeResult.held("TLK languages differ")
        matching = [(name, parsed) for name, raw in _ordered(bases)
                    if (parsed := _tlk(raw))[0] == language]
        if not matching:
            if ours == theirs:
                return _finished(None, ours, ours, theirs)
            return MergeResult.held("no verified retail TLK with matching language")
        label, (_, base) = min(matching, key=lambda item: sum(
            a != b for a, b in zip(item[1][1], mod)) + abs(len(item[1][1]) - len(mod)))
        if ours == theirs or mod == base:
            return _finished(label, ours, ours, theirs)
        if len(mod) < len(base):
            return MergeResult.held("cannot tell what the mod changes: mod deletes retail strrefs", label)
        if len(local) < len(base):
            return MergeResult.held("installed TLK is missing retail strrefs", label)

        output, conflicts = [], []
        for i in range(max(len(local), len(mod))):
            before = local[i] if i < len(local) else MISSING
            if i >= len(mod):
                output.append(before)
                continue
            ancestor = base[i] if i < len(base) else MISSING
            column = "strref" if ancestor is not MISSING else f"both add strref {i}"
            output.append(_choice(ancestor, before, mod[i], i, column, conflicts, _tlk_evidence))
        if conflicts:
            return MergeResult.held("overlapping TLK edits", label, conflicts)
        raw = ours if output == local else theirs if output == mod else _tlk_bytes(language, output)
        return _finished(label, raw, ours, theirs, sum(a != b for a, b in zip(local, output))
                         + len(output) - len(local), len(output) - len(local))
    except (ValueError, TypeError, OSError, IndexError, KeyError, OverflowError, struct.error) as exc:
        return MergeResult.held(f"cannot read or write TLK: {exc}", label)


def _ssf(data):
    table = read_ssf(data)
    return tuple(table.get(slot) for slot in SSFSound)


def merge_ssf(bases, ours, theirs):
    label = None
    try:
        local, mod = _ssf(ours), _ssf(theirs)
        label, base = _select_records(bases, mod, _ssf, lambda a, b: sum(x != y for x, y in zip(a, b)))
        if local == mod:
            return _finished(label, ours, ours, theirs)
        if base is None:
            return MergeResult.held("cannot tell what the mod changes: no verified retail SSF")
        conflicts = []
        output = tuple(_choice(base[i], local[i], mod[i], i, slot.name, conflicts)
                       for i, slot in enumerate(SSFSound))
        if conflicts:
            return MergeResult.held("overlapping SSF edits", label, conflicts)
        if output == local:
            return _finished(label, ours, ours, theirs)
        if output == mod:
            raw = theirs
        else:
            # Keep the prefix and reserved tail from ours. Only the known slots
            # are data exposed by PyKotor's SSF reader.
            raw = bytearray(ours)
            offset = struct.unpack_from("<I", ours, 8)[0]
            struct.pack_into(f"<{len(output)}I", raw, offset, *(value & 0xFFFFFFFF for value in output))
            raw = bytes(raw)
        return _finished(label, raw, ours, theirs, sum(a != b for a, b in zip(local, output)))
    except (ValueError, TypeError, OSError, IndexError, KeyError, OverflowError, struct.error) as exc:
        return MergeResult.held(f"cannot read or write SSF: {exc}", label)


def _fields(node):
    return {name: (kind, value) for name, kind, value in node}


def _gff_value(value):
    if isinstance(value, GFFStruct):
        struct_id = value.struct_id
        return struct_id, {name: (kind, _gff_value(data)) for name, kind, data in value}
    if isinstance(value, GFFList):
        return [_gff_value(node) for node in value]
    if isinstance(value, float) and not math.isfinite(value):
        # Equality for float payloads such as NaNs must be reflexive.
        return struct.pack("<d", value)
    if hasattr(value, "x") and hasattr(value, "y"):
        return tuple(_gff_value(item) for item in value)
    return value


def _same_field(a, b):
    if a is MISSING or b is MISSING:
        return a is b
    return a[0] == b[0] and _gff_value(a[1]) == _gff_value(b[1])


def _gff_evidence(field):
    if field is MISSING:
        return None
    kind, value = field
    if kind == GFFFieldType.List:
        value = f"list of {len(value)} structs"
    elif kind == GFFFieldType.Struct:
        value = f"struct ID {value.struct_id}"
    elif kind == GFFFieldType.LocalizedString:
        value = value.to_dict()
    elif kind == GFFFieldType.Binary:
        value = value.hex()
    elif not isinstance(value, (str, int, float)) or isinstance(value, float) and not math.isfinite(value):
        value = str(value)
    return {"type": kind.name, "value": value}


def _field_conflict(path, name, b, o, t, conflicts):
    conflicts.append({"row": path, "column": name, "base": _gff_evidence(b),
                      "ours": _gff_evidence(o), "theirs": _gff_evidence(t)})


def _merge_struct(base, ours, theirs, path, conflicts):
    base_fields, local_fields, mod_fields = map(_fields, (base, ours, theirs))
    struct_id = _choice(base.struct_id, ours.struct_id, theirs.struct_id, path, "struct ID", conflicts)
    output = GFFStruct(struct_id)
    changed = struct_id != ours.struct_id
    for name in dict.fromkeys((*local_fields, *mod_fields)):
        b, o, t = (fields.get(name, MISSING) for fields in (base_fields, local_fields, mod_fields))
        field, count = _merge_field(b, o, t, path, name, conflicts)
        changed += count
        if field is not MISSING:
            kind, data = field
            setter = "locstring" if kind == GFFFieldType.LocalizedString else kind.name.lower()
            getattr(output, f"set_{setter}")(name, data)
    return output, changed


def _merge_field(b, o, t, path, name, conflicts):
    kinds = {f[0] for f in (b, o, t) if f is not MISSING}
    if len(kinds) > 1:
        _field_conflict(path, name, b, o, t, conflicts)
        return o, 0
    kind = next(iter(kinds))
    if b is not MISSING and o is not MISSING and t is not MISSING:
        nested = f"{path}/{name}"
        if kind == GFFFieldType.Struct:
            value, count = _merge_struct(b[1], o[1], t[1], nested, conflicts)
            return (kind, value), count
        if kind == GFFFieldType.List:
            # Check matched list elements for type changes even for a one-sided edit.
            local_unchanged, mod_unchanged = _same_field(o, b), _same_field(t, b)
            if not local_unchanged and not mod_unchanged and len(o[1]) != len(t[1]):
                _field_conflict(path, name, b, o, t, conflicts)
                return o, 0
            local_list, mod_list = o[1], t[1]
            chosen = mod_list if local_unchanged else local_list
            output = GFFList()
            for i, node in enumerate(chosen):
                if i < min(len(local_list), len(mod_list)):
                    if i >= len(b[1]) and local_list[i].struct_id != mod_list[i].struct_id:
                        _choice(MISSING, local_list[i].struct_id, mod_list[i].struct_id, f"{nested}[{i}]",
                                "struct ID", conflicts, lambda value: None if value is MISSING else value)
                    ancestor = b[1][i] if i < len(b[1]) else GFFStruct(node.struct_id)
                    node, _ = _merge_struct(ancestor, local_list[i], mod_list[i], f"{nested}[{i}]", conflicts)
                output.append(node)
            return (kind, output), int(_gff_value(output) != _gff_value(local_list))
    if _same_field(t, b) or _same_field(o, t):
        return o, 0
    if _same_field(o, b):
        return t, 1
    _field_conflict(path, name, b, o, t, conflicts)
    return o, 0


def _gff(data):
    if data[4:8] != b"V3.2":
        raise ValueError("unsupported GFF header")
    return read_gff(data)


def _gff_distance(a, b):
    if a.content != b.content:
        return math.inf
    left, right = _fields(a.root), _fields(b.root)
    return sum(not _same_field(left.get(name, MISSING), right.get(name, MISSING))
               for name in left.keys() | right.keys()) + (a.root.struct_id != b.root.struct_id)


def merge_gff(bases, ours, theirs):
    label = None
    try:
        local, mod = _gff(ours), _gff(theirs)
        label, base = _select_records(bases, mod, _gff, _gff_distance)
        if local.content != mod.content or base is not None and base.content != mod.content:
            return MergeResult.held("GFF resource types differ", label)
        if base is None:
            if _gff_distance(local, mod) == 0:
                return _finished(None, ours, ours, theirs)
            return MergeResult.held("cannot tell what the mod changes: no verified retail GFF")
        conflicts = []
        result = GFF(local.content)
        result.root, count = _merge_struct(base.root, local.root, mod.root, "root", conflicts)
        if conflicts:
            return MergeResult.held("overlapping GFF edits or field type changes", label, conflicts)
        if _gff_distance(result, local) == 0:
            return _finished(label, ours, ours, theirs)
        if _gff_distance(result, mod) == 0:
            raw = theirs
        else:
            raw = bytes_gff(result)
            if _gff_distance(result, _gff(raw)):
                raise ValueError("GFF fields could not round-trip")
        return _finished(label, raw, ours, theirs, count)
    except (ValueError, TypeError, OSError, IndexError, KeyError, OverflowError, struct.error, RecursionError) as exc:
        return MergeResult.held(f"cannot read or write GFF: {exc}", label)


def _safe_path(root, relative):
    name = PurePosixPath(relative.replace("\\", "/"))
    if name.is_absolute() or ".." in name.parts or ":" in relative:
        raise ValueError(f"unsafe retail resource path {relative}")
    path = Path(root).absolute()
    for parent in (*reversed(path.parents), path, *(path.joinpath(*name.parts[:i])
                                                             for i in range(1, len(name.parts) + 1))):
        try:
            info = parent.lstat()
        except FileNotFoundError:
            return None
        if stat.S_ISLNK(info.st_mode) or getattr(info, "st_file_attributes", 0) & 0x400:
            raise ValueError(f"linked retail resource path {parent}")
    return path.joinpath(*name.parts)


class _ResourceChitin(Chitin):
    """Use PyKotor's Chitin reader for the one BIF containing a requested resource."""

    def __init__(self, key, bif):
        self.bif = bif.replace("\\", "/").casefold()
        super().__init__(key)

    def _get_chitin_data(self):
        entries, bifs = super()._get_chitin_data()
        return entries, [bif for bif in bifs if bif.replace("\\", "/").casefold() == self.bif]


def _chitin_resource(root, resref, ext, verified):
    key_path = _safe_path(root, "chitin.key")
    if key_path is None or not verified(key_path):
        return None
    key = read_key(key_path)
    resource_type = ResourceType.from_extension(ext)
    entry = key.get_resource(resref, resource_type)
    if entry is None:
        return None
    name = key.bif_entries[entry.bif_index].filename.rstrip("\0")
    bif_path = _safe_path(root, name)
    if bif_path is None or not verified(bif_path):
        return None
    return _ResourceChitin(key_path, name).resource(resref, resource_type)


def _retail_tlk(root, resref, verified):
    for name in (f".modsync/checkpoints/{resref}.tlk", f"{resref}.tlk"):
        path = _safe_path(root, name)
        if path is not None and verified(path):
            return path.read_bytes()
    return None


def retail_resource(install_root, campaign, resref, ext, *, retail_roots=None, verified=None):
    """Return retail (label, bytes) candidates or None when no candidate exists.

    Setup's portable campaigns share the installed K2 KEY/BIF. The selected
    retail K1 root supplies a second candidate. The engine can
    additionally require manifest proofs for the installed KEY and target BIF.
    """
    import json

    if campaign not in {"game", "k1game"} or not re.fullmatch(r"[a-zA-Z0-9_\-]+", resref):
        raise ValueError("invalid campaign or retail resref")
    root = Path(install_root).absolute()
    ext = ext.lstrip(".").casefold()
    if retail_roots is None:
        selection = _safe_path(root, ".kja-setup/selection.json")
        retail_roots = json.loads(selection.read_bytes()) if selection is not None else {}
    verify = verified or (lambda path: path.is_file())
    result = []
    installed = root / campaign
    stock = _chitin_resource(installed, resref, ext, verify)
    if stock is None and ext == "tlk" and resref in {"dialog", "dialogf"}:
        stock = _retail_tlk(installed, resref, verify)
        if stock is None and retail_roots.get("k2"):
            original = Path(retail_roots["k2"])
            if original.is_absolute() and not (root.is_relative_to(original) or original.is_relative_to(root)):
                stock = _retail_tlk(original, resref, lambda path: path.is_file())
    if stock is not None:
        result.append((K2, stock))
    if retail_roots.get("k1"):
        original = Path(retail_roots["k1"])
        if original.is_absolute() and not (root.is_relative_to(original) or original.is_relative_to(root)):
            exists = lambda path: path.is_file()
            stock = _chitin_resource(original, resref, ext, exists)
            if stock is None and ext == "tlk" and resref in {"dialog", "dialogf"}:
                stock = _retail_tlk(original, resref, exists)
            if stock is not None:
                result.append((K1, stock))
    return result or None
