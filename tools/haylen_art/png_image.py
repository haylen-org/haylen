import struct
import zlib
from dataclasses import dataclass
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.damaged_file_error import DamagedFileError


@dataclass
class Image:
    """An 8-bit RGBA image that reads 8-bit RGBA, RGB and palette PNG files and writes 8-bit RGBA ones with the Python standard library alone, for the tools that draw and check the art of the samples."""

    SIGNATURE = b"\x89PNG\r\n\x1a\n"
    # The bytes of one pixel of each color type that the reader takes: RGB, palette and RGBA.
    BYTES_PER_PIXEL: ClassVar[dict[int, int]] = {2: 3, 3: 1, 6: 4}

    width: int
    height: int
    pixels: bytearray

    @staticmethod
    def blank(width: int, height: int) -> Image:
        return Image(width, height, bytearray(width * height * 4))

    def alpha(self, x: int, y: int) -> int:
        return self.pixels[(y * self.width + x) * 4 + 3]

    def crop(self, left: int, top: int, width: int, height: int) -> Image:
        result = Image.blank(width, height)
        for row in range(height):
            start = ((top + row) * self.width + left) * 4
            result.pixels[row * width * 4 : (row + 1) * width * 4] = self.pixels[start : start + width * 4]
        return result

    def halved(self) -> Image:
        """Returns the image at half its size, where each pixel averages a square of four with their colors weighted by their alpha, so the edges keep their outline and no dark fringe."""
        result = Image.blank(self.width // 2, self.height // 2)
        for y in range(result.height):
            for x in range(result.width):
                sums = [0, 0, 0, 0]
                for dy in (0, 1):
                    for dx in (0, 1):
                        start = ((y * 2 + dy) * self.width + x * 2 + dx) * 4
                        alpha = self.pixels[start + 3]
                        for channel in range(3):
                            sums[channel] += self.pixels[start + channel] * alpha
                        sums[3] += alpha
                start = (y * result.width + x) * 4
                if sums[3] > 0:
                    result.pixels[start : start + 4] = bytes([round(sums[0] / sums[3]), round(sums[1] / sums[3]), round(sums[2] / sums[3]), round(sums[3] / 4)])
        return result

    def paste(self, source: Image, left: int, top: int) -> None:
        for row in range(source.height):
            start = ((top + row) * self.width + left) * 4
            self.pixels[start : start + source.width * 4] = source.pixels[row * source.width * 4 : (row + 1) * source.width * 4]

    def opaque_runs(self, axis: str) -> list[tuple[int, int]]:
        """Returns the `[start, end)` spans of columns or rows that hold at least one visible pixel."""
        count = self.width if axis == "x" else self.height
        other = self.height if axis == "x" else self.width
        filled = []
        for index in range(count):
            filled.append(any(self.alpha(index, cross) if axis == "x" else self.alpha(cross, index) for cross in range(other)))
        runs = []
        start = None
        for index, visible in enumerate([*filled, False]):
            if visible and start is None:
                start = index
            elif not visible and start is not None:
                runs.append((start, index))
                start = None
        return runs

    @staticmethod
    def paeth(left: int, up: int, corner: int) -> int:
        estimate = left + up - corner
        distances = (abs(estimate - left), abs(estimate - up), abs(estimate - corner))
        if distances[0] <= distances[1] and distances[0] <= distances[2]:
            return left
        return up if distances[1] <= distances[2] else corner

    @staticmethod
    def origin(path: Path | bytes) -> str:
        """Names the image that a read failed on: its file, or the bytes it came from."""
        return "The image of the bytes" if isinstance(path, bytes) else f"The file `{path}`"

    @staticmethod
    def read(path: Path | bytes) -> Image:
        data = path if isinstance(path, bytes) else Path(path).read_bytes()
        if not data.startswith(Image.SIGNATURE):
            raise DamagedFileError(f"{Image.origin(path)} is not a PNG image.")

        offset = len(Image.SIGNATURE)
        compressed = bytearray()
        width = height = color = 0
        palette = b""
        transparency = b""
        while offset < len(data):
            length, kind = struct.unpack(">I4s", data[offset : offset + 8])
            chunk = data[offset + 8 : offset + 8 + length]
            offset += 12 + length
            if kind == b"IHDR":
                width, height, depth, color, _, _, interlace = struct.unpack(">IIBBBBB", chunk)
                if depth != 8 or color not in Image.BYTES_PER_PIXEL or interlace:
                    raise DamagedFileError(f"{Image.origin(path)} is not an 8-bit RGBA, RGB or palette PNG image without interlacing, the only ones the tools read.")
            elif kind == b"PLTE":
                palette = chunk
            elif kind == b"tRNS":
                transparency = chunk
            elif kind == b"IDAT":
                compressed += chunk
            elif kind == b"IEND":
                break

        raw = zlib.decompress(bytes(compressed))
        step = Image.BYTES_PER_PIXEL[color]
        stride = width * step
        unfiltered = bytearray(height * stride)
        previous = bytearray(stride)
        for row in range(height):
            start = row * (stride + 1)
            kind = raw[start]
            line = bytearray(raw[start + 1 : start + 1 + stride])
            for index in range(stride):
                left = line[index - step] if index >= step else 0
                up = previous[index]
                corner = previous[index - step] if index >= step else 0
                if kind == 1:
                    line[index] = (line[index] + left) & 0xFF
                elif kind == 2:
                    line[index] = (line[index] + up) & 0xFF
                elif kind == 3:
                    line[index] = (line[index] + ((left + up) >> 1)) & 0xFF
                elif kind == 4:
                    line[index] = (line[index] + Image.paeth(left, up, corner)) & 0xFF
            unfiltered[row * stride : (row + 1) * stride] = line
            previous = line
        return Image(width, height, Image.rgba(unfiltered, color, palette, transparency))

    @staticmethod
    def rgba(unfiltered: bytearray, color: int, palette: bytes, transparency: bytes) -> bytearray:
        """Expands unfiltered RGB or palette pixels to RGBA, where the transparency chunk gives the alpha of the palette entries it lists."""
        if color == 6:
            return unfiltered
        pixels = bytearray(len(unfiltered) // Image.BYTES_PER_PIXEL[color] * 4)
        if color == 2:
            for index in range(len(unfiltered) // 3):
                pixels[index * 4 : index * 4 + 4] = unfiltered[index * 3 : index * 3 + 3] + b"\xff"
            return pixels
        entries = [palette[index * 3 : index * 3 + 3] + bytes((transparency[index] if index < len(transparency) else 255,)) for index in range(len(palette) // 3)]
        for index, entry in enumerate(unfiltered):
            pixels[index * 4 : index * 4 + 4] = entries[entry]
        return pixels

    @staticmethod
    def filtered(line: bytes, previous: bytes) -> bytes:
        """Returns the row with the filter that leaves the smallest sum of its bytes as signed values, which is the row that compresses best, after the byte of that filter."""
        left = bytes(4) + line[:-4]
        corner = bytes(4) + previous[:-4]
        candidates = [
            bytes(line),
            bytes((value - before) & 0xFF for value, before in zip(line, left, strict=True)),
            bytes((value - above) & 0xFF for value, above in zip(line, previous, strict=True)),
            bytes((value - ((before + above) >> 1)) & 0xFF for value, before, above in zip(line, left, previous, strict=True)),
            bytes((value - Image.paeth(before, above, diagonal)) & 0xFF for value, before, above, diagonal in zip(line, left, previous, corner, strict=True)),
        ]
        costs = [sum(value if value < 128 else 256 - value for value in candidate) for candidate in candidates]
        kind = costs.index(min(costs))
        return bytes((kind,)) + candidates[kind]

    @staticmethod
    def chunk(kind: bytes, payload: bytes) -> bytes:
        return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", zlib.crc32(kind + payload) & 0xFFFFFFFF)

    def encode(self, level: int = 9) -> bytes:
        """Returns the image as a PNG file, whose data the compression level of zlib packs. Level 0 stores the data without compressing it, which gives the same bytes with every build of zlib."""
        stride = self.width * 4
        rows = [bytes(self.pixels[row * stride : (row + 1) * stride]) for row in range(self.height)]
        raw = b"".join(Image.filtered(line, rows[index - 1] if index else bytes(stride)) for index, line in enumerate(rows))
        header = struct.pack(">IIBBBBB", self.width, self.height, 8, 6, 0, 0, 0)
        return Image.SIGNATURE + Image.chunk(b"IHDR", header) + Image.chunk(b"IDAT", zlib.compress(raw, level)) + Image.chunk(b"IEND", b"")

    def write(self, path: Path) -> None:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(self.encode())
