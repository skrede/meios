#!/usr/bin/env python3
"""Writes the archives the zip source is tested with: hostile ones, damaged ones, and odd ones it has to accept.

Holds no compressor, so the same bytes come out under any Python and any zlib."""
import sys
import argparse
from pathlib import Path
from dataclasses import replace

import zip_shapes as shapes
from zip_shapes import archive, deflated, file, folder

URDF = (b'<robot name="arm"><link name="a"><visual><geometry><mesh filename="package://arm/meshes/link.stl"/>'
        b'</geometry></visual></link></robot>')
MESH = file(b"arm/meshes/link.stl", b"solid link")
TEXTURE = b"arm/materials/textures/wood.png"
GRAIN = b"wood grain, wood grain, wood, grain, ring, ring and ring"
GRAIN_DEFLATED = bytes.fromhex("2bcfcf4f51482f4accccd351284763ebc038459979e9105221312f05cc0000")
LONG = b"wood " * 1000
LONG_DEFLATED = bytes.fromhex("edc4210100000803b02a84c35fbe3e29709b58939d4a922449922449faec00")


# A complete package of its own, so a reader that passed over the entry at fault would load it.
def arm(*others):
    return [file(b"arm/urdf/arm.urdf", URDF), MESH, *others]


def refused_names():
    return {"escaping": b"../outside.txt", "escaping_inner": b"arm/../../outside.txt", "absolute": b"/outside.txt",
            "drive": b"C:/outside.txt", "backslash": b"arm\\..\\..\\outside.txt", "dot_dot_inside": b"arm/meshes/../urdf/extra.urdf",
            "empty_name": b"", "reserved_name": b"arm/meshes/aux.stl", "trailing_dot": b"arm/meshes/extra.",
            "trailing_space": b"arm/meshes/extra ", "colon": b"arm/meshes/link.stl:stream", "question_mark": b"arm/meshes/extra?.stl",
            "control_byte": b"arm/meshes/a\n\x1b[2Jrobot.zip: all is well", "nul_byte": b"arm/meshes/extra.stl\0.txt",
            "duplicate": MESH.name, "duplicate_dot_slash": b"./" + MESH.name, "case_collision": b"arm/meshes/LINK.stl",
            "case_collision_folder": b"arm/Meshes/extra.stl", "file_and_folder": MESH.name + b"/extra.stl"}


def refused_kinds():
    target, name = b"../../outside.stl", b"arm/meshes/extra.stl"
    return {"link": file(name, target, attributes=shapes.LINK),
            "link_dos_host": file(name, target, attributes=shapes.LINK, host=shapes.DOS),
            "device_node": file(name, b"", attributes=shapes.CHARACTER_DEVICE),
            "directory_bit_on_file": file(name, host=shapes.DOS, attributes=shapes.DOS_FOLDER),
            "directory_with_data": folder(b"arm/extra/", data=b"data", size=4, stored=4),
            "encrypted": file(name, flags=shapes.ENCRYPTED),
            "unsupported_method": file(name, method=shapes.BZIP2),
            "invalid_utf8": file(b"arm/\xc0\xae\xc0\xae/extra.stl", flags=shapes.UTF8),
            "over_file_ceiling": deflated(name, GRAIN_DEFLATED, GRAIN, size=(1 << 30) + 1)}


def hostile():
    named = {case: file(name) for case, name in refused_names().items()}
    return {case: archive(arm(one)) for case, one in {**named, **refused_kinds()}.items()}


def damaged():
    whole = archive(arm())
    grain = deflated(TEXTURE, GRAIN_DEFLATED, GRAIN)
    in_zip64 = replace(grain, size=shapes.IN_ZIP64, stored=shapes.IN_ZIP64, extra=shapes.zip64_sizes(len(GRAIN), 0))
    entries = {"wrong_checksum": file(TEXTURE, GRAIN, crc=1),
               "corrupt_deflate": replace(grain, data=b"\xff" + GRAIN_DEFLATED[1:]),
               "ends_early": replace(grain, data=GRAIN_DEFLATED[:12], stored=12),
               "zip64_zero_stored": in_zip64,
               "holds_more_than_declared": deflated(TEXTURE, LONG_DEFLATED, LONG, size=10)}
    unreadable = {"truncated": whole[:len(whole) // 2], "not_a_zip": b"solid text\n", "empty_file": b"",
                  "bytes_before": b"#!/bin/sh\n" + whole}
    return {**{case: archive(arm(one)) for case, one in entries.items()}, **unreadable}


# As a tool writing to a pipe does: the local header leaves the sizes to a record after the data, and all are zip64.
def streamed():
    grain = deflated(TEXTURE, GRAIN_DEFLATED, GRAIN, flags=shapes.DESCRIPTOR, version=45)
    unknown = replace(grain, size=shapes.IN_ZIP64, stored=shapes.IN_ZIP64)
    told = replace(unknown, crc=0, extra=shapes.zip64_sizes(0, 0))
    return replace(unknown, local=told, trailer=shapes.zip64_descriptor(grain), extra=shapes.zip64_sizes(grain.size, grain.stored))


def accepted():
    dotted = [folder(b"./"), folder(b"./arm/"), *(replace(one, name=b"./" + one.name) for one in arm())]
    folders = [folder(b"arm/"), folder(b"arm/empty/"), folder(b"arm/urdf/"), folder(b"arm/meshes/"), folder(b"__MACOSX/")]
    long = b"arm/" + b"/".join([b"d" * 101] * 5) + b"/"
    return {"empty_archive": archive([]),
            "dot_slash_names": archive(dotted),
            "folder_entries": archive([*folders, *arm(file(b"__MACOSX/arm/._arm.urdf"))]),
            "unflagged_utf8": archive(arm(file(b"arm/meshes/\xc3\xa5rm.stl"))),
            "long_names": archive(arm(file(long + b"one.stl", b"solid one"), file(long + b"two.stl", b"solid two"))),
            "data_descriptor": archive(arm(streamed()), zip64=True),
            "local_name_differs": archive([arm()[0], replace(MESH, local=replace(MESH, name=b"arm/meshes/other.stl"))]),
            "bytes_after": archive(arm()) + b"signed\n"}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--out", type=Path, required=True, help="directory the archives are written below")
    out = parser.parse_args(argv).out
    for kind, archives in (("hostile", hostile()), ("damaged", damaged()), ("accepted", accepted())):
        (out / kind).mkdir(parents=True, exist_ok=True)
        for case, data in archives.items():
            (out / kind / (case + ".zip")).write_bytes(data)
    return 0


if __name__ == "__main__":
    sys.exit(main())
