import os
import struct
import sys
import time
from collections.abc import Iterator
from pathlib import Path, PurePosixPath


class ObjectSources:
    """Compares the source that each object of the build trees names inside with the source that its file name gives, so an object that the compiler cache handed over for another source fails the job, since one that still links would leave a green test without a value. It reads the objects of Linux and Android, those of ELF, whose symbols name their source, and those of link-time optimization, whose LLVM bitcode names it in the table of its symbols."""

    ELF = b"\x7fELF"
    BITCODE = b"BC\xc0\xde"
    SYMBOL_TABLE = 2
    SOURCE_SYMBOL = 4
    # The blocks of a bitcode file that hold the table of its symbols and the texts that the table names.
    TEXTS = 23
    SYMBOLS = 25
    # The place of the name of the source in the header of the table, after the version, the producer, four ranges and the target.
    SOURCE_NAME = 4 + 8 + 4 * 8 + 8

    @staticmethod
    def main() -> None:
        started = time.monotonic()
        compared = unnamed = 0
        swapped = []
        for path in ObjectSources.objects(Path(sys.argv[1])):
            named = ObjectSources.source(path)
            if named is None:
                unnamed += 1
                continue
            compared += 1
            # CMake names the object of its own probes of a compiler after the source without its ending.
            if path.name.removesuffix(".o") not in (named, PurePosixPath(named).stem):
                swapped.append((path, named))

        print(f"- {compared} objects name the source that they were compiled from, and {unnamed} name none. Comparing them took {time.monotonic() - started:.1f} seconds.")
        for path, named in swapped:
            print(
                f"::error::The object `{path.as_posix()}` was compiled from `{named}`, so the compiler cache handed over the object of another source. Delete that object of the cache and run the job again."
            )
        if swapped:
            sys.exit(1)

    @staticmethod
    def objects(root: Path) -> Iterator[Path]:
        """The objects that CMake compiled, whose file names are those of their sources with the ending `.o`."""
        for folder, _, files in os.walk(root):
            if "CMakeFiles" in Path(folder).parts:
                yield from (Path(folder, name) for name in sorted(files) if name.endswith(".o"))

    @staticmethod
    def source(path: Path) -> str | None:
        """The file name of the source that an object names, or nothing for an object of another format or without the name, such as one of an assembly source."""
        data = path.read_bytes()
        named = None
        if data.startswith(ObjectSources.ELF):
            named = ObjectSources.source_of_elf(data)
        elif data.startswith(ObjectSources.BITCODE):
            named = ObjectSources.source_of_bitcode(data)
        return PurePosixPath(named.decode("utf-8")).name if named else None

    @staticmethod
    def source_of_elf(data: bytes) -> bytes | None:
        """The name of the symbol that stands for the source, in the 64-bit and the 32-bit form of ELF."""
        wide = data[4] == 2
        header, section, symbol = ("<Q", "<IIQQQQII", "<IBBHQQ") if wide else ("<I", "<IIIIIIII", "<IIIBBH")
        (table,) = struct.unpack_from(header, data, 40 if wide else 32)
        entry, count = struct.unpack_from("<HH", data, 58 if wide else 46)
        # A file with more sections than the header counts tells their number in the first one.
        count = count or struct.unpack_from(section, data, table)[5]
        sections = [struct.unpack_from(section, data, table + index * entry) for index in range(count)]
        for part in sections:
            if part[1] != ObjectSources.SYMBOL_TABLE:
                continue
            for fields in struct.iter_unpack(symbol, data[part[4] : part[4] + part[5]]):
                if fields[1 if wide else 3] & 15 == ObjectSources.SOURCE_SYMBOL:
                    texts = sections[part[6]][4]
                    return ObjectSources.text(data, texts + fields[0])
        return None

    @staticmethod
    def text(data: bytes, start: int) -> bytes:
        return data[start : data.index(b"\0", start)]

    @staticmethod
    def source_of_bitcode(data: bytes) -> bytes | None:
        blobs = dict(ObjectSources.blobs(data))
        symbols, texts = blobs.get(ObjectSources.SYMBOLS), blobs.get(ObjectSources.TEXTS)
        if symbols is None or texts is None:
            return None
        start, size = struct.unpack_from("<II", symbols, ObjectSources.SOURCE_NAME)
        return texts[start : start + size]

    @staticmethod
    def blobs(data: bytes) -> Iterator[tuple[int, bytes]]:
        """The bytes of each block at the top of a bitcode file that holds one blob alone, by the number of the block. The two bits that open a block, its number in eight bits and the width of its codes in four fill the first word with zeros behind them, and the count of its words follows."""
        place = 4
        while place + 8 <= len(data):
            word, count = struct.unpack_from("<II", data, place)
            block = word >> 2 & 255
            if block in (ObjectSources.TEXTS, ObjectSources.SYMBOLS):
                yield block, ObjectSources.blob(data, place + 8)
            place += 8 + count * 4

    @staticmethod
    def blob(data: bytes, start: int) -> bytes:
        """The blob behind the definition of its record, whose size stands in groups of six bits, each with five of the size and one that tells whether another follows."""
        bits = int.from_bytes(data[start : start + 16], "little")
        # The definition takes 3 bits for its code, 5 for the count of its parts, 9 for the number of the record and 4 for the kind of the blob, and the record opens with 3 bits.
        place = 3 + 5 + 9 + 4 + 3
        size = shift = 0
        while True:
            group = bits >> place & 63
            place += 6
            size |= (group & 31) << shift
            shift += 5
            if group < 32:
                break
        first = start + (place + 31) // 32 * 4
        return data[first : first + size]


if __name__ == "__main__":
    ObjectSources.main()
