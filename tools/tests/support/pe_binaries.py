import struct
from collections.abc import Mapping, Sequence


class PeBinaries:
    """Writes the smallest PE files that the tooling reads: a DLL or an executable of 64-bit or 32-bit with a section of code and one of data, which holds the table of the names it exports, the table of the DLLs it needs and its resources, each only when it has some."""

    # The addresses and the places of the two sections, which differ so a reader that mixes them up finds nothing.
    CODE = (0x1000, 0x400)
    DATA = (0x3000, 0x600)
    DIRECTORY = 0x80000000

    @staticmethod
    def build(exports: Sequence[str] = (), imports: Sequence[str] = (), resources: Mapping[int, bytes] | None = None, wide: bool = True) -> bytes:
        body = bytearray()
        tables = [(0, 0)] * 16
        if exports:
            tables[0] = PeBinaries.export_table(body, exports)
        if imports:
            tables[1] = PeBinaries.import_table(body, imports)
        if resources:
            tables[2] = PeBinaries.resource_table(body, resources)

        header = bytearray(PeBinaries.CODE[1])
        header[0:2] = b"MZ"
        struct.pack_into("<I", header, 0x3C, 0x40)
        header[0x40:0x44] = b"PE\0\0"
        optional_size = 240 if wide else 224
        struct.pack_into("<HH", header, 0x44, 0x8664 if wide else 0x14C, 2)
        struct.pack_into("<H", header, 0x54, optional_size)
        struct.pack_into("<H", header, 0x58, 0x20B if wide else 0x10B)
        for index, table in enumerate(tables):
            struct.pack_into("<II", header, 0x58 + (112 if wide else 96) + index * 8, *table)
        for index, (address, size, place) in enumerate([(PeBinaries.CODE[0], 0x200, PeBinaries.CODE[1]), (PeBinaries.DATA[0], len(body), PeBinaries.DATA[1])]):
            struct.pack_into("<IIII", header, 0x58 + optional_size + index * 40 + 8, size, address, size, place)
        return bytes(header) + bytes(PeBinaries.DATA[1] - PeBinaries.CODE[1]) + bytes(body)

    @staticmethod
    def add(body: bytearray, data: bytes) -> int:
        """Adds data to the section of data and returns its address."""
        address = PeBinaries.DATA[0] + len(body)
        body += data
        return address

    @staticmethod
    def export_table(body: bytearray, names: Sequence[str]) -> tuple[int, int]:
        addresses = [PeBinaries.add(body, name.encode() + b"\0") for name in names]
        table = PeBinaries.add(body, struct.pack(f"<{len(addresses)}I", *addresses))
        return PeBinaries.add(body, struct.pack("<10I", 0, 0, 0, 0, 1, len(names), len(names), 0, table, 0)), 40

    @staticmethod
    def import_table(body: bytearray, names: Sequence[str]) -> tuple[int, int]:
        addresses = [PeBinaries.add(body, name.encode() + b"\0") for name in names]
        entries = b"".join(struct.pack("<5I", 0, 0, 0, address, 0) for address in addresses) + bytes(20)
        return PeBinaries.add(body, entries), len(entries)

    @staticmethod
    def resource_table(body: bytearray, resources: Mapping[int, bytes]) -> tuple[int, int]:
        """A directory of the types, each with one name of one language."""
        table = bytearray(bytes(12) + struct.pack("<HH", 0, len(resources)) + bytes(8 * len(resources)))
        for index, (kind, data) in enumerate(resources.items()):
            name = len(table)
            struct.pack_into("<II", table, 16 + index * 8, kind, PeBinaries.DIRECTORY | name)
            table += bytes(14) + struct.pack("<HII", 1, 1, PeBinaries.DIRECTORY | (name + 24))
            table += bytes(14) + struct.pack("<HII", 1, 0x409, name + 48)
            table += struct.pack("<IIII", PeBinaries.add(body, data), len(data), 0, 0)
        return PeBinaries.add(body, bytes(table)), len(table)
