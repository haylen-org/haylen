import io
import struct
from pathlib import Path
from typing import ClassVar

from elftools.common.exceptions import ELFError, ELFParseError
from elftools.dwarf.dwarfinfo import DWARFInfo
from elftools.elf.dynamic import DynamicSection
from elftools.elf.elffile import ELFFile
from elftools.elf.gnuversions import GNUVerNeedSection, GNUVerSymSection
from elftools.elf.sections import NoteSection, SymbolTableSection

from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository
from haylen.native.symbol_resolution import SymbolResolution


class ElfFile:
    """An ELF file, such as the executable of a Linux app, its debug file or a library of an Android app, read with pyelftools: the sections that only an unstripped file holds, the symbols that its dynamic symbol table defines, which the dynamic linker and the `System.loadLibrary` of Java find, the libraries that its dynamic section needs with the versions of their symbols, and the function of the engine that the verification resolves through its symbol table and the DWARF line program of the unit that covers it, as crash reporting tools of Python read them. The file is hostile input, so a damaged one fails with its origin instead of giving a wrong answer.

    ```python
    library = ElfFile(apk.read("lib/arm64-v8a/libhaylen-app.so"), '"lib/arm64-v8a/libhaylen-app.so" of the APK')
    needed = library.needed_libraries()
    ```
    """

    # The machine of 32-bit ARM, whose functions in Thumb code mark their addresses with the lowest bit.
    ARM = "EM_ARM"
    # The sections that only an unstripped file holds: its symbol table and its debug information.
    UNSTRIPPED = (".symtab", ".debug_")
    # What pyelftools raises on bytes that are no ELF file or that point past their end.
    DAMAGED: ClassVar[tuple[type[Exception], ...]] = (ELFError, ELFParseError, IndexError, KeyError, ValueError, struct.error)

    def __init__(self, data: bytes, origin: str) -> None:
        """Reads the bytes of an ELF file, with how messages name it, such as a path in backticks or an entry of an archive."""
        self.origin = origin
        try:
            self.elf = ELFFile(io.BytesIO(data))
        except ElfFile.DAMAGED as error:
            raise self.damaged() from error

    @staticmethod
    def read(path: Path) -> ElfFile:
        return ElfFile(path.read_bytes(), f"`{Repository.shown(path)}`")

    def damaged(self) -> BuildError:
        return BuildError(f"The binary {self.origin} is damaged or no ELF file. Build the app again.")

    def unstripped_sections(self) -> list[str]:
        """The sections that a stripped release no longer holds, its symbol table and its debug information."""
        try:
            return [section.name for section in self.elf.iter_sections() if section.name.startswith(ElfFile.UNSTRIPPED)]
        except ElfFile.DAMAGED as error:
            raise self.damaged() from error

    def defined_symbols(self) -> set[str]:
        """The names of the symbols that the dynamic symbol table defines, which a stripped release library keeps."""
        try:
            tables = [section for section in self.elf.iter_sections() if isinstance(section, SymbolTableSection) and section["sh_type"] == "SHT_DYNSYM"]
            return {symbol.name for table in tables for symbol in table.iter_symbols() if symbol.name and symbol["st_shndx"] != "SHN_UNDEF"}
        except ElfFile.DAMAGED as error:
            raise self.damaged() from error

    def build_id(self) -> str | None:
        """The identity that the linker wrote into the file, which a stripped copy of it keeps, or nothing when the linker wrote none."""
        try:
            notes = [note for section in self.elf.iter_sections() if isinstance(section, NoteSection) for note in section.iter_notes()]
            return next((str(note["n_desc"]) for note in notes if note["n_type"] == "NT_GNU_BUILD_ID"), None)
        except ElfFile.DAMAGED as error:
            raise self.damaged() from error

    def machine(self) -> str:
        """The machine that the file runs on as ELF names it, such as `EM_AARCH64` or `EM_X86_64`."""
        return str(self.elf["e_machine"])

    def load_alignments(self) -> list[int]:
        """The alignment of every segment that the dynamic linker loads, which a system of larger memory pages needs at least as large as a page."""
        try:
            return [int(segment["p_align"]) for segment in self.elf.iter_segments() if segment["p_type"] == "PT_LOAD"]
        except ElfFile.DAMAGED as error:
            raise self.damaged() from error

    def section_names(self) -> set[str]:
        try:
            return {section.name for section in self.elf.iter_sections()}
        except ElfFile.DAMAGED as error:
            raise self.damaged() from error

    def needed_libraries(self) -> set[str]:
        """The libraries that the entries `DT_NEEDED` of the dynamic section name, which the dynamic linker loads with the file."""
        try:
            sections = [section for section in self.elf.iter_sections() if isinstance(section, DynamicSection)]
            return {tag.needed for section in sections for tag in section.iter_tags() if tag.entry.d_tag == "DT_NEEDED"}
        except ElfFile.DAMAGED as error:
            raise self.damaged() from error

    def needed_versions(self, prefix: str) -> dict[str, list[str]]:
        """The versions of a library that the symbols of the file come from, such as `2.28` for the prefix `GLIBC_` of the C library, each with the names of those symbols, since the dynamic linker refuses a file that needs a newer version than the system holds."""
        try:
            sections = list(self.elf.iter_sections())
            named = {}
            for section in sections:
                if isinstance(section, GNUVerNeedSection):
                    named |= {entry["vna_other"]: entry.name for _, entries in section.iter_versions() for entry in entries}
            symbols = next((section for section in sections if isinstance(section, SymbolTableSection) and section["sh_type"] == "SHT_DYNSYM"), None)
            versions = next((section for section in sections if isinstance(section, GNUVerSymSection)), None)
            # A version without a symbol, such as the one that marks the format of the relocations, counts too.
            found: dict[str, list[str]] = {name.removeprefix(prefix): [] for name in named.values() if name.startswith(prefix)}
            for index, symbol in enumerate(symbols.iter_symbols() if symbols is not None and versions is not None else ()):
                name = named.get(versions.get_symbol(index)["ndx"], "")
                if name.startswith(prefix):
                    found[name.removeprefix(prefix)].append(symbol.name)
            return found
        except ElfFile.DAMAGED as error:
            raise self.damaged() from error

    def engine_function(self) -> SymbolResolution | None:
        """The function of the engine that the verification resolves, with its file and line from the line tables, an empty file where no line program covers it, or nothing when the symbol table holds no such function."""
        try:
            found = self.function()
            if found is None:
                return None
            name, address = found
            location = ElfFile.locate(self.elf.get_dwarf_info(), address) if self.elf.has_dwarf_info() else None
        except ElfFile.DAMAGED as error:
            raise self.damaged() from error
        if location is None:
            return SymbolResolution(name, "", 0)
        return SymbolResolution(name, *location)

    def function(self) -> tuple[str, int] | None:
        """The name and the address of the function of the symbol table that the verification resolves. A part that the compiler splits off a function, such as its cold code, carries the name of the function with a suffix after a dot, and the address of a function in Thumb code drops the bit that marks it."""
        table = self.elf.get_section_by_name(".symtab")
        if not isinstance(table, SymbolTableSection):
            return None
        for symbol in table.iter_symbols():
            if symbol["st_info"]["type"] != "STT_FUNC" or "." in symbol.name or not SymbolResolution.names_function(symbol.name):
                continue
            address = symbol["st_value"]
            return symbol.name, address & ~1 if self.elf["e_machine"] == ElfFile.ARM else address
        return None

    @staticmethod
    def covers(dwarf: DWARFInfo, unit, address: int) -> bool:
        """Whether a compilation unit covers the address, by the range of its top entry or the list of its ranges."""
        top = unit.get_top_DIE()
        attributes = top.attributes
        if "DW_AT_ranges" in attributes:
            ranges = dwarf.range_lists().get_range_list_at_offset(attributes["DW_AT_ranges"].value, cu=unit)
            base = attributes["DW_AT_low_pc"].value if "DW_AT_low_pc" in attributes else 0
            for entry in ranges:
                if hasattr(entry, "base_address"):
                    base = entry.base_address
                    continue
                start, end = (entry.begin_offset, entry.end_offset) if entry.is_absolute else (base + entry.begin_offset, base + entry.end_offset)
                if start <= address < end:
                    return True
            return False
        if "DW_AT_low_pc" in attributes and "DW_AT_high_pc" in attributes:
            low = attributes["DW_AT_low_pc"].value
            high = attributes["DW_AT_high_pc"]
            end = high.value if high.form == "DW_FORM_addr" else low + high.value
            return low <= address < end
        return False

    @staticmethod
    def locate(dwarf: DWARFInfo, address: int) -> tuple[str, int] | None:
        """The file and the line of the last row at or before the address within the sequence of the line program that holds it."""
        for unit in dwarf.iter_CUs():
            if not ElfFile.covers(dwarf, unit, address):
                continue
            program = dwarf.line_program_for_CU(unit)
            if program is None:
                continue
            found = ElfFile.row(program, address)
            if found is not None:
                return found
        return None

    @staticmethod
    def row(program, address: int) -> tuple[str, int] | None:
        previous = None
        for entry in program.get_entries():
            state = entry.state
            if state is None:
                continue
            if previous is not None and previous.address <= address < state.address:
                return ElfFile.file_name(program, previous.file), previous.line
            previous = None if state.end_sequence else state
        return None

    @staticmethod
    def file_name(program, index: int) -> str:
        """The path of a file of a line program, joined with its directory. Files count from 0 in DWARF 5 and from 1 before it."""
        header = program.header
        entries = header["file_entry"]
        position = index if header["version"] >= 5 else index - 1
        if not 0 <= position < len(entries):
            return ""
        entry = entries[position]
        name = entry.name.decode("utf-8", "replace")
        directories = header["include_directory"]
        directory = entry.dir_index if header["version"] >= 5 else entry.dir_index - 1
        if name.startswith("/") or not 0 <= directory < len(directories):
            return name
        return f"{directories[directory].decode('utf-8', 'replace').rstrip('/')}/{name}"
