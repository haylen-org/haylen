import compression.zstd
import lzma
import stat
import struct
from collections.abc import Iterator
from dataclasses import dataclass
from pathlib import Path, PurePosixPath

from haylen.core.errors.damaged_file_error import DamagedFileError


class RpmPackage:
    """A package of RPM, whose files the tooling unpacks by itself, since the systems that build Linux apps mostly have no tool for the format: a lead, two headers and an archive of `cpio` compressed with xz or Zstandard."""

    LEAD = 96
    HEADER = b"\x8e\xad\xe8\x01"
    # The magic number of an entry of the archive, with 13 numbers of 8 hexadecimal digits after it.
    ENTRY = b"070701"
    ENTRY_SIZE = 110
    LAST = "TRAILER!!!"

    @dataclass(frozen=True)
    class File:
        """A file or a symbolic link of the package, whose content is the path that the link names."""

        path: PurePosixPath
        mode: int
        content: bytes

    def __init__(self, path: Path) -> None:
        self.path = path

    def files(self) -> Iterator[RpmPackage.File]:
        """The regular files and the links of the package by their paths from the root. The files that share one content come with it, though the archive holds it once."""
        archive = self.archive()
        waiting: dict[int, list[tuple[PurePosixPath, int]]] = {}
        position = 0
        while True:
            header = archive[position : position + RpmPackage.ENTRY_SIZE]
            if header[:6] != RpmPackage.ENTRY or len(header) != RpmPackage.ENTRY_SIZE:
                raise self.damaged()
            fields = [int(header[6 + index * 8 : 14 + index * 8], 16) for index in range(13)]
            node, mode, links, size, name_size = fields[0], fields[1], fields[4], fields[6], fields[11]
            name = archive[position + RpmPackage.ENTRY_SIZE : position + RpmPackage.ENTRY_SIZE + name_size - 1].decode("utf-8")
            start = RpmPackage.aligned(position + RpmPackage.ENTRY_SIZE + name_size, 4)
            position = RpmPackage.aligned(start + size, 4)
            if name == RpmPackage.LAST:
                return

            path = PurePosixPath("/", name.removeprefix("."))
            if ".." in path.parts:
                raise self.damaged()
            if stat.S_ISREG(mode) and links > 1 and size == 0:
                waiting.setdefault(node, []).append((path, mode))
                continue
            if stat.S_ISREG(mode) or stat.S_ISLNK(mode):
                content = archive[start : start + size]
                yield RpmPackage.File(path, mode, content)
                for shared, shared_mode in waiting.pop(node, []):
                    yield RpmPackage.File(shared, shared_mode, content)

    def archive(self) -> bytes:
        data = self.path.read_bytes()
        try:
            signature = self.header_end(data, RpmPackage.LEAD)
            payload = data[self.header_end(data, RpmPackage.aligned(signature, 8)) :]
            return compression.zstd.decompress(payload) if payload.startswith(b"\x28\xb5\x2f\xfd") else lzma.decompress(payload)
        except (struct.error, lzma.LZMAError, compression.zstd.ZstdError) as error:
            raise self.damaged() from error

    def header_end(self, data: bytes, start: int) -> int:
        """The place after a header, whose index of 16 bytes for each entry comes before its values."""
        if data[start : start + 4] != RpmPackage.HEADER:
            raise self.damaged()
        entries, size = struct.unpack_from(">II", data, start + 8)
        return start + 16 + entries * 16 + size

    def damaged(self) -> DamagedFileError:
        return DamagedFileError(f"The package `{self.path}` is damaged or no package of RPM. Delete it and run the command again.")

    @staticmethod
    def aligned(position: int, size: int) -> int:
        return (position + size - 1) // size * size
