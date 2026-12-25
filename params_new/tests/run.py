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
    start_a = 24 + len(first)
    start_b = start_a + len(a) + len(middle)
    desc_offset, data_offset = (start_b, start_a) if data_first else (start_a, start_b)
    hdr = struct.pack(order + "IHH4I", 0xDEF1412, count, align,
                      desc_offset, data_offset, size, 0)
    raw = hdr + first + a + middle + b + tail
    return raw[:20] + zlib.crc32(raw[:20] + raw[24:]).to_bytes(4, endian) + raw[24:]


def cases():
    valid = image(sys.byteorder)
    padded = image(sys.byteorder, padded=True)
    yield "missing", None
    yield "header_eof", valid[:23]
    yield "bad_truncated", valid[:-1]
    yield "crc_extra", valid + b"x"
    yield "padded", padded
    yield "short_reverse", image(sys.byteorder, data_first=True, padded=True)
    yield "io_gap", padded
    yield "eof_tail", padded
    yield "one", image(sys.byteorder, count=1)
    yield "many", image(sys.byteorder, count=65535, data_first=True)
    yield "reverse", image(sys.byteorder, data_first=True)
    yield "reverse_padded", image(sys.byteorder, data_first=True, padded=True)
    yield "crc_legacy", valid[:20] + zlib.crc32(valid[:20] + bytes(4) + valid[24:]).to_bytes(4, sys.byteorder) + valid[24:]
    yield "large", image(sys.byteorder, size=40000)
    yield "align1", image(sys.byteorder, align=1)
    for name in ("normal", "short", "nomem", "zero_addr", "misaligned",
                 "free_align", "free_env", "free_close", "retry_close",
                  "io", "eof", "env", "retry", "close",
                 "open_intr", "stat_intr", "stat_error", "io_close", "io_close_free", "desc_eof"):
        yield name, valid

    for name, pos in (("crc_header", 20), ("crc_desc", 37), ("crc_gap", 24),
                      ("crc_data", -4), ("crc_tail", -1)):
        buf = bytearray(padded)
        buf[pos] ^= 1
        yield name, buf

    # Поменять допустимое поле заголовка без обновления CRC.
    buf = bytearray(valid)
    buf[6:8] = (32).to_bytes(2, sys.byteorder)
    yield "crc_alignment", buf

    for name, pos, width, value in (
        ("magic", 0, 4, 0), ("count", 4, 2, 0),
        ("offset", 8, 4, 0xFFFFFFFF), ("overlap", 12, 4, 32),
        ("length", 16, 4, 0xFFFFFFFF), ("alignment", 6, 2, 3),
        ("zero", 6, 2, 0), ("too_aligned", 6, 2, 8192)):
        buf = bytearray(valid)
        buf[pos:pos + width] = value.to_bytes(width, sys.byteorder)
        yield "bad_" + name, buf

    # Повреждённые срезы с правильной CRC должны отклоняться до публикации.
    for pos, width, value in ((24, 4, 0xFFFFFFFF), (28, 2, 5)):
        buf = bytearray(valid)
        buf[pos:pos + width] = value.to_bytes(width, sys.byteorder)
        buf[20:24] = zlib.crc32(buf[:20] + buf[24:]).to_bytes(4, sys.byteorder)
        yield "slice", buf


def main():
    binary = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as work:
        for api, filename in (("legacy", "params.bin"), ("mask", "alternate.bin")):
            path = Path(work) / filename
            for number, (name, content) in enumerate(cases(), 1):
                if content is not None:
                    path.write_bytes(content)
                subprocess.run([binary, name, api], cwd=work, check=True)
            print(f"OK: {number} {api} scenarios ({sys.byteorder}-endian host)")

        # Проверяем CLI упаковщика независимо от порядка байтов хоста.
        source = Path(work) / "params.raw"
        for endian in ("little", "big"):
            expected = image(endian, padded=True)
            source.write_bytes(expected[:20] + b"test" + expected[24:])
            subprocess.run([sys.executable, PATCH, source, path, "--endian", endian],
                           check=True)
            assert path.read_bytes() == expected
        print("OK: Python CRC patcher, little- and big-endian")


if __name__ == "__main__":
    main()
