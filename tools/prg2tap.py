#!/usr/bin/env python3
"""Build a fast-loading Commodore 64 .tap cassette image.

Usage:
    prg2tap.py --loader LOADER.bin OUTPUT.tap NAME=FILE.prg

The tape starts with a standard KERNAL-format block containing a BASIC SYS
stub and the Turbo Tape loader assembled at $0200.  The loader then reads the
main program as a Turbo Tape stream (pilot $02, countdown $09..$01, block ID,
start/end header, payload and XOR checksum), so the C64 only spends a few
seconds in KERNAL format before switching to fast loading.
"""

import argparse
import sys

# Standard KERNAL pulse timings (TAP units of 8 CPU cycles).
KERNAL_SHORT = 0x30
KERNAL_MEDIUM = 0x42
KERNAL_LONG = 0x56

# Standard KERNAL cassette pilots/copies for the small bootstrap file.
# The C64 KERNAL reads every block in two passes, so keep both copies.
KERNAL_HEADER_PILOT = 27136
KERNAL_DATA_PILOT = 5376
KERNAL_GAP_PULSES = 78

# Turbo Tape pulse widths: 0 = ~216 cycles, 1 = ~328 cycles.
TURBO_ZERO = 0x1B
TURBO_ONE = 0x29
TURBO_PILOT_BYTES = 256

BASIC_STUB = bytes.fromhex("0b080a009e32303631000000")  # 10 SYS 2061


def emit_kernal_byte(out, value):
    """Emit one KERNAL tape byte: L/M marker, 8 data bits, odd parity."""
    out.append(KERNAL_LONG)
    out.append(KERNAL_MEDIUM)
    parity = 1
    for bit_index in range(8):
        bit = (value >> bit_index) & 1
        parity ^= bit
        if bit:
            out.append(KERNAL_MEDIUM)
            out.append(KERNAL_SHORT)
        else:
            out.append(KERNAL_SHORT)
            out.append(KERNAL_MEDIUM)
    if parity:
        out.append(KERNAL_MEDIUM)
        out.append(KERNAL_SHORT)
    else:
        out.append(KERNAL_SHORT)
        out.append(KERNAL_MEDIUM)


def emit_kernal_block(out, data, second_copy=False):
    """Emit countdown, payload, XOR checksum and end marker."""
    countdown = 0x09 if second_copy else 0x89
    for offset in range(9):
        emit_kernal_byte(out, countdown - offset)
    checksum = 0
    for value in data:
        emit_kernal_byte(out, value)
        checksum ^= value
    emit_kernal_byte(out, checksum)
    out.append(KERNAL_LONG)
    out.append(KERNAL_SHORT)


def make_kernal_header(name, start, end):
    raw_name = name.upper().encode("ascii", "replace")[:16].ljust(16, b" ")
    header = bytearray(192)
    header[0] = 3                    # non-relocatable machine-language program
    header[1] = start & 0xFF
    header[2] = (start >> 8) & 0xFF
    header[3] = end & 0xFF
    header[4] = (end >> 8) & 0xFF
    header[5:21] = raw_name
    header[21:192] = b" " * 171
    return bytes(header)


def make_bootstrap(loader):
    """Build the standard PRG block that relocates and starts the loader."""
    if len(loader) == 0 or len(loader) > 256:
        raise ValueError("loader must be 1..256 bytes (got %d)" % len(loader))
    # Relocator at $080D, immediately after the 12-byte BASIC stub:
    #   LDX #0
    # loop:
    #   LDA loader,X
    #   STA $0200,X
    #   INX
    #   CPX #len(loader)
    #   BNE loop
    #   JMP $0200
    # The loader bytes follow at $081D.
    src = 0x0801 + len(BASIC_STUB) + 16
    relocator = bytes((
        0xA2, 0x00,
        0xBD, src & 0xFF, (src >> 8) & 0xFF,
        0x9D, 0x00, 0x02,
        0xE8,
        0xE0, len(loader) & 0xFF,
        0xD0, 0xF5,
        0x4C, 0x00, 0x02,
    ))
    return BASIC_STUB + relocator + loader


def emit_kernal_file(out, name, start, data):
    """Emit one bootstrap file in standard KERNAL format (two copies)."""
    header = make_kernal_header(name, start, start + len(data))
    for block, pilot in ((header, KERNAL_HEADER_PILOT),
                         (data, KERNAL_DATA_PILOT)):
        out.extend([KERNAL_SHORT] * pilot)
        emit_kernal_block(out, block, False)
        out.extend([KERNAL_SHORT] * 79)
        emit_kernal_block(out, block, True)
        out.extend([KERNAL_SHORT] * KERNAL_GAP_PULSES)


def emit_turbo_byte(out, value):
    """Emit one Turbo Tape byte, most significant bit first, no parity."""
    for bit_index in range(7, -1, -1):
        out.append(TURBO_ONE if ((value >> bit_index) & 1) else TURBO_ZERO)


def emit_turbo_block(out, block_id, data):
    for _ in range(TURBO_PILOT_BYTES):
        emit_turbo_byte(out, 0x02)
    for value in range(9, 0, -1):
        emit_turbo_byte(out, value)
    # Standard Turbo Tape block ID byte ($02 PRG header, $00 data);
    # the loader's sync routine consumes this byte before the payload.
    emit_turbo_byte(out, block_id)
    for value in data:
        emit_turbo_byte(out, value)


def main(argv):
    parser = argparse.ArgumentParser(
        description="Build a fast-loading Commodore 64 TAP image.")
    parser.add_argument("--loader", required=True,
                        help="raw loader binary assembled for $0200")
    parser.add_argument("output", help="output .tap file")
    parser.add_argument("spec", help="NAME=FILE.prg to load")
    args = parser.parse_args(argv)

    if "=" not in args.spec:
        parser.error("program argument must be NAME=FILE.prg")
    name, path = args.spec.split("=", 1)
    with open(args.loader, "rb") as src:
        loader = src.read()
    with open(path, "rb") as src:
        prg = src.read()
    if len(prg) < 3:
        raise ValueError("%s: file is too short to be a PRG" % path)

    start = prg[0] | (prg[1] << 8)
    payload = prg[2:]
    end = start + len(payload)
    if end > 0x10000:
        raise ValueError("%s: program extends past $FFFF" % name)

    bootstrap = make_bootstrap(loader)
    pulses = bytearray()

    # Standard KERNAL bootstrap block; the loader then continues with the
    # Turbo Tape stream immediately after the bootstrap data.
    emit_kernal_file(pulses, name, 0x0801, bootstrap)

    # Turbo Tape stream: PRG header block (ID $02), then data block (ID $00).
    emit_turbo_block(pulses, 0x02, bytes((
        start & 0xFF, (start >> 8) & 0xFF,
        end & 0xFF, (end >> 8) & 0xFF,
    )))
    checksum = 0
    for value in payload:
        checksum ^= value
    emit_turbo_block(pulses, 0x00, payload + bytes((checksum,)))

    tap_header = (
        b"C64-TAPE-RAW"
        + bytes((0, 0, 0, 0))
        + len(pulses).to_bytes(4, "little")
    )
    with open(args.output, "wb") as dst:
        dst.write(tap_header)
        dst.write(pulses)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
