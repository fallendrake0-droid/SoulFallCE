"""Check SoulFallCE's TI transfer file against this checkout and CEdev output."""

import argparse
from hashlib import sha256
from pathlib import Path


VERSION = Path("VERSION").read_text(encoding="ascii").strip()
IMAGE_BASE = 0xd1a87f  # two marker bytes before userMem
# CEdev v13 convbin a94dd4c3: unpatched bytes in src/asm/zx0_decompressor.c.
ZX0_STUB = 152
ZX0_SHA256 = "ed92633539bcdee6180eacd11e81762b6a92ecc92a241e8c9f7186bbfab76783"


def zx0_overlap(stream, image):
    """Compare decoded bytes with the linker image. Return the peak number of
    bytes by which output would overtake unread input, or None on mismatch."""
    src = pos = overlap = 0
    bits = mask = 0

    def byte():
        nonlocal src
        value = stream[src]
        src += 1
        return value

    def bit():
        nonlocal bits, mask
        if not mask:
            bits, mask = byte(), 0x80
        result = bool(bits & mask)
        mask >>= 1
        return result

    def gamma(invert=False, first=None):
        value = 1
        stop = bit() if first is None else first
        while not stop:
            value = (value << 1) | (bit() ^ invert)
            if value > 0xffff:
                raise ValueError
            stop = bit()
        return value

    offset = 1
    literal = True
    try:
        while True:
            if literal:
                count = gamma()
                if pos + count > len(image) or stream[src:src + count] != image[pos:pos + count]:
                    return None
                src += count
                pos += count

            # After a match, a second match must specify a new offset.
            if not literal or bit():
                high = gamma(invert=True)
                if high == 256:
                    return overlap if pos == len(image) and src == len(stream) else None
                if high > 256:
                    return None
                low = byte()
                offset = high * 128 - (low >> 1)
                count = 1 + gamma(first=low & 1)
            else:
                count = gamma()
            if offset > pos or pos + count > len(image):
                return None
            if image[pos:pos + count] != image[pos - offset:pos - offset + count]:
                return None
            pos += count
            # With both ends aligned, only a match can increase overlap.
            overlap = max(overlap, (len(stream) - src) - (len(image) - pos))
            literal = not bit()
    except (IndexError, ValueError):
        return None


def matches_loader(stub, address, raw_size, packed_size, overlap):
    """Check convbin's 24-bit fixups, then the instructions they surround."""
    # See convbin src/compress.c and src/asm/zx0_decompressor.h. The stub
    # lends its own space to the forward decoder, with a 16-byte margin.
    growth = raw_size - packed_size
    extra = max(0, overlap + 16 - ZX0_STUB)
    fields = {
        1: address + 18,                          # code to relocate
        19: growth + extra,                       # InsertMem size
        33: address,                              # decompression destination
        42: address + growth + extra + ZX0_STUB,  # compressed source
        50: address + raw_size,                   # DelMem address
        54: extra,                                # DelMem size
        62: growth,                               # asm_prgm_size increment
    }
    code = bytearray(stub)
    for i, value in fields.items():
        if int.from_bytes(code[i:i + 3], "little") != value:
            return False
        code[i:i + 3] = bytes(3)
    if not extra:
        # convbin replaces the unused call to ti.DelMem with four NOPs.
        if code[57:61] != bytes(4):
            return False
        code[57:61] = b"\xcd\x90\x05\x02"
    return sha256(code).hexdigest() == ZX0_SHA256


def program(debug=False):
    directory = Path("bin/debug" if debug else "bin")
    path = directory / "SOULFALLCE.8xp"
    data = path.read_bytes()
    image = (directory / "SOULFALL.bin").read_bytes()

    def word(i):
        return int.from_bytes(data[i:i + 2], "little")

    def require(condition, message):
        if not condition:
            raise SystemExit(f"{path}: {message}. Run make clean and rebuild.")

    # One unarchived, protected program. These lengths count different subsets
    # of the variable entry; the TI checksum excludes the file header.
    require(data.startswith(b"**TI83F*\x1a\n\0") and word(53) == len(data) - 57
            and word(55) == 13 and word(57) == word(70) == len(data) - 74
            and data[59:70] == b"\x06SOULFALL\0\0" and word(72) == len(data) - 76,
            "invalid TI program header, name, lengths or RAM flag")
    require(word(len(data) - 2) == (sum(data[55:-2]) & 0xffff), "bad TI checksum")

    # EF 7B, C marker, JP over a 16x16 icon and NUL-terminated description.
    payload = data[74:-2]
    label = f"SoulFallCE {VERSION}".encode("ascii")
    start = 10 + 16 * 16
    entry = start + len(label) + 1
    address = IMAGE_BASE + entry
    require(payload.startswith(b"\xef\x7b\0\xc3") and payload[7:10] == b"\x01\x10\x10"
            and int.from_bytes(payload[4:7], "little") == address
            and entry < len(image) and payload[:entry] == image[:entry], "invalid CE header, entry point or icon")
    require(data[11:53].rstrip(b"\0") == label + b" - The Tide Bell"
            and payload[start:entry] == label + b"\0", "incorrect release version")
    if debug:
        require(payload == image, "debug payload differs from linker image")
    else:
        stub = payload[entry:entry + ZX0_STUB]
        stream = payload[entry + ZX0_STUB:]
        body = image[entry:]
        overlap = zx0_overlap(stream, body)
        require(len(payload) < len(image) and overlap is not None, "ZX0 payload differs from linker image")
        require(matches_loader(stub, address, len(body), len(stream), overlap), "invalid CEdev v13 ZX0 loader")
    return data


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--debug", action="store_true")
    args = parser.parse_args()
    data = program(args.debug)
    print(f"[verified] SoulFallCE {VERSION}: {len(data)} bytes, native SOULFALL, RAM, TI checksum and payload OK")
