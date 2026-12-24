import struct
from pathlib import Path

from haylen.core.errors.damaged_file_error import DamagedFileError
from haylen.core.repository import Repository


class PeExports:
    """Reads the names that a DLL exports from the export table of its PE file, which is all that another module of the process reaches in it."""

    @staticmethod
    def names(path: Path) -> list[str]:
        data = path.read_bytes()
        try:
            found = PeExports.read(data)
        except struct.error, IndexError, ValueError:
            found = None
        if found is None:
            raise DamagedFileError(f"The file `{Repository.shown(path)}` is no DLL of Windows, or it is damaged. Build it again.")
        return found

    @staticmethod
    def read(data: bytes) -> list[str] | None:
        """The exported names of a PE file, or None for bytes that are no PE file or whose export table lies outside its sections."""
        header = struct.unpack_from("<I", data, 0x3C)[0]
        if data[header : header + 4] != b"PE\0\0":
            return None
        sections, optional_size = struct.unpack_from("<H", data, header + 6)[0], struct.unpack_from("<H", data, header + 20)[0]
        optional = header + 24
        directories = optional + (96 if struct.unpack_from("<H", data, optional)[0] == 0x10B else 112)
        export_address, export_size = struct.unpack_from("<II", data, directories)
        if export_size == 0:
            return []
        table = [struct.unpack_from("<IIII", data, optional + optional_size + index * 40 + 8) for index in range(sections)]
        directory = PeExports.offset(table, export_address)
        if directory is None:
            return None
        count, names = struct.unpack_from("<I", data, directory + 24)[0], PeExports.offset(table, struct.unpack_from("<I", data, directory + 32)[0])
        if names is None:
            return None

        found = []
        for index in range(count):
            start = PeExports.offset(table, struct.unpack_from("<I", data, names + index * 4)[0])
            if start is None:
                return None
            found.append(data[start : data.index(b"\0", start)].decode("ascii"))
        return found

    @staticmethod
    def offset(sections: list[tuple[int, ...]], address: int) -> int | None:
        """The place in the file of a relative virtual address, through the section that holds it, or None when no section holds it."""
        for virtual_size, virtual_address, raw_size, raw_pointer in sections:
            if virtual_address <= address < virtual_address + max(virtual_size, raw_size):
                return address - virtual_address + raw_pointer
        return None
