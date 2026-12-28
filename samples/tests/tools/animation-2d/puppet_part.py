from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class PuppetPart:
    """One painted part of the cutout puppet: its box on its painting, its size next to the other parts and its image in the atlas. Places on it count in the pixels of its painting and lengths in the units of the skeleton."""

    # The units of the skeleton in a pixel of the painting of the whole character, which gives the puppet its height, and the pixels of the atlas in a unit.
    UNIT = 0.15
    DENSITY = 3
    MARGIN = 8

    def __init__(self, name: str, painted: Image, box: tuple[int, int, int, int], scale: float) -> None:
        self.name = name
        self.box = box
        self.scale = scale * self.UNIT
        self.image = PaintedSheet.cut(painted, box, self.scale * self.DENSITY, self.MARGIN)

    def frame(self) -> tuple[int, int, int, int]:
        """Returns the left, the top, the width and the height of the area of the painting that the image shows."""
        left, top, right, bottom = self.box
        return left - self.MARGIN, top - self.MARGIN, right - left + 2 * self.MARGIN, bottom - top + 2 * self.MARGIN

    def units(self, pixels: float) -> float:
        return pixels * self.scale

    def offset(self, point: tuple[float, float], origin: tuple[float, float]) -> tuple[float, float]:
        """Returns the way from one place on the painting to another in units."""
        return self.units(point[0] - origin[0]), self.units(point[1] - origin[1])

    def region(self, anchor: tuple[int, int], at: tuple[float, float] = (0, 0), turn: int = 0) -> dict:
        """Returns the attachment that shows the part with its place `anchor` on the point `at` of its bone, turned by a quarter turn or not at all."""
        left, top, width, height = self.frame()
        x, y = self.offset((left + width / 2, top + height / 2), anchor)
        if turn:
            x, y = (-y, x) if turn > 0 else (y, -x)
        region = {"frame": self.name, "x": round(at[0] + x, 2), "y": round(at[1] + y, 2), "width": round(self.units(width), 2), "height": round(self.units(height), 2)}
        return {**region, "rotation": turn} if turn else region
