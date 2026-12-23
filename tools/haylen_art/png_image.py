import struct
import zlib
from dataclasses import dataclass
from pathlib import Path
from typing import ClassVar

import numpy

from haylen.core.errors.damaged_file_error import DamagedFileError


@dataclass
class Image:
    """An 8-bit RGBA image that reads 8-bit RGBA, RGB and palette PNG files and writes 8-bit RGBA ones, for the tools that draw and check the art of the samples."""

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
    def paeth(left: numpy.ndarray, up: numpy.ndarray, corner: numpy.ndarray) -> numpy.ndarray:
        """Returns for each byte the neighbor nearest to `left + up - corner`, the prediction of the Paeth filter of PNG."""
        from_left, from_up, from_corner = numpy.abs(up - corner), numpy.abs(left - corner), numpy.abs(left + up - 2 * corner)
        return numpy.where((from_left <= from_up) & (from_left <= from_corner), left, numpy.where(from_up <= from_corner, up, corner))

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

        unfiltered = Image.unfiltered(zlib.decompress(bytes(compressed)), width, height, Image.BYTES_PER_PIXEL[color])
        return Image(width, height, bytearray(Image.rgba(unfiltered, color, palette, transparency).tobytes()))

    @staticmethod
    def unfiltered(raw: bytes, width: int, height: int, step: int) -> numpy.ndarray:
        """Undoes the filter of every row of a PNG image and returns its rows of pixels.

        A pixel needs only the ones on its left, above it and above on its left, so every pixel of one diagonal is found at once from the two diagonals before it. The diagonals are the rows of a table with an empty column and two empty rows before the pixels, which stand for the pixels outside the image.
        """
        rows = numpy.frombuffer(raw, numpy.uint8, count=height * (width * step + 1)).reshape(height, width * step + 1)
        lines = numpy.arange(height)[:, None]
        places = lines + numpy.arange(width)
        diagonals = numpy.zeros((width + height + 1, height + 1, step), numpy.int16)
        diagonals[places + 2, lines + 1] = rows[:, 1:].reshape(height, width, step)
        kinds = rows[:, :1]
        before, above, average, nearest = (kinds == kind for kind in (1, 2, 3, 4))

        for index in range(width + height - 1):
            first, end = max(0, index - width + 1), min(height, index + 1)
            span = slice(first, end)
            left, up, corner = diagonals[index + 1, first + 1 : end + 1], diagonals[index + 1, span], diagonals[index, span]
            predicted = left * before[span] + up * above[span] + ((left + up) >> 1) * average[span] + Image.paeth(left, up, corner) * nearest[span]
            diagonals[index + 2, first + 1 : end + 1] = (diagonals[index + 2, first + 1 : end + 1] + predicted) & 0xFF
        return diagonals[places + 2, lines + 1].astype(numpy.uint8)

    @staticmethod
    def rgba(unfiltered: numpy.ndarray, color: int, palette: bytes, transparency: bytes) -> numpy.ndarray:
        """Expands unfiltered RGB or palette pixels to RGBA, where the transparency chunk gives the alpha of the palette entries it lists."""
        if color == 6:
            return unfiltered
        if color == 2:
            return numpy.pad(unfiltered, ((0, 0), (0, 0), (0, 1)), constant_values=255)
        entries = numpy.full((len(palette) // 3, 4), 255, numpy.uint8)
        entries[:, :3] = numpy.frombuffer(palette, numpy.uint8).reshape(-1, 3)
        entries[: len(transparency), 3] = numpy.frombuffer(transparency, numpy.uint8)[: len(entries)]
        return entries[unfiltered[:, :, 0]]

    @staticmethod
    def filtered(rows: numpy.ndarray) -> numpy.ndarray:
        """Returns every row of RGBA bytes with the filter that leaves the smallest sum of its bytes as signed values, which is the row that compresses best, after the byte of that filter."""
        height, stride = rows.shape
        padded = numpy.zeros((height + 1, stride + 4), numpy.int16)
        padded[1:, 4:] = rows
        line, left, up, corner = padded[1:, 4:], padded[1:, :-4], padded[:-1, 4:], padded[:-1, :-4]
        predictions = (numpy.zeros_like(line), left, up, (left + up) >> 1, Image.paeth(left, up, corner))
        candidates = numpy.stack([(line - predicted).astype(numpy.uint8) for predicted in predictions])
        kinds = numpy.minimum(candidates, 256 - candidates.astype(numpy.int16)).sum(axis=2).argmin(axis=0)
        return numpy.column_stack((kinds.astype(numpy.uint8), candidates[kinds, numpy.arange(height)]))

    @staticmethod
    def chunk(kind: bytes, payload: bytes) -> bytes:
        return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", zlib.crc32(kind + payload) & 0xFFFFFFFF)

    def encode(self, level: int = 9) -> bytes:
        """Returns the image as a PNG file, whose data the compression level of zlib packs. Level 0 stores the data without compressing it, which gives the same bytes with every build of zlib."""
        raw = Image.filtered(numpy.frombuffer(bytes(self.pixels), numpy.uint8).reshape(self.height, self.width * 4)).tobytes()
        header = struct.pack(">IIBBBBB", self.width, self.height, 8, 6, 0, 0, 0)
        return Image.SIGNATURE + Image.chunk(b"IHDR", header) + Image.chunk(b"IDAT", zlib.compress(raw, level)) + Image.chunk(b"IEND", b"")

    def write(self, path: Path) -> None:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(self.encode())
