import struct
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.repository import Repository
from haylen.core.version import Version
from haylen.model.target import Target
from haylen.native.elf_file import ElfFile


class ProductBinary:
    """Checks a prebuilt binary that a plugin puts into a product before the product exists: an ELF file of Linux or Android, a PE file of Windows, or a Mach-O file of an Apple platform, alone, in a framework or in each slice of a fat file. Each binary runs on the architecture of the target, holds no intermediate code of a compiler, whose meaning depends on the version of the compiler that reads it, runs on the oldest system of the target where the format records one, and on Android aligns every loaded segment to 16 KB pages, which Google Play requires of the 64-bit libraries of apps."""

    ELF_MACHINES: ClassVar[dict[str, str]] = {"x86_64": "EM_X86_64", "arm64": "EM_AARCH64", "arm64-v8a": "EM_AARCH64", "armeabi-v7a": "EM_ARM", "x86": "EM_386"}
    PE_MACHINES: ClassVar[dict[str, int]] = {"x86_64": 0x8664, "arm64": 0xAA64}
    MACHO_CPUS: ClassVar[dict[str, int]] = {"x86_64": 0x01000007, "arm64": 0x0100000C}
    # The format of the binaries of each system, by the names of `Target.system`, with the name of the system and of its binaries for people.
    FORMATS: ClassVar[dict[str, tuple[tuple[str, ...], str, str]]] = {
        "windows": (("PE",), "Windows", "PE files"),
        "linux": (("ELF",), "Linux", "ELF files"),
        "android": (("ELF",), "Android", "ELF files"),
        "macos": (("Mach-O", "archive"), "macOS", "Mach-O files and static archives of them"),
        "catalyst": (("Mach-O", "archive"), "Mac Catalyst", "Mach-O files and static archives of them"),
        "ios": (("Mach-O", "archive"), "iOS", "Mach-O files and static archives of them"),
        "tvos": (("Mach-O", "archive"), "tvOS", "Mach-O files and static archives of them"),
        "visionos": (("Mach-O", "archive"), "visionOS", "Mach-O files and static archives of them"),
        "web": (("archive",), "the web", "static archives of WebAssembly objects"),
    }
    ARCHIVE_MAGIC = b"!<arch>\n"
    WASM_MAGIC = b"\0asm"
    # The names of the members of an archive that index or name its objects instead of holding one, without the slash that ends a name of the common format.
    ARCHIVE_NAMES = frozenset({"", "/", "/SYM64", "__.SYMDEF", "__.SYMDEF SORTED", "__.SYMDEF_64", "__.SYMDEF_64 SORTED"})
    # The 64-bit binary interfaces of Android, whose libraries Google Play requires aligned to pages of 16 KB.
    ANDROID_LARGE_PAGES = frozenset({"arm64-v8a", "x86_64"})
    PAGE = 16384
    # The section of an ELF file and the segment of a Mach-O file that hold the intermediate code of LLVM.
    ELF_BITCODE = ".llvmbc"
    MACHO_BITCODE = b"__LLVM"
    BITCODE_MAGIC = b"BC\xc0\xde"
    MH_DYLIB = 6
    # The platform that the build version of a Mach-O file records for each system and environment of a target.
    MACHO_PLATFORMS: ClassVar[dict[tuple[str, str], int]] = {
        ("macos", "host"): 1,
        ("ios", "device"): 2,
        ("tvos", "device"): 3,
        ("catalyst", "host"): 6,
        ("ios", "simulator"): 7,
        ("tvos", "simulator"): 8,
        ("visionos", "device"): 11,
        ("visionos", "simulator"): 12,
    }
    LC_SEGMENT_64 = 0x19
    LC_BUILD_VERSION = 0x32
    MACHO_MAGIC_64 = 0xFEEDFACF
    FAT_MAGIC = 0xCAFEBABE

    @staticmethod
    def check(path: Path, target: Target, title: str) -> None:
        """Fails with a sentence that names the binary when it cannot run in the product of a target that builds one architecture, where `title` names what brings it, such as the library of a plugin."""
        binary = ProductBinary.binary(path)
        data = binary.read_bytes()
        shown = f"{title} `{Repository.shown(binary)}`"
        found = ProductBinary.format_of(data)
        ProductBinary.check_format(found, target.system, shown)
        if found == "ELF":
            ProductBinary.check_elf(ElfFile(data, shown), target.system, target.architecture, shown)
        elif found == "PE":
            ProductBinary.check_pe(data, target.architecture, shown)
        elif target.system == "web" and found == "archive":
            ProductBinary.check_wasm_archive(data, shown)
        elif found in ("Mach-O", "archive"):
            ProductBinary.check_macho(data, target, shown)
        elif data.startswith(ProductBinary.BITCODE_MAGIC):
            raise InvalidManifestError(f"The {shown} holds the intermediate code of a compiler, which only the version of the compiler that wrote it reads. Ship it compiled to machine code.")
        else:
            raise InvalidManifestError(f"The {shown} is no binary of a system that Haylen knows. Ship an ELF, PE or Mach-O file.")

    @staticmethod
    def is_dynamic(path: Path) -> bool:
        """Whether a Mach-O binary, alone or in a framework, is a dynamic library, which the app embeds, while a static library links into the app."""
        data = ProductBinary.binary(path).read_bytes()
        if data.startswith(ProductBinary.ARCHIVE_MAGIC):
            return False
        offset = ProductBinary.macho_slices(data, Repository.shown(path))[0][1]
        return not data.startswith(ProductBinary.ARCHIVE_MAGIC, offset) and struct.unpack_from("<I", data, offset + 12)[0] == ProductBinary.MH_DYLIB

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
        if found is not None and expected is not None and found not in expected[0]:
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
        for start, end in ProductBinary.archive_members(data, 0, len(data), shown):
            if data.startswith(ProductBinary.BITCODE_MAGIC, start):
                raise InvalidManifestError(
                    f"The {shown} holds the intermediate code of a compiler, which only the version of the compiler that wrote it reads. Ship it compiled to WebAssembly without link-time optimization."
                )
            if not data.startswith(ProductBinary.WASM_MAGIC, start) or start >= end:
                raise InvalidManifestError(f"The {shown} holds an object that is no WebAssembly. Ship an archive that Emscripten built.")

    @staticmethod
    def archive_members(data: bytes, begin: int, end: int, shown: str) -> list[tuple[int, int]]:
        """The start and the end of the content of every member of a static archive between `begin` and `end` that holds an object, without the members that index or name the objects, where a member of the format of BSD keeps its name at the start of its content."""
        members = []
        place = begin + len(ProductBinary.ARCHIVE_MAGIC)
        while place + 60 <= end:
            name = data[place : place + 16].decode("ascii", "replace").strip()
            try:
                size = int(data[place + 48 : place + 58].decode("ascii").strip())
                start = place + 60
                if name.startswith("#1/"):
                    length = int(name[3:])
                    name = data[start : start + length].rstrip(b"\0").decode("ascii", "replace")
                    start += length
            except ValueError:
                raise InvalidManifestError(f"The {shown} is a damaged archive. Ship the file as its vendor builds it.") from None
            if place + 60 + size > end:
                raise InvalidManifestError(f"The {shown} is a damaged archive. Ship the file as its vendor builds it.")
            if name.rstrip("/") not in ProductBinary.ARCHIVE_NAMES:
                members.append((start, place + 60 + size))
            place += 60 + size + size % 2
        return members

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
    def check_macho(data: bytes, target: Target, shown: str) -> None:
        """Checks the objects of the architecture of the target in a Mach-O file or a static archive of Mach-O objects, either alone or in the slices of a fat file."""
        architecture = target.architecture
        expected = ProductBinary.MACHO_CPUS.get(architecture)
        objects = ProductBinary.macho_objects(data, shown)
        chosen = [offset for cpu, offset in objects if cpu == expected]
        if expected is not None and not chosen:
            raise InvalidManifestError(f'The {shown} holds no code of the architecture "{architecture}" of the target. Ship a file that holds it.')
        platform = ProductBinary.MACHO_PLATFORMS.get((target.system, target.environment.value))
        for offset in chosen or [offset for _, offset in objects]:
            bitcode, versions = ProductBinary.macho_commands(data, offset, shown)
            if bitcode:
                raise InvalidManifestError(f"The {shown} holds the intermediate code of a compiler, which only the version of the compiler that wrote it reads. Ship it without it.")
            oldest = versions.get(platform) if platform is not None else None
            if platform is not None and versions and oldest is None:
                raise InvalidManifestError(
                    f'The {shown} is built for another Apple platform than the target "{target.name}". Name the file of "{target.name}" in its contribution, or an xcframework that holds it.'
                )
            minimum = target.minimum_system_version
            if oldest is not None and Version.parse(oldest) > Version.parse(minimum):
                raise InvalidManifestError(
                    f"The {shown} runs on {oldest} or newer, and the app runs on {minimum}. Raise the oldest system version of the app, or ship a build of the binary for {minimum}."
                )

    @staticmethod
    def macho_slices(data: bytes, shown: str) -> list[tuple[int, int, int]]:
        """The processor, the start and the end of every slice of a Mach-O file or a static archive, one for a thin file."""
        try:
            (magic,) = struct.unpack_from(">I", data, 0)
            if magic != ProductBinary.FAT_MAGIC:
                cpu = -1 if data.startswith(ProductBinary.ARCHIVE_MAGIC) else struct.unpack_from("<i", data, 4)[0]
                return [(cpu, 0, len(data))]
            (count,) = struct.unpack_from(">I", data, 4)
            slices = []
            for index in range(count):
                cpu, _, offset, size = struct.unpack_from(">iiII", data, 8 + index * 20)
                slices.append((cpu, offset, offset + size))
            return slices
        except struct.error:
            raise InvalidManifestError(f"The {shown} is damaged or no Mach-O file. Ship the file as its vendor builds it.") from None

    @staticmethod
    def macho_objects(data: bytes, shown: str) -> list[tuple[int, int]]:
        """The processor and the place of every Mach-O object of a file: each slice, or each member of the static archive that a slice holds."""
        objects = []
        for cpu, start, end in ProductBinary.macho_slices(data, shown):
            if not data.startswith(ProductBinary.ARCHIVE_MAGIC, start):
                objects.append((cpu, start))
                continue
            for member, _ in ProductBinary.archive_members(data, start, end, shown):
                if data.startswith(ProductBinary.BITCODE_MAGIC, member):
                    raise InvalidManifestError(f"The {shown} holds the intermediate code of a compiler, which only the version of the compiler that wrote it reads. Ship it without it.")
                try:
                    magic, member_cpu = struct.unpack_from("<Ii", data, member)
                except struct.error:
                    raise InvalidManifestError(f"The {shown} is a damaged archive. Ship the file as its vendor builds it.") from None
                if magic != ProductBinary.MACHO_MAGIC_64:
                    raise InvalidManifestError(f"The {shown} holds an object that is no 64-bit Mach-O file. Ship a static library of 64-bit objects as its vendor builds it.")
                objects.append((member_cpu, member))
        return objects

    @staticmethod
    def macho_commands(data: bytes, offset: int, shown: str) -> tuple[bool, dict[int, str]]:
        """Whether a 64-bit Mach-O object holds the segment of intermediate code, and the oldest system version that it records for each platform it runs on, which a binary for macOS and Mac Catalyst records twice."""
        try:
            magic, _, _, _, count, _, _, _ = struct.unpack_from("<IiiIIIII", data, offset)
            if magic != ProductBinary.MACHO_MAGIC_64:
                raise InvalidManifestError(f"The {shown} holds a slice that is no 64-bit Mach-O file, which no current Apple system runs. Ship a 64-bit build.")
            place = offset + 32
            bitcode = False
            versions = {}
            for _ in range(count):
                command, size = struct.unpack_from("<II", data, place)
                if command == ProductBinary.LC_SEGMENT_64 and data[place + 8 : place + 24].rstrip(b"\0") == ProductBinary.MACHO_BITCODE:
                    bitcode = True
                if command == ProductBinary.LC_BUILD_VERSION:
                    platform, version = struct.unpack_from("<II", data, place + 8)
                    versions[platform] = f"{version >> 16}.{(version >> 8) & 0xFF}.{version & 0xFF}"
                if size < 8:
                    break
                place += size
            return bitcode, versions
        except struct.error:
            raise InvalidManifestError(f"The {shown} is damaged or no Mach-O file. Ship the file as its vendor builds it.") from None
