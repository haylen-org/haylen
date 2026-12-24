import struct
from pathlib import Path

import pytest

from haylen.core.errors.damaged_file_error import DamagedFileError
from haylen.native.pe_exports import PeExports


class PeExportsTest:
    """The names that a DLL exports come from the export table of its PE file, through the section that holds each address."""

    @staticmethod
    def dll(names: list[str]) -> bytes:
        """A PE32+ file with one section at the address 0x1000, which holds the export directory, its table of name addresses and the names."""
        data = bytearray(0x400)
        data[0:2] = b"MZ"
        struct.pack_into("<I", data, 0x3C, 0x40)
        data[0x40:0x44] = b"PE\0\0"
        struct.pack_into("<HH", data, 0x44, 0x8664, 1)
        struct.pack_into("<H", data, 0x54, 240)
        struct.pack_into("<H", data, 0x58, 0x20B)
        struct.pack_into("<II", data, 0x58 + 112, 0x1000, 0x100)
        struct.pack_into("<IIII", data, 0x58 + 240 + 8, 0x200, 0x1000, 0x200, 0x200)
        struct.pack_into("<I", data, 0x200 + 24, len(names))
        struct.pack_into("<I", data, 0x200 + 32, 0x1040)
        address = 0x1080
        for index, name in enumerate(names):
            struct.pack_into("<I", data, 0x240 + index * 4, address)
            encoded = name.encode() + b"\0"
            data[address - 0xE00 : address - 0xE00 + len(encoded)] = encoded
            address += len(encoded)
        return bytes(data)

    def test_reads_every_exported_name(self, tmp_path: Path):
        library = tmp_path / "haylen-plugin-maps.dll"
        library.write_bytes(PeExportsTest.dll(["haylen_plugin_maps", "helper"]))

        assert PeExports.names(library) == ["haylen_plugin_maps", "helper"]

    def test_a_file_that_is_no_pe_file_is_damaged(self, tmp_path: Path):
        library = tmp_path / "haylen-plugin-maps.dll"
        library.write_bytes(b"MZ" + bytes(0x80))

        with pytest.raises(DamagedFileError, match="is no DLL of Windows"):
            PeExports.names(library)
