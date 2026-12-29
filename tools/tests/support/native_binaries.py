import io
import struct
import zipfile
from collections.abc import Mapping, Sequence
from pathlib import Path


class NativeBinaries:
    """Writes the smallest binaries that the verification of Android apps and the check of prebuilt product binaries read: a class file with native methods, an Android library that holds such classes, ELF files with any sections, a shared library whose dynamic symbol table defines some symbols and needs others and whose dynamic section needs some libraries, or a file of one loaded segment, a PE file and a Mach-O file."""

    NATIVE = 0x0100
    PUBLIC = 0x0001
    # The types of the sections and the tag of a needed library that the files of the tests hold.
    SYMBOLS = 2
    STRINGS = 3
    DYNAMIC = 6
    NOTE = 7
    DYNAMIC_SYMBOLS = 11
    NEEDED = 1
    # The types of the sections of the versions of symbols, the ones that the file needs and the one of each symbol.
    VERSIONS_NEEDED = 0x6FFFFFFE
    SYMBOL_VERSIONS = 0x6FFFFFFF
    # A constant of a long, which takes two entries of the constant pool, and an attribute, so the reader skips both.
    LONG = 5

    @staticmethod
    def constant(pool: list[bytes], entry: bytes) -> int:
        """Adds a constant to a pool and returns its index, which counts from one."""
        pool.append(entry)
        return len(pool)

    @staticmethod
    def text(pool: list[bytes], value: str) -> int:
        encoded = value.encode("utf-8")
        return NativeBinaries.constant(pool, b"\x01" + struct.pack(">H", len(encoded)) + encoded)

    @staticmethod
    def class_file(name: str, methods: Sequence[tuple[str, str, bool]]) -> bytes:
        """A class of the binary name `name` with a field and methods of a name, a descriptor and whether they are native, whose pool also holds a long, which takes two entries."""
        pool: list[bytes] = []
        this_class = NativeBinaries.constant(pool, b"\x07" + struct.pack(">H", NativeBinaries.text(pool, name)))
        NativeBinaries.constant(pool, bytes([NativeBinaries.LONG]) + struct.pack(">q", 1))
        pool.append(b"")
        attribute = NativeBinaries.text(pool, "Code")
        field = struct.pack(">HHHH", NativeBinaries.PUBLIC, NativeBinaries.text(pool, "count"), NativeBinaries.text(pool, "I"), 1) + struct.pack(">HI", attribute, 2) + bytes(2)

        encoded = []
        for method, descriptor, native in methods:
            flags = NativeBinaries.PUBLIC | (NativeBinaries.NATIVE if native else 0)
            body = b"" if native else struct.pack(">HI", attribute, 2) + bytes(2)
            encoded.append(struct.pack(">HHHH", flags, NativeBinaries.text(pool, method), NativeBinaries.text(pool, descriptor), 0 if native else 1) + body)

        header = bytes.fromhex("cafebabe") + struct.pack(">HHH", 0, 65, len(pool) + 1)
        members = struct.pack(">HHHH", NativeBinaries.PUBLIC, this_class, 0, 0) + struct.pack(">H", 1) + field + struct.pack(">H", len(methods)) + b"".join(encoded)
        return header + b"".join(pool) + members + struct.pack(">H", 0)

    @staticmethod
    def library(path: Path, classes: Mapping[str, bytes]) -> Path:
        """An Android library whose `classes.jar` holds the classes by their binary names."""
        jar = io.BytesIO()
        with zipfile.ZipFile(jar, "w") as archive:
            for name, data in classes.items():
                archive.writestr(f"{name}.class", data)
        path.parent.mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(path, "w") as archive:
            archive.writestr("classes.jar", jar.getvalue())
        return path

    @staticmethod
    def sections(sections: Sequence[tuple[str, int, bytes, int]], wide: bool = True) -> bytes:
        """An ELF file of 64-bit or 32-bit in little endian with these sections, each a name, a type, its content and the index of the section it links, after the empty section and before the table of the names."""
        layout = "<IIQQQQIIQQ" if wide else "<IIIIIIIIII"
        entry_sizes = {NativeBinaries.SYMBOL_VERSIONS: 2, NativeBinaries.SYMBOLS: 24 if wide else 16, NativeBinaries.DYNAMIC_SYMBOLS: 24 if wide else 16, NativeBinaries.DYNAMIC: 16 if wide else 8}
        named = [*sections, (".shstrtab", NativeBinaries.STRINGS, b"", 0)]
        names = b"\0"
        positions = []
        for name, *_ in named:
            positions.append(len(names))
            names += name.encode() + b"\0"
        contents = [content for _, _, content, _ in sections] + [names]

        header_size = 64 if wide else 52
        offset = header_size
        headers = [struct.pack(layout, *([0] * 10))]
        for (_, kind, _, link), content, position in zip(named, contents, positions, strict=True):
            headers.append(struct.pack(layout, position, kind, 0, 0, offset, len(content), link, 1 if kind == NativeBinaries.VERSIONS_NEEDED else 0, 1, entry_sizes.get(kind, 0)))
            offset += len(content)
        section_size = struct.calcsize(layout)
        identification = b"\x7fELF" + bytes([2 if wide else 1, 1, 1]) + bytes(9)
        if wide:
            header = identification + struct.pack("<HHIQQQIHHHHHH", 3, 183, 1, 0, 0, offset, 0, header_size, 0, 0, section_size, len(headers), len(headers) - 1)
        else:
            header = identification + struct.pack("<HHIIIIIHHHHHH", 3, 40, 1, 0, 0, offset, 0, header_size, 0, 0, section_size, len(headers), len(headers) - 1)
        return header + b"".join(contents) + b"".join(headers)

    @staticmethod
    def elf(defined: Sequence[str], needed: Sequence[str] = (), wide: bool = True, libraries: Sequence[str] = ()) -> bytes:
        """A shared library of 64-bit or 32-bit ELF in little endian, whose dynamic symbols define `defined` and leave `needed` undefined, and whose dynamic section needs `libraries`."""
        strings = b"\0"
        offsets = {}
        for name in [*defined, *needed, *libraries]:
            offsets[name] = len(strings)
            strings += name.encode("utf-8") + b"\0"

        symbol_format = "<IBBHQQ" if wide else "<IIIBBH"
        table = struct.pack(symbol_format, 0, 0, 0, 0, 0, 0)
        for name, section in [*((name, 1) for name in defined), *((name, 0) for name in needed)]:
            values = (offsets[name], 0x12, 0, section, 0x1000, 0) if wide else (offsets[name], 0x1000, 0, 0x12, 0, section)
            table += struct.pack(symbol_format, *values)
        entry_format = "<qQ" if wide else "<iI"
        dynamic = b"".join(struct.pack(entry_format, NativeBinaries.NEEDED, offsets[name]) for name in libraries) + struct.pack(entry_format, 0, 0)
        return NativeBinaries.sections([(".dynstr", NativeBinaries.STRINGS, strings, 0), (".dynsym", NativeBinaries.DYNAMIC_SYMBOLS, table, 1), (".dynamic", NativeBinaries.DYNAMIC, dynamic, 1)], wide)

    @staticmethod
    def versioned(library: str, symbols: Mapping[str, str]) -> bytes:
        """A 64-bit shared library that needs symbols of versions of a library, such as `fmod` of `GLIBC_2.38`."""
        strings = b"\0"
        offsets = {}
        for name in [library, *symbols, *symbols.values()]:
            offsets[name] = len(strings)
            strings += name.encode("utf-8") + b"\0"

        numbers = {version: index + 2 for index, version in enumerate(dict.fromkeys(symbols.values()))}
        table = bytes(24) + b"".join(struct.pack("<IBBHQQ", offsets[name], 0x12, 0, 0, 0, 0) for name in symbols)
        needed = struct.pack("<HHIII", 1, len(numbers), offsets[library], 16, 0)
        for index, (version, number) in enumerate(numbers.items()):
            needed += struct.pack("<IHHII", 0, 0, number, offsets[version], 16 if index + 1 < len(numbers) else 0)
        of_symbols = struct.pack(f"<{len(symbols) + 1}H", 0, *(numbers[version] for version in symbols.values()))
        return NativeBinaries.sections(
            [
                (".dynstr", NativeBinaries.STRINGS, strings, 0),
                (".dynsym", NativeBinaries.DYNAMIC_SYMBOLS, table, 1),
                (".gnu.version", NativeBinaries.SYMBOL_VERSIONS, of_symbols, 2),
                (".gnu.version_r", NativeBinaries.VERSIONS_NEEDED, needed, 1),
            ]
        )

    @staticmethod
    def build_id(identity: bytes) -> tuple[str, int, bytes, int]:
        """The section with the identity that a linker writes into an ELF file."""
        return ".note.gnu.build-id", NativeBinaries.NOTE, struct.pack("<III", 4, len(identity), 3) + b"GNU\0" + identity, 0

    @staticmethod
    def loaded(machine: int, alignment: int, section: str | None = None) -> bytes:
        """A 64-bit ELF file in little endian for an ELF machine number, such as 62 for x86-64 or 183 for AArch64, with one loaded segment of this alignment and, when `section` names one, that section."""
        body = NativeBinaries.sections([(section, 1, b"code", 0)] if section else [])
        program = struct.pack("<IIQQQQQQ", 1, 5, 0, 0, 0, len(body), len(body), alignment)
        header = bytearray(body[:64])
        struct.pack_into("<H", header, 18, machine)
        struct.pack_into("<Q", header, 32, len(body))
        struct.pack_into("<H", header, 54, len(program))
        struct.pack_into("<H", header, 56, 1)
        return bytes(header) + body[64:] + program

    @staticmethod
    def pe(machine: int) -> bytes:
        """The headers of a PE file for a machine number, such as 0x8664 for x64 or 0xAA64 for ARM64."""
        return b"MZ" + bytes(0x3A) + struct.pack("<I", 0x40) + b"PE\0\0" + struct.pack("<H", machine) + bytes(18)

    @staticmethod
    def macho(cpus: Sequence[int], minimum: tuple[int, int, int] = (11, 0, 0), bitcode: bool = False, platform: int = 1, filetype: int = 6) -> bytes:
        """A 64-bit Mach-O file of one slice for each processor type, a fat file for several, whose slices are of the file type, a dynamic library by default, record the oldest system version of the platform, macOS by default, and hold the segment of intermediate code of LLVM when `bitcode` says so."""
        version = (minimum[0] << 16) | (minimum[1] << 8) | minimum[2]
        commands = struct.pack("<IIIIII", 0x32, 24, platform, version, version, 0)
        if bitcode:
            commands += struct.pack("<II16sQQQQiiII", 0x19, 72, b"__LLVM", 0, 0, 0, 0, 0, 0, 0, 0)
        thin = [struct.pack("<IiiIIIII", 0xFEEDFACF, cpu, 0, filetype, 2 if bitcode else 1, len(commands), 0, 0) + commands for cpu in cpus]
        if len(thin) == 1:
            return thin[0]
        offset = 8 + 20 * len(thin)
        entries = b""
        for cpu, slice_bytes in zip(cpus, thin, strict=True):
            entries += struct.pack(">iiIII", cpu, 0, offset, len(slice_bytes), 0)
            offset += len(slice_bytes)
        return struct.pack(">II", 0xCAFEBABE, len(thin)) + entries + b"".join(thin)

    @staticmethod
    def archive(members: Sequence[tuple[str, bytes]]) -> bytes:
        """A static archive of the common format of `ar` with these members, each a name and its content."""
        data = b"!<arch>\n"
        for name, content in members:
            data += f"{name + '/':<16}{0:<12}{0:<6}{0:<6}{644:<8}{len(content):<10}`\n".encode() + content + (b"\n" if len(content) % 2 else b"")
        return data
