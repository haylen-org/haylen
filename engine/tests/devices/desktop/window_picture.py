import os
import struct
import zlib
from pathlib import Path


class WindowPicture:
    """A picture of the window of an app, which a UI test saves as a PNG in the folder of the screenshots of the run that `HAYLEN_UI_OUTPUT` names."""

    @staticmethod
    def save(name: str, bgra: bytes, width: int, height: int) -> None:
        """Saves pixels of blue, green, red and an unused byte as the PNG named after the text."""
        folder = Path(os.environ["HAYLEN_UI_OUTPUT"])
        folder.mkdir(parents=True, exist_ok=True)
        (folder / f"{name}.png").write_bytes(WindowPicture.png(bgra, width, height))

    @staticmethod
    def png(bgra: bytes, width: int, height: int) -> bytes:
        """Encodes the pixels as an RGB PNG."""
        rows = bytearray()
        for y in range(height):
            row = bgra[y * width * 4 : (y + 1) * width * 4]
            rgb = bytearray(width * 3)
            rgb[0::3], rgb[1::3], rgb[2::3] = row[2::4], row[1::4], row[0::4]
            rows += b"\0" + rgb
        header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
        chunks = [WindowPicture.chunk(b"IHDR", header), WindowPicture.chunk(b"IDAT", zlib.compress(bytes(rows))), WindowPicture.chunk(b"IEND", b"")]
        return b"\x89PNG\r\n\x1a\n" + b"".join(chunks)

    @staticmethod
    def chunk(kind: bytes, data: bytes) -> bytes:
        """A chunk of a PNG file: its length, its kind, its data and the checksum of the kind and the data."""
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
