"""The records of a zip archive (APPNOTE 4.3), written field by field so that any of them can lie.

Python's own zipfile refuses or repairs most of the shapes the archives need."""
import zlib
import struct
from dataclasses import dataclass, replace

DOS, UNIX = 0, 3
STORED, DEFLATED, BZIP2 = 0, 8, 12
ENCRYPTED, DESCRIPTOR, UTF8 = 1 << 0, 1 << 3, 1 << 11
FILE, FOLDER, LINK, CHARACTER_DEVICE = 0o100644 << 16, 0o040755 << 16, 0o120777 << 16, 0o020666 << 16
DOS_FOLDER = 0x10
IN_ZIP64 = 0xFFFFFFFF
FIRST_OF_1980 = (0, 1 << 5 | 1)


@dataclass(frozen=True)
class entry:
    name: bytes
    data: bytes
    size: int
    stored: int
    crc: int
    method: int = STORED
    flags: int = 0
    host: int = UNIX
    version: int = 20
    attributes: int = FILE
    extra: bytes = b""
    trailer: bytes = b""
    local: "entry" = None


def file(name, data=b"solid extra", **lies):
    return replace(entry(name, data, len(data), len(data), zlib.crc32(data)), **lies)


def folder(name, **lies):
    return replace(file(name, b"", attributes=FOLDER | DOS_FOLDER), **lies)


def deflated(name, data, inflated, **lies):
    return replace(file(name, data, method=DEFLATED, size=len(inflated), crc=zlib.crc32(inflated)), **lies)


def shared_fields(one):
    return struct.pack("<HHHHHIIIHH", one.version, one.flags, one.method, *FIRST_OF_1980, one.crc, one.stored, one.size, len(one.name), len(one.extra))


def local_part(one):
    told = one.local or one
    return b"PK\3\4" + shared_fields(told) + told.name + told.extra + one.data + one.trailer


def central_record(one, offset):
    made_by = struct.pack("<H", one.host << 8 | one.version)
    return b"PK\1\2" + made_by + shared_fields(one) + struct.pack("<HHHII", 0, 0, 0, one.attributes, offset) + one.name + one.extra


def zip64_sizes(size, stored):
    return struct.pack("<HHQQ", 1, 16, size, stored)


def descriptor(one):
    return b"PK\7\x08" + struct.pack("<III", one.crc, one.stored, one.size)


def zip64_descriptor(one):
    return b"PK\7\x08" + struct.pack("<IQQ", one.crc, one.stored, one.size)


def zip64_end(count, size, offset):
    end = b"PK\6\6" + struct.pack("<QHHIIQQQQ", 44, 45, 45, 0, 0, count, count, size, offset)
    return end + b"PK\6\7" + struct.pack("<IQI", 0, offset + size, 1)


def end_record(count, size, offset):
    return b"PK\5\6" + struct.pack("<HHHHIIH", 0, 0, count, count, size, offset, 0)


def archive(entries, zip64=False):
    body, directory = b"", b""
    for one in entries:
        directory += central_record(one, len(body))
        body += local_part(one)
    told = len(entries), len(directory), len(body)
    return body + directory + (zip64_end(*told) if zip64 else b"") + end_record(*told)


# As a writer of large archives does: the last record leaves everything to the zip64 one.
def only_in_zip64(entries):
    whole = archive(entries, zip64=True)
    return whole[:-len(end_record(0, 0, 0))] + end_record(0xFFFF, IN_ZIP64, IN_ZIP64)


# The records share one place, as in D. Fifield, "A better zip bomb", so that many fit into few bytes.
def overlapping(entries):
    body = local_part(entries[0])
    directory = b"".join(central_record(one, 0) for one in entries)
    return body + directory + end_record(len(entries), len(directory), len(body))
