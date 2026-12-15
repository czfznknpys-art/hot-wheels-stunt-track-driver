#!/usr/bin/env python3
"""Build a reproducible, data-free Vita package from a read-only app staging tree."""
import argparse
from collections import Counter
from pathlib import Path
import struct
import tempfile
import xml.etree.ElementTree as ET
from zipfile import BadZipFile, ZipFile, ZipInfo, ZIP_DEFLATED

ART = Path(__file__).resolve().parent / "livearea"
BASE = ("eboot.bin", "sce_sys/param.sfo")
CONTENTS = "sce_sys/livearea/contents/"
IMAGES = {"sce_sys/icon0.png": (128, 128), CONTENTS+"bg.png": (840, 500),
          CONTENTS+"startup.png": (280, 158)}
TEMPLATE = CONTENTS+"template.xml"
FILES = (*BASE, *IMAGES, TEMPLATE)


def check_sfo(data):
    if data[:4] != b"\0PSF":
        raise ValueError("bad SFO header")
    keys, values, count = struct.unpack_from("<III", data, 8)
    fields = {}
    for index in range(count):
        key, fmt, length, capacity, offset = struct.unpack_from("<HHIII", data, 20+16*index)
        name = data[keys+key:data.index(b"\0", keys+key, values)].decode("ascii")
        if name in fields or length > capacity or values+offset+length > len(data):
            raise ValueError("invalid SFO entry")
        fields[name] = data[values+offset:values+offset+length].rstrip(b"\0")
    if fields.get("TITLE_ID") != b"STNT00001" or fields.get("APP_VER") != b"01.07":
        raise ValueError("expected STNT00001 version 01.07")


def check(path):
    with ZipFile(path) as archive:
        counts = Counter(archive.namelist())
        extra = sorted(set(counts) - set(FILES))
        missing = sorted(set(FILES) - set(counts))
        duplicates = sorted(name for name, n in counts.items() if n > 1)
        if extra or missing or duplicates:
            raise ValueError(f"unexpected {extra}, missing {missing}, duplicates {duplicates}")
        if not archive.read("eboot.bin").startswith(b"SCE\0"):
            raise ValueError("bad SELF signature")
        check_sfo(archive.read("sce_sys/param.sfo"))
        root = ET.fromstring(archive.read(TEMPLATE))
        if (root.tag != "livearea" or root.findtext("livearea-background/image") != "bg.png"
                or root.findtext("gate/startup-image") != "startup.png"):
            raise ValueError("invalid LiveArea image references")
        for name, size in IMAGES.items():
            data = archive.read(name)
            if (data[:16] != b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR"
                    or struct.unpack_from(">IIBBBBB", data, 16) != (*size, 8, 3, 0, 0, 0)
                    or b"tRNS" in data):
                raise ValueError(f"expected opaque indexed PNG at {size} for {name}")
        for name in FILES[len(BASE):]:
            if archive.read(name) != (ART / Path(name).name).read_bytes():
                raise ValueError(f"unexpected LiveArea file contents for {name}")


def build(stage, output):
    if stage.resolve() in output.resolve().parents:
        raise ValueError("place output outside staging")
    with tempfile.TemporaryDirectory(dir=output.parent) as work:
        candidate = Path(work) / "candidate.vpk"
        with ZipFile(candidate, "w") as archive:
            for name in FILES:
                source = stage / name if name in BASE else ART / Path(name).name
                if source.is_symlink():
                    raise ValueError(f"refusing symbolic link {source}")
                entry = ZipInfo(name)
                entry.create_system = 3
                entry.external_attr = 0o100644 << 16
                archive.writestr(entry, source.read_bytes(), ZIP_DEFLATED, compresslevel=9)
        check(candidate)
        candidate.replace(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="validate an existing VPK")
    parser.add_argument("stage", type=Path, nargs="?")
    parser.add_argument("vpk", type=Path)
    args = parser.parse_args()
    if args.check != (args.stage is None):
        parser.error("use STAGE OUTPUT.vpk or --check FILE.vpk")
    try:
        if args.check:
            check(args.vpk)
        else:
            build(args.stage, args.vpk)
    except (OSError, ValueError, BadZipFile, ET.ParseError, struct.error) as exc:
        parser.error(str(exc))
    print(f"OK {args.vpk} (STNT00001 01.07, {len(FILES)} allowlisted files)")
