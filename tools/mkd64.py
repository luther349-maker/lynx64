#!/usr/bin/env python3
"""Build the Lynx64 D64 disk image.

Usage:
    mkd64.py --browser build/lynx64.prg \
             --auto build/lynx64-auto.prg \
             --output build/lynx64.d64

The disk layout is:
    LYNX64      - interactive browser PRG (first directory entry)
    LYNX64-AUTO - compiled-in START_URL browser PRG

The filenames passed to c1541 are lowercase so the directory stores normal
unshifted PETSCII bytes for LYNX64/LYNX64-AUTO, matching what a C64 types
for LOAD"LYNX64",8,1.  Load either program with the stock KERNAL:

    LOAD"LYNX64",8,1
    RUN
"""

import argparse
import os
import subprocess
import sys

SECTOR_SIZE = 256
D64_SIZE = 174848


def d64_offset(track, sector):
    if track <= 17:
        base = (track - 1) * 21
    elif track <= 24:
        base = 17 * 21 + (track - 18) * 19
    elif track <= 30:
        base = 17 * 21 + 7 * 19 + (track - 25) * 18
    else:
        base = 17 * 21 + 7 * 19 + 6 * 18 + (track - 31) * 17
    return (base + sector) * SECTOR_SIZE


def read_dir(disk):
    entries = []
    track, sector = 18, 1
    seen = set()
    while track != 0:
        if (track, sector) in seen:
            raise ValueError("directory chain loop")
        seen.add((track, sector))
        block = disk[d64_offset(track, sector):][:SECTOR_SIZE]
        for index in range(8):
            start = 2 + index * 32
            entry = block[start:start + 32]
            if len(entry) < 30 or entry[0] == 0:
                continue
            name = entry[3:19].split(b"\xa0", 1)[0]
            entries.append({
                "name": name,
                "type": entry[0],
                "track": entry[1],
                "sector": entry[2],
                "blocks": entry[28] | (entry[29] << 8),
            })
        track, sector = block[0], block[1]
    return entries


def build(args):
    inputs = (
        ("browser", args.browser),
        ("autostart browser", args.auto),
    )
    for label, path in inputs:
        if not os.path.isfile(path):
            raise ValueError("%s PRG not found: %s" % (label, path))
        if os.path.getsize(path) < 3:
            raise ValueError("%s PRG is too short: %s" % (label, path))

    if os.path.exists(args.output):
        os.unlink(args.output)

    # Lowercase names make c1541 store the normal PETSCII bytes ($4C...).
    cmd = [
        "c1541", "-format", "LYNX64,64", "d64", args.output,
        "-write", args.browser, "lynx64",
        "-write", args.auto, "lynx64-auto",
    ]
    try:
        subprocess.run(cmd, check=True, stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT)
    except FileNotFoundError:
        raise ValueError("c1541 not found; install VICE tools")

    with open(args.output, "rb") as src:
        disk = src.read()
    if len(disk) != D64_SIZE:
        raise ValueError("unexpected D64 size %d" % len(disk))

    entries = read_dir(disk)
    expected = (b"LYNX64", b"LYNX64-AUTO")
    if tuple(entry["name"] for entry in entries) != expected:
        raise ValueError("unexpected directory entries: %r" %
                         [entry["name"] for entry in entries])
    for entry in entries:
        if entry["type"] != 0x82:
            raise ValueError("%r is not a PRG file" % entry["name"])
        if entry["track"] == 0:
            raise ValueError("%r has no data sectors" % entry["name"])

    print("built %s: %s" % (
        args.output,
        ", ".join("%s=%d blocks" % (entry["name"].decode("latin-1"),
                                    entry["blocks"])
                  for entry in entries)))
    return 0


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--browser", required=True)
    parser.add_argument("--auto", required=True)
    parser.add_argument("--output", required=True)
    args = parser.parse_args(argv)
    try:
        return build(args)
    except ValueError as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
