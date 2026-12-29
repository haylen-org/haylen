import numpy

from haylen_art.png_image import Image


class SpriteFrame:
    """A frame of a clip of an animated sheet: its region of the image, where that region sits in the untrimmed frame, and the frame it is painted over, when only what differs from that one counts."""

    def __init__(self, x: int, y: int, width: int, height: int, left: int = 0, top: int = 0, full: tuple[int, int] | None = None, behind: SpriteFrame | None = None) -> None:
        self.x = x
        self.y = y
        self.width = width
        self.height = height
        self.left = left
        self.top = top
        self.full = full or (width, height)
        self.behind = behind

    def shows(self, image: Image, x: int, y: int) -> bool:
        """Tells whether a pixel of the frame is part of what it draws, which over a background is what differs from it."""
        offset = ((self.y + y) * image.width + self.x + x) * 4
        if self.behind is None:
            return image.pixels[offset + 3] > 96
        under = ((self.behind.y + y) * image.width + self.behind.x + x) * 4
        return sum(abs(image.pixels[offset + channel] - image.pixels[under + channel]) for channel in range(3)) >= 40

    def measure(self, image: Image) -> tuple[float, float, float, float, float] | None:
        """Returns the line of the feet, the middle of the head and torso, the middle of the visible box, the middle of its height and the middle of its lowest part, in the untrimmed frame."""
        lit = [(x, y) for y in range(self.height) for x in range(self.width) if self.shows(image, x, y)]
        if not lit:
            return None
        xs = [x for x, _ in lit]
        ys = [y for _, y in lit]
        top, bottom = min(ys), max(ys)
        upper = [x for x, y in lit if y <= top + (bottom - top) * 0.55]
        lower = [x for x, y in lit if y >= bottom - (bottom - top) * 0.15]
        return bottom + self.top, sum(upper) / len(upper) + self.left, (min(xs) + max(xs)) / 2 + self.left, (top + bottom) / 2 + self.top, sum(lower) / len(lower) + self.left

    def pixels(self, image: Image) -> numpy.ndarray:
        """Returns the untrimmed frame as rows of colors multiplied by their alpha, so transparent pixels all count the same."""
        sheet = numpy.frombuffer(bytes(image.pixels), numpy.uint8).reshape(image.height, image.width, 4)
        width, height = self.full
        result = numpy.zeros((height, width, 4))
        result[self.top : self.top + self.height, self.left : self.left + self.width] = sheet[self.y : self.y + self.height, self.x : self.x + self.width]
        result[..., :3] *= result[..., 3:] / 255
        return result

    @staticmethod
    def nearest(first: numpy.ndarray, other: numpy.ndarray, around: tuple[int, int], reach: int) -> tuple[int, int]:
        """Returns the place at most `reach` pixels from `around` where the picture `other` lies closest to `first`."""
        height, width = first.shape[:2]
        room = reach + max(abs(around[0]), abs(around[1]))
        padded = numpy.pad(other, ((room, room), (room, room), (0, 0)))
        places = [(x, y) for y in range(around[1] - reach, around[1] + reach + 1) for x in range(around[0] - reach, around[0] + reach + 1)]
        return min(places, key=lambda place: float(numpy.abs(first - padded[room + place[1] : room + place[1] + height, room + place[0] : room + place[0] + width]).sum()))

    def offset(self, image: Image, first: SpriteFrame) -> tuple[int, int]:
        """Returns how far the picture of this frame lies from the picture of `first`, measured on all of its colors: first on both frames at a quarter of their size, then pixel by pixel around that place."""
        width, height = self.full
        before, after = first.pixels(image), self.pixels(image)
        rows, columns = height // 4, width // 4
        small = [frame[: rows * 4, : columns * 4].reshape(rows, 4, columns, 4, 4).mean((1, 3)) for frame in (before, after)]
        x, y = SpriteFrame.nearest(small[0], small[1], (0, 0), max(rows, columns) // 4)
        return SpriteFrame.nearest(before, after, (x * 4, y * 4), 4)
