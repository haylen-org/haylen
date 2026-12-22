import struct
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.repository import Repository
from haylen.core.version import Version
from haylen.native.elf_file import ElfFile


class ProductBinary:
    """Checks a prebuilt binary that a plugin puts into a product before the product exists: an ELF file of Linux or Android, a PE file of Windows, or a Mach-O file of an Apple platform, alone, in a framework or in each slice of a fat file. Each binary runs on the architecture of the target, holds no intermediate code of a compiler, whose meaning depends on the version of the compiler that reads it, runs on the oldest system of the target where the format records one, and on Android aligns every loaded segment to 16 KB pages, which Google Play requires of the 64-bit libraries of apps."""

    ELF_MACHINES: ClassVar[dict[str, str]] = {"x86_64": "EM_X86_64", "arm64": "EM_AARCH64", "arm64-v8a": "EM_AARCH64", "armeabi-v7a": "EM_ARM", "x86": "EM_386"}
    PE_MACHINES: ClassVar[dict[str, int]] = {"x86_64": 0x8664, "arm64": 0xAA64}
    MACHO_CPUS: ClassVar[dict[str, int]] = {"x86_64": 0x01000007, "arm64": 0x0100000C}
    # The format of the binaries of each system, by the names of `Target.system`, with the name of the system for people.
    # The format of the binaries of each system, by the names of `Target.system`, with the name of the system and of its binaries for people.
    FORMATS: ClassVar[dict[str, tuple[str, str, str]]] = {
        "windows": ("PE", "Windows", "PE files"),
        "linux": ("ELF", "Linux", "ELF files"),
        "android": ("ELF", "Android", "ELF files"),
        "macos": ("Mach-O", "macOS", "Mach-O files"),
        "catalyst": ("Mach-O", "Mac Catalyst", "Mach-O files"),
        "ios": ("Mach-O", "iOS", "Mach-O files"),
        "tvos": ("Mach-O", "tvOS", "Mach-O files"),
        "visionos": ("Mach-O", "visionOS", "Mach-O files"),
        "web": ("archive", "the web", "static archives of WebAssembly objects"),
    }
    ARCHIVE_MAGIC = b"!<arch>\n"
    WASM_MAGIC = b"\0asm"
    # The members of an archive that index or name its objects instead of holding one.
    ARCHIVE_INDEXES = frozenset({"/", "//", "/SYM64/", "__.SYMDEF", "__.SYMDEF SORTED"})
    # The 64-bit binary interfaces of Android, whose libraries Google Play requires aligned to pages of 16 KB.
    ANDROID_LARGE_PAGES = frozenset({"arm64-v8a", "x86_64"})
    PAGE = 16384
    # The section of an ELF file and the segment of a Mach-O file that hold the intermediate code of LLVM.
    ELF_BITCODE = ".llvmbc"
    MACHO_BITCODE = b"__LLVM"
    LC_SEGMENT_64 = 0x19
    LC_BUILD_VERSION = 0x32
    MACHO_MAGIC_64 = 0xFEEDFACF
    FAT_MAGIC = 0xCAFEBABE

    @staticmethod
    def check(path: Path, system: str, architecture: str, minimum: str | None, title: str) -> None:
        """Fails with a sentence that names the binary when it cannot run in the product of a target, where `title` names what brings it, such as the library of a plugin."""
        binary = ProductBinary.binary(path)
        data = binary.read_bytes()
        shown = f"{title} `{Repository.shown(binary)}`"
        ProductBinary.check_format(ProductBinary.format_of(data), system, shown)
        if data.startswith(b"\x7fELF"):
            ProductBinary.check_elf(ElfFile(data, shown), system, architecture, shown)
        elif data.startswith(b"MZ"):
            ProductBinary.check_pe(data, architecture, shown)
        elif data[:4] in (b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe"):
            ProductBinary.check_macho(data, architecture, minimum, shown)
        elif data.startswith(ProductBinary.ARCHIVE_MAGIC) and system == "web":
            ProductBinary.check_wasm_archive(data, shown)
        elif data.startswith(b"BC\xc0\xde"):
            raise InvalidManifestError(f"The {shown} holds the intermediate code of a compiler, which only the version of the compiler that wrote it reads. Ship it compiled to machine code.")
        else:
            raise InvalidManifestError(f"The {shown} is no binary of a system that Haylen knows. Ship an ELF, PE or Mach-O file.")

    @staticmethod
    def format_of(data: bytes) -> str | None:
        if data.startswith(b"\x7fELF"):
            return "ELF"
        if data.startswith(b"MZ"):
            return "PE"
        if data[:4] in (b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe"):
            return "Mach-O"
        if data.startswith(ProductBinary.ARCHIVE_MAGIC):
            return "archive"
        return None

    @staticmethod
    def check_format(found: str | None, system: str, shown: str) -> None:
        """Fails on a binary of another format than the one of the system, while the binaries of a port pass, whose format only the port knows."""
        expected = ProductBinary.FORMATS.get(system)
        if found is not None and expected is not None and found != expected[0]:
            article = "an" if found[0] in "AEIOU" else "a"
            raise InvalidManifestError(f"The {shown} is {article} {found} file, while {expected[1]} takes {expected[2]}. Name the file of {expected[1]} in its contribution.")

    @staticmethod
    def binary(path: Path) -> Path:
        """The binary of a file or of a framework bundle, whose binary takes the name of the bundle."""
        if path.suffix != ".framework":
            return path
        for candidate in (path / path.stem, path / "Versions" / "A" / path.stem):
            if candidate.is_file():
                return candidate
        raise InvalidManifestError(f'The framework `{Repository.shown(path)}` holds no binary named "{path.stem}". Ship the framework as its vendor builds it.')

    @staticmethod
    def check_elf(elf: ElfFile, system: str, architecture: str, shown: str) -> None:
        expected = ProductBinary.ELF_MACHINES.get(architecture)
        if expected is not None and elf.machine() != expected:
            raise InvalidManifestError(f'The {shown} runs on another machine than the architecture "{architecture}" of the target. Name the file of "{architecture}" in its "files".')
        if ProductBinary.ELF_BITCODE in elf.section_names():
            raise InvalidManifestError(f"The {shown} holds the intermediate code of a compiler, which only the version of the compiler that wrote it reads. Ship it without it.")
        if system == "android" and architecture in ProductBinary.ANDROID_LARGE_PAGES and min(elf.load_alignments(), default=ProductBinary.PAGE) < ProductBinary.PAGE:
            raise InvalidManifestError(
                f'The {shown} aligns its loaded segments to pages smaller than 16 KB, which Google Play refuses for the 64-bit libraries of apps. Ask its vendor for a build linked with 16 KB pages, such as with the linker option "-z max-page-size=16384".'
            )

    @staticmethod
    def check_wasm_archive(data: bytes, shown: str) -> None:
        """Checks that every object of a static archive is WebAssembly, which the linker of Emscripten joins into the module, and none the intermediate code of LLVM."""
        place = len(ProductBinary.ARCHIVE_MAGIC)
        while place + 60 <= len(data):
            name = data[place : place + 16].decode("ascii", "replace").strip()
            try:
                size = int(data[place + 48 : place + 58].decode("ascii").strip())
            except ValueError:
                raise InvalidManifestError(f"The {shown} is a damaged archive. Ship the file as its vendor builds it.") from None
            member = data[place + 60 : place + 60 + size]
            if name not in ProductBinary.ARCHIVE_INDEXES:
                if member.startswith(b"BC\xc0\xde"):
                    raise InvalidManifestError(
                        f"The {shown} holds the intermediate code of a compiler, which only the version of the compiler that wrote it reads. Ship it compiled to WebAssembly without link-time optimization."
                    )
                if not member.startswith(ProductBinary.WASM_MAGIC):
                    raise InvalidManifestError(f"The {shown} holds an object that is no WebAssembly. Ship an archive that Emscripten built.")
            place += 60 + size + size % 2

    @staticmethod
    def check_pe(data: bytes, architecture: str, shown: str) -> None:
        if len(data) < 0x40:
            raise InvalidManifestError(f"The {shown} is damaged or no PE file. Ship the file as its vendor builds it.")
        (header,) = struct.unpack_from("<I", data, 0x3C)
        if header + 6 > len(data) or data[header : header + 4] != b"PE\0\0":
            raise InvalidManifestError(f"The {shown} is damaged or no PE file. Ship the file as its vendor builds it.")
        (machine,) = struct.unpack_from("<H", data, header + 4)
        expected = ProductBinary.PE_MACHINES.get(architecture)
        if expected is not None and machine != expected:
            raise InvalidManifestError(f'The {shown} runs on another machine than the architecture "{architecture}" of the target. Name the file of "{architecture}" in its "files".')

    @staticmethod
    def check_macho(data: bytes, architecture: str, minimum: str | None, shown: str) -> None:
        slices = ProductBinary.macho_slices(data, shown)
        expected = ProductBinary.MACHO_CPUS.get(architecture)
        chosen = [offset for cpu, offset in slices if cpu == expected]
        if expected is not None and not chosen:
            raise InvalidManifestError(f'The {shown} holds no code of the architecture "{architecture}" of the target. Ship a file that holds it.')
        for offset in chosen or [offset for _, offset in slices]:
            bitcode, oldest = ProductBinary.macho_commands(data, offset, shown)
            if bitcode:
                raise InvalidManifestError(f"The {shown} holds the intermediate code of a compiler, which only the version of the compiler that wrote it reads. Ship it without it.")
            if minimum is not None and oldest is not None and Version.parse(oldest) > Version.parse(minimum):
                raise InvalidManifestError(
                    f"The {shown} runs on {oldest} or newer, and the app runs on {minimum}. Raise the oldest system version of the app, or ship a build of the binary for {minimum}."
                )

    @staticmethod
    def macho_slices(data: bytes, shown: str) -> list[tuple[int, int]]:
        """The processor and the place of every slice of a Mach-O file, one for a thin file."""
        try:
            (magic,) = struct.unpack_from(">I", data, 0)
            if magic != ProductBinary.FAT_MAGIC:
                (cpu,) = struct.unpack_from("<i", data, 4)
                return [(cpu, 0)]
            (count,) = struct.unpack_from(">I", data, 4)
            return [(struct.unpack_from(">i", data, 8 + index * 20)[0], struct.unpack_from(">I", data, 16 + index * 20)[0]) for index in range(count)]
        except struct.error:
            raise InvalidManifestError(f"The {shown} is damaged or no Mach-O file. Ship the file as its vendor builds it.") from None

    @staticmethod
    def macho_commands(data: bytes, offset: int, shown: str) -> tuple[bool, str | None]:
        """Whether a 64-bit slice holds the segment of intermediate code, and the oldest system version that it records."""
        try:
            magic, _, _, _, count, _, _, _ = struct.unpack_from("<IiiIIIII", data, offset)
            if magic != ProductBinary.MACHO_MAGIC_64:
                raise InvalidManifestError(f"The {shown} holds a slice that is no 64-bit Mach-O file, which no current Apple system runs. Ship a 64-bit build.")
            place = offset + 32
            bitcode = False
            oldest = None
            for _ in range(count):
                command, size = struct.unpack_from("<II", data, place)
                if command == ProductBinary.LC_SEGMENT_64 and data[place + 8 : place + 24].rstrip(b"\0") == ProductBinary.MACHO_BITCODE:
                    bitcode = True
                if command == ProductBinary.LC_BUILD_VERSION:
                    (version,) = struct.unpack_from("<I", data, place + 12)
                    oldest = f"{version >> 16}.{(version >> 8) & 0xFF}.{version & 0xFF}"
                if size < 8:
                    break
                place += size
            return bitcode, oldest
        except struct.error:
            raise InvalidManifestError(f"The {shown} is damaged or no Mach-O file. Ship the file as its vendor builds it.") from None
