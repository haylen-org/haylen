import functools
import subprocess
import tempfile
from collections import deque
from pathlib import Path

import numpy

from haylen_art.png_image import Image


class PaintedSheet:
    """Turns the paintings of the samples, which the "codex" command line paints on flat magenta, into the pieces their tools pack: it keys the magenta out and unmixes it from the edges, finds the separate parts of a sheet, measures what a part shows and scales a part with the "sips" command of macOS, which keeps the edges smooth."""

    # The alpha above which a pixel counts as part of what an image shows.
    VISIBLE = 128
    # How strong the magenta of a pixel is where the painting shows nothing else. A painted background is never quite even, so this lies a little under the pure magenta.
    FULL_MAGENTA = 235

    # A pixel whose red and blue stay under this belongs to the dark outline, since the magenta behind an edge would light it up.
    OUTLINE = 90

    @staticmethod
    def coverage(red: int, green: int, blue: int) -> float:
        """Returns how much of a pixel is the painted subject rather than the magenta behind it."""
        return min(1.0, max(0.0, 1.0 - (min(red, blue) - green - 30) / (PaintedSheet.FULL_MAGENTA - 30)))

    @staticmethod
    def unmixed(red: int, green: int, blue: int, alpha: float) -> bytes:
        """Returns the pixel without the share of magenta that its coverage says it holds, with that coverage as its alpha."""
        colors = [min(255, max(0, round((value - (1 - alpha) * magenta) / alpha))) for value, magenta in ((red, 255), (green, 0), (blue, 255))]
        return bytes((*colors, round(alpha * 255)))

    @staticmethod
    def key(painted: Image) -> Image:
        """Turns the magenta of every pixel of a painting into transparency, unmixing it from the colors of the edges."""
        colors = numpy.frombuffer(bytes(painted.pixels), numpy.uint8).reshape(-1, 4)[:, :3].astype(numpy.float64)
        magenta = numpy.minimum(colors[:, 0], colors[:, 2]) - colors[:, 1] - 30
        alphas = numpy.clip(1.0 - magenta / (PaintedSheet.FULL_MAGENTA - 30), 0.0, 1.0)[:, None]
        shown = alphas > 0.02
        unmixed = (colors - (1 - alphas) * (255, 0, 255)) / numpy.where(shown, alphas, 1.0)
        keyed = numpy.where(shown, numpy.concatenate([numpy.rint(unmixed).clip(0, 255), numpy.rint(alphas * 255)], axis=1), 0)
        return Image(painted.width, painted.height, bytearray(keyed.astype(numpy.uint8).tobytes()))

    @staticmethod
    def key_around(painted: Image) -> Image:
        """Makes the magenta around the subject and in its gaps transparent, and unmixes it from the pixels that border it, so the colors near magenta inside the outline, such as a purple or a pink of the subject, stay whole, also when the outline itself is a dark purple."""
        width, height = painted.width, painted.height
        result = Image(width, height, bytearray(painted.pixels))
        seen = bytearray(width * height)
        edge = (index for index in range(width * height) if index % width in (0, width - 1) or index // width in (0, height - 1))
        enclosed = (index for index in range(width * height) if PaintedSheet.coverage(*painted.pixels[index * 4 : index * 4 + 3]) <= 0.02)
        queue = deque({*edge, *enclosed})
        for index in queue:
            seen[index] = 1
        while queue:
            index = queue.popleft()
            red, green, blue = painted.pixels[index * 4 : index * 4 + 3]
            alpha = PaintedSheet.coverage(red, green, blue)
            if alpha >= 0.98 or max(red, blue) < PaintedSheet.OUTLINE:
                continue
            result.pixels[index * 4 : index * 4 + 4] = bytes(4) if alpha <= 0.02 else PaintedSheet.unmixed(red, green, blue, alpha)
            x, y = index % width, index // width
            for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                if 0 <= nx < width and 0 <= ny < height and not seen[ny * width + nx]:
                    seen[ny * width + nx] = 1
                    queue.append(ny * width + nx)
        return result

    @staticmethod
    def parts(keyed: Image, step: int = 2) -> list[tuple[int, int, int, int]]:
        """Returns the boxes of the separate parts of a keyed sheet as left, top, right and bottom, in rows from the top and from the left within a row. Specks smaller than a hundredth of the largest part join the part nearest to them."""
        columns, rows = keyed.width // step, keyed.height // step
        seen = bytearray(columns * rows)
        found = []
        for start in range(columns * rows):
            if seen[start] or keyed.alpha(start % columns * step, start // columns * step) <= PaintedSheet.VISIBLE:
                continue
            seen[start] = 1
            stack, count = [start], 0
            left, top, right, bottom = columns, rows, 0, 0
            while stack:
                cell = stack.pop()
                x, y = cell % columns, cell // columns
                count += 1
                left, top, right, bottom = min(left, x), min(top, y), max(right, x), max(bottom, y)
                for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                    if 0 <= nx < columns and 0 <= ny < rows and not seen[ny * columns + nx] and keyed.alpha(nx * step, ny * step) > PaintedSheet.VISIBLE:
                        seen[ny * columns + nx] = 1
                        stack.append(ny * columns + nx)
            found.append([count, left * step, top * step, right * step + step, bottom * step + step])

        largest = max(entry[0] for entry in found)
        big = [entry for entry in found if entry[0] * 100 >= largest]
        for speck in (entry for entry in found if entry[0] * 100 < largest):
            nearest = min(big, key=functools.partial(PaintedSheet.gap, speck=speck))
            nearest[1:] = [min(nearest[1], speck[1]), min(nearest[2], speck[2]), max(nearest[3], speck[3]), max(nearest[4], speck[4])]
        boxes = [tuple(entry[1:]) for entry in big]
        height = max(box[3] - box[1] for box in boxes)
        return sorted(boxes, key=lambda box: (round((box[1] + box[3]) / 2 / height), box[0]))

    @staticmethod
    def gap(part: list[int], speck: list[int]) -> int:
        """Returns how far a speck lies from a part across and down, where both are a count followed by a box."""
        return max(part[1] - speck[3], speck[1] - part[3], 0) + max(part[2] - speck[4], speck[2] - part[4], 0)

    @staticmethod
    def bounds(image: Image, threshold: int = VISIBLE) -> tuple[int, int, int, int]:
        """Returns the box of the pixels of an image whose alpha passes the threshold as left, top, right and bottom, inclusive."""
        shown = numpy.frombuffer(bytes(image.pixels[3::4]), numpy.uint8).reshape(image.height, image.width) > threshold
        rows, columns = numpy.flatnonzero(shown.any(axis=1)), numpy.flatnonzero(shown.any(axis=0))
        return int(columns[0]), int(rows[0]), int(columns[-1]), int(rows[-1])

    @staticmethod
    def cut(painted: Image, box: tuple[int, int, int, int], factor: float, margin: int = 6, around: bool = False) -> Image:
        """Cuts a part out of a painting with a margin of magenta, scales it while the magenta still surrounds it, so the scaling blends the edges into magenta the key then unmixes, and keys it, with `around` only outside its outline, for a part that holds purples or pinks of its own."""
        left, top = max(0, box[0] - margin), max(0, box[1] - margin)
        right, bottom = min(painted.width, box[2] + margin), min(painted.height, box[3] + margin)
        part = PaintedSheet.scaled(painted.crop(left, top, right - left, bottom - top), factor)
        return PaintedSheet.key_around(part) if around else PaintedSheet.key(part)

    @staticmethod
    def scaled(image: Image, factor: float) -> Image:
        """Scales an image by a factor with the "sips" command of macOS."""
        with tempfile.TemporaryDirectory() as folder:
            source, target = Path(folder) / "source.png", Path(folder) / "scaled.png"
            image.write(source)
            width, height = max(1, round(image.width * factor)), max(1, round(image.height * factor))
            subprocess.run(["sips", "-z", str(height), str(width), str(source), "--out", str(target)], check=True, capture_output=True)
            return Image.read(target)

    @staticmethod
    def trimmed(image: Image, margin: int = 2) -> Image:
        """Crops an image to every pixel it covers, with a margin of transparency."""
        left, top, right, bottom = PaintedSheet.bounds(image, 0)
        left, top = max(0, left - margin), max(0, top - margin)
        right, bottom = min(image.width - 1, right + margin), min(image.height - 1, bottom + margin)
        return image.crop(left, top, right - left + 1, bottom - top + 1)
