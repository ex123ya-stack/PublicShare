#!/usr/bin/env python3
"""Записать CRC-32 в образ после objcopy. Порядок байтов задаётся явно."""
import argparse
import struct
import zlib
from pathlib import Path


def patch(raw: bytes, endian: str) -> bytes:
    # Не пересобираем секции и не меняем padding целевого компилятора.
    image = bytearray(raw)
    header = struct.Struct({"big": ">IHH4I", "little": "<IHH4I"}[endian])
    if len(image) < header.size:
        raise ValueError("неполный заголовок")
    if header.unpack_from(image)[0] != 0xDEF1412:
        raise ValueError("проверьте сигнатуру и порядок байтов")
    # Поле crc — последнее 32-битное слово заголовка.
    offset = header.size - 4
    # Полностью пропускаем поле CRC, включая в расчёт все отступы.
    view = memoryview(image)
    checksum = zlib.crc32(view[:offset])
    checksum = zlib.crc32(view[header.size:], checksum)
    image[offset:header.size] = checksum.to_bytes(4, endian)
    return bytes(image)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--endian", required=True, choices=["big", "little"])
    args = parser.parse_args()
    try:
        args.output.write_bytes(patch(args.source.read_bytes(), args.endian))
    except (ValueError, OSError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
