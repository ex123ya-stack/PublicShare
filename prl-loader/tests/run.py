"""Независимые эталонные образы и проверки поведения загрузчика."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
PATCH = ROOT / "tools" / "patch_crc.py"


def image(endian, padded=False, size=8, align=64, data_first=False, count=2):
    order = ">" if endian == "big" else "<"
    # Дескриптор 0 специально указывает дальше, чем дескриптор 1.
    if count == 2:
        descs = struct.pack(order + "IHHIHH", 4, 4, 0x180, 0, 2, 1)
    else:
        size = count
        descs = b"".join(struct.pack(order + "IHH", count - 1 - i, 1, i)
                         for i in range(count))
    first, middle, tail = (b"a" * 7, b"b" * 777, b"end") if padded else (b"", b"", b"")
    data = bytes(i % 251 for i in range(size))
    a, b = (data, descs) if data_first else (descs, data)
    start_a = 32 + len(first)
    start_b = start_a + len(a) + len(middle)
    desc_offset, data_offset = (start_b, start_a) if data_first else (start_a, start_b)
    total_size = start_b + len(b) + len(tail)
    hdr = struct.pack(order + "8I", 0xDEF1412, total_size, desc_offset, count,
                      data_offset, size, align, 0)
    raw = hdr + first + a + middle + b + tail
    return raw[:28] + zlib.crc32(raw[:28] + raw[32:]).to_bytes(4, endian) + raw[32:]


def cases():
    valid = image(sys.byteorder)
    padded = image(sys.byteorder, padded=True)
    yield "missing", None
    yield "header_eof", valid[:27]
    yield "bad_truncated", valid[:-1]
    yield "bad_extra", valid + b"x"
    yield "padded", padded
    yield "short_reverse", image(sys.byteorder, data_first=True, padded=True)
    yield "io_gap", padded
    yield "eof_tail", padded
    yield "one", image(sys.byteorder, count=1)
    yield "many", image(sys.byteorder, count=65535, data_first=True)
    yield "reverse", image(sys.byteorder, data_first=True)
    yield "reverse_padded", image(sys.byteorder, data_first=True, padded=True)
    yield "crc_legacy", valid[:28] + zlib.crc32(valid[:28] + bytes(4) + valid[32:]).to_bytes(4, sys.byteorder) + valid[32:]
    yield "large", image(sys.byteorder, size=40000)
    yield "align1", image(sys.byteorder, align=1)
    for name in ("normal", "short", "nomem", "zero_addr", "misaligned",
                 "free_align", "free_env", "io", "eof", "env", "retry", "close",
                 "open_intr", "stat_intr", "stat_error", "io_close", "desc_eof"):
        yield name, valid

    for name, pos in (("crc_header", 28), ("crc_desc", 39), ("crc_gap", 32),
                      ("crc_data", -4), ("crc_tail", -1)):
        buf = bytearray(padded)
        buf[pos] ^= 1
        yield name, buf

    # Поменять допустимое поле заголовка без обновления CRC.
    buf = bytearray(valid)
    buf[24:28] = (32).to_bytes(4, sys.byteorder)
    yield "crc_alignment", buf

    for name, index, value in (("magic", 0, 0), ("count", 3, 65536),
                               ("offset", 2, 0xFFFFFFFF), ("overlap", 4, 40),
                               ("length", 5, 0xFFFFFFFF), ("alignment", 6, 3),
                               ("zero", 6, 0), ("total_size", 1, 0xFFFFFFFF)):
        buf = bytearray(valid)
        buf[index * 4:index * 4 + 4] = value.to_bytes(4, sys.byteorder)
        yield "bad_" + name, buf


def main():
    binary = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as work:
        path = Path(work) / "params.bin"
        for number, (name, content) in enumerate(cases(), 1):
            if content is not None:
                path.write_bytes(content)
            subprocess.run([binary, name], cwd=work, check=True)
        print(f"OK: {number} loader scenarios ({sys.byteorder}-endian host)")

        # Проверяем CLI упаковщика независимо от порядка байтов хоста.
        source = Path(work) / "params.raw"
        for endian in ("little", "big"):
            expected = image(endian, padded=True)
            source.write_bytes(expected[:28] + b"test" + expected[32:])
            subprocess.run([sys.executable, PATCH, source, path, "--endian", endian],
                           check=True)
            assert path.read_bytes() == expected
        print("OK: Python CRC patcher, little- and big-endian")


if __name__ == "__main__":
    main()
