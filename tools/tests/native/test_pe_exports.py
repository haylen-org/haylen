import struct
from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.damaged_file_error import DamagedFileError
from haylen.native.pe_exports import PeExports


class PeExportsTest:
    """The names that a DLL exports come from the export table of its PE file, through the section that holds each address."""

    @staticmethod
    def dll(names: list[str]) -> bytes:
        """A PE32+ file with a section of code at the address 0x1000 and one of data at 0x3000, which holds the export directory, its table of name addresses and the names, or no export table without names."""
        data = bytearray(0x600)
        data[0:2] = b"MZ"
        struct.pack_into("<I", data, 0x3C, 0x40)
        data[0x40:0x44] = b"PE\0\0"
        struct.pack_into("<HH", data, 0x44, 0x8664, 2)
        struct.pack_into("<H", data, 0x54, 240)
        struct.pack_into("<H", data, 0x58, 0x20B)
        if not names:
            return bytes(data)
        struct.pack_into("<II", data, 0x58 + 112, 0x3000, 0x100)
        struct.pack_into("<IIII", data, 0x58 + 240 + 8, 0x200, 0x1000, 0x200, 0x200)
        struct.pack_into("<IIII", data, 0x58 + 240 + 48, 0x200, 0x3000, 0x200, 0x400)
        struct.pack_into("<I", data, 0x400 + 24, len(names))
        struct.pack_into("<I", data, 0x400 + 32, 0x3040)
        address = 0x3080
        for index, name in enumerate(names):
            struct.pack_into("<I", data, 0x440 + index * 4, address)
            encoded = name.encode() + b"\0"
            data[address - 0x2C00 : address - 0x2C00 + len(encoded)] = encoded
            address += len(encoded)
        return bytes(data)

    def test_reads_every_exported_name(self, tmp_path: Path):
        library = tmp_path / "haylen-plugin-maps.dll"
        library.write_bytes(PeExportsTest.dll(["haylen_plugin_maps", "helper"]))

        assert PeExports.names(library) == ["haylen_plugin_maps", "helper"]
        library.write_bytes(PeExportsTest.dll([]))
        assert PeExports.names(library) == []

    def test_a_file_that_is_no_pe_file_or_a_32_bit_one_is_refused(self, tmp_path: Path):
        library = tmp_path / "haylen-plugin-maps.dll"
        library.write_bytes(b"MZ" + bytes(0x80))

        with pytest.raises(DamagedFileError, match="is no DLL of Windows"):
            PeExports.names(library)
        narrow = bytearray(PeExportsTest.dll(["haylen_plugin_maps"]))
        struct.pack_into("<H", narrow, 0x58, 0x10B)
        library.write_bytes(narrow)
        with pytest.raises(BuildError, match=r"haylen-plugin-maps\.dll` is a 32-bit DLL, and Haylen builds x64 and ARM64 on Windows\."):
            PeExports.names(library)
