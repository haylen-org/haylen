import struct
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.damaged_file_error import DamagedFileError
from haylen.core.repository import Repository


class PeFile:
    """A PE file, the executables and the DLLs of Windows: the names that a DLL exports, which is all that another module of the process reaches in it, the DLLs that the system loads with the file, and the resources of a type, such as the application manifest. The file is hostile input, so a damaged one fails with its path instead of giving a wrong answer."""

    # The formats of the optional header, 32-bit and 64-bit, with the place of the data directories in each.
    DIRECTORIES: ClassVar[dict[int, int]] = {0x10B: 96, 0x20B: 112}
    WIDE = 0x20B
    # The places of the tables among the data directories.
    EXPORTS = 0
    IMPORTS = 1
    RESOURCES = 2
    # The types of resources that the tooling reads.
    VERSION = 16
    MANIFEST = 24
    # The bit that marks an entry of a resource directory that leads to another directory.
    SUBDIRECTORY = 0x80000000

    def __init__(self, data: bytes, path: Path) -> None:
        self.data = data
        self.path = path
        try:
            header = self.number(0x3C, 4)
            if data[:2] != b"MZ" or data[header : header + 4] != b"PE\0\0":
                raise self.damaged()
            optional = header + 24
            self.magic = self.number(optional, 2)
            if self.magic not in PeFile.DIRECTORIES:
                raise self.damaged()
            self.directories = optional + PeFile.DIRECTORIES[self.magic]
            table = optional + self.number(header + 20, 2)
            self.sections = [struct.unpack_from("<IIII", data, table + index * 40 + 8) for index in range(self.number(header + 6, 2))]
        except struct.error as error:
            raise self.damaged() from error

    @staticmethod
    def read(path: Path) -> PeFile:
        return PeFile(path.read_bytes(), path)

    @property
    def is_wide(self) -> bool:
        """Whether the file holds 64-bit code."""
        return self.magic == PeFile.WIDE

    def exports(self) -> list[str]:
        """The names of the export table, or none for a file without one."""
        try:
            table = self.directory(PeFile.EXPORTS)
            if table is None:
                return []
            names = self.offset(self.number(table + 32, 4))
            return [self.text(self.number(names + index * 4, 4)) for index in range(self.number(table + 24, 4))]
        except (struct.error, ValueError) as error:
            raise self.damaged() from error

    def imports(self) -> list[str]:
        """The names of the DLLs of the import table, which the system loads before the file runs, without the ones that the file loads only once it calls them."""
        try:
            entry = self.directory(PeFile.IMPORTS)
            found = []
            while entry is not None and (name := self.number(entry + 12, 4)):
                found.append(self.text(name))
                entry += 20
            return found
        except (struct.error, ValueError) as error:
            raise self.damaged() from error

    def resources(self, kind: int) -> list[bytes]:
        """The data of every name and language of the resources of one type."""
        try:
            root = self.directory(PeFile.RESOURCES)
            if root is None:
                return []
            found = []
            for name, child in self.entries(root):
                if name != kind or not child & PeFile.SUBDIRECTORY:
                    continue
                for _, languages in self.entries(root + (child & ~PeFile.SUBDIRECTORY)):
                    for _, leaf in self.entries(root + (languages & ~PeFile.SUBDIRECTORY)):
                        start = self.offset(self.number(root + leaf, 4))
                        found.append(self.data[start : start + self.number(root + leaf + 4, 4)])
            return found
        except (struct.error, ValueError) as error:
            raise self.damaged() from error

    def directory(self, index: int) -> int | None:
        """The place in the file of a table of the data directories, or None when the file has none."""
        address, size = struct.unpack_from("<II", self.data, self.directories + index * 8)
        return self.offset(address) if size else None

    def entries(self, directory: int) -> list[tuple[int, int]]:
        """The name or the number of every entry of a resource directory, with the place that it leads to."""
        count = self.number(directory + 12, 2) + self.number(directory + 14, 2)
        return [struct.unpack_from("<II", self.data, directory + 16 + index * 8) for index in range(count)]

    def offset(self, address: int) -> int:
        """The place in the file of a relative virtual address, through the section that holds it."""
        for virtual_size, virtual_address, raw_size, raw_pointer in self.sections:
            if virtual_address <= address < virtual_address + max(virtual_size, raw_size):
                return address - virtual_address + raw_pointer
        raise self.damaged()

    def text(self, address: int) -> str:
        start = self.offset(address)
        return self.data[start : self.data.index(b"\0", start)].decode("ascii")

    def number(self, offset: int, size: int) -> int:
        return struct.unpack_from({2: "<H", 4: "<I"}[size], self.data, offset)[0]

    def damaged(self) -> DamagedFileError:
        return DamagedFileError(f"The file `{Repository.shown(self.path)}` is no executable or DLL of Windows, or it is damaged. Build it again.")
