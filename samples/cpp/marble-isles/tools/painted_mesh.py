import math

import numpy

from haylen_art.color_mesh import ColorMesh
from haylen_art.gltf_builder import GltfBuilder
from haylen_art.png_image import Image


class PaintedMesh(ColorMesh):
    """A model with a part that wears a small picture, such as the star of a coin or the dots of a mushroom, which stay round and sharp on a few triangles."""

    # The pictures are drawn this many times finer than they are kept.
    FINE = 4

    def __init__(self, part: str, picture: Image, place) -> None:
        """The function `place(position, normal)` returns where a vertex of the part lies on the picture."""
        super().__init__()
        self.part = part
        self.picture = picture
        self.place = place

    def primitives(self, builder: GltfBuilder) -> list:
        result = super().primitives(builder)
        for primitive, (name, lists) in zip(result, self.parts.items(), strict=True):
            if name != self.part:
                continue
            places = [self.place(position, normal) for position, normal in zip(lists["positions"], lists["normals"], strict=True)]
            primitive["attributes"]["TEXCOORD_0"] = builder.accessor(places, "float", "VEC2", target=GltfBuilder.ARRAY_BUFFER, bounds=False)
            source = builder.image(self.picture.encode(), "image/png")
            texture = builder.add("textures", {"source": source})
            builder.document["materials"][primitive["material"]]["pbrMetallicRoughness"]["baseColorTexture"] = {"index": texture}
        return result

    @staticmethod
    def draw(size: int, paint) -> Image:
        """Returns a square picture whose colors `paint(x, y)` gives in sRGB for places from -1 to 1, as arrays."""
        steps = (numpy.arange(size * PaintedMesh.FINE) + 0.5) / (size * PaintedMesh.FINE) * 2 - 1
        x, y = numpy.meshgrid(steps, steps)
        colors = paint(x, y).reshape(size, PaintedMesh.FINE, size, PaintedMesh.FINE, 3).mean(axis=(1, 3))
        pixels = numpy.full((size, size, 4), 255, numpy.uint8)
        pixels[:, :, :3] = numpy.rint(colors * 255).astype(numpy.uint8)
        return Image(size, size, bytearray(pixels.tobytes()))

    @staticmethod
    def beside(left: Image, right: Image) -> Image:
        """Returns two pictures of the same size as one."""
        both = Image.blank(left.width + right.width, left.height)
        both.paste(left, 0, 0)
        both.paste(right, left.width, 0)
        return both

    @staticmethod
    def cover(colors: numpy.ndarray, where: numpy.ndarray, color: tuple) -> None:
        colors[where] = color

    @staticmethod
    def coin(field: tuple, line: tuple, star: tuple) -> Image:
        """The face of a coin: a raised rim, a line inside it and a star with an outline. The corners outside the face hold the color of the edge."""

        def paint(x: numpy.ndarray, y: numpy.ndarray) -> numpy.ndarray:
            reach, turn = numpy.hypot(x, y), numpy.arctan2(x, -y)
            colors = numpy.empty((*x.shape, 3))
            colors[:] = line
            PaintedMesh.cover(colors, reach < 0.96, star)
            PaintedMesh.cover(colors, reach < 0.84, line)
            PaintedMesh.cover(colors, reach < 0.77, field)
            away = numpy.abs((turn + math.pi / 5) % (math.tau / 5) - math.pi / 5)
            for size, color in ((0.68, line), (0.56, star)):
                PaintedMesh.cover(colors, PaintedMesh.in_star(reach, away, size), color)
            return colors

        return PaintedMesh.draw(128, paint)

    @staticmethod
    def in_star(reach: numpy.ndarray, away: numpy.ndarray, size: float) -> numpy.ndarray:
        """Tells which places lie inside a star of five points, by their distance from its middle and their turn from its nearest point."""
        inner = size * 0.50
        x, y = reach * numpy.cos(away), reach * numpy.sin(away)
        notch = (inner * math.cos(math.pi / 5), inner * math.sin(math.pi / 5))
        return (x - size) * notch[1] - y * (notch[0] - size) < 0

    @staticmethod
    def cap(light: tuple, dark: tuple, under: tuple, dot: tuple, dots: tuple) -> Image:
        """The top of a mushroom seen from its tip, where the rim lies at a distance of 1, with the round dots of each ring in `dots`, a tilt from the tip, a count and an angle. The corners hold the color of its lower side."""

        def paint(x: numpy.ndarray, y: numpy.ndarray) -> numpy.ndarray:
            tilt, turn = numpy.hypot(x, y) * math.pi / 2, numpy.arctan2(y, x)
            out = (numpy.sin(tilt) * numpy.cos(turn), numpy.cos(tilt), numpy.sin(tilt) * numpy.sin(turn))
            share = ((tilt / (math.pi / 2)) ** 2.2).clip(0, 1)[:, :, None]
            colors = numpy.array(light) * (1 - share) + numpy.array(dark) * share
            for lean, count, angle in dots:
                for step in range(count):
                    way = math.tau * (step + 0.5) / count
                    middle = (math.sin(lean) * math.cos(way), math.cos(lean), math.sin(lean) * math.sin(way))
                    near = sum(a * b for a, b in zip(out, middle, strict=True))
                    PaintedMesh.cover(colors, near > math.cos(angle), dot)
            PaintedMesh.cover(colors, tilt > math.pi / 2 * 1.04, under)
            return colors

        return PaintedMesh.draw(128, paint)

    @staticmethod
    def on_cap(position: tuple, normal: tuple, foot: float, radius: float, height: float) -> tuple:
        """Returns where a point of a mushroom lies on the picture of its cap."""
        if normal[1] < -0.2:
            return 0.02, 0.02
        x, y, z = position[0] / radius, max(position[1] - foot, 0.0) / height, position[2] / radius
        across = math.hypot(x, z)
        share = math.atan2(across, y) / (math.pi / 2) / max(across, 1e-9)
        return 0.5 + 0.5 * x * share, 0.5 + 0.5 * z * share
