"""Builds the parts of the tank of the Nodes test and its prefab from their painting.

The painting is `tank-parts.png`, the hull with its track, the turret, the gun barrel, a road wheel and the pennant of one toy tank on flat magenta, painted with the "codex" command line in the style of the README of the test project. The inside of the track of the hull is an empty band where the road wheels turn. Run it from the repository with `uv run samples/tests/tools/nodes-2d/pack-tank.py <folder of the painting>`.

The tool cuts the parts, scales them so the hull is `HULL` units long at `DENSITY` pixels a unit, draws the pill of the name tag, and packs them into `content/nodes-2d/parts.png`. It finds the band of the track by its color and writes `content/nodes-2d/tank.prefab`, a description of 2D nodes whose components show the parts: the hull with five road wheels spread along the band, the turret on the deck with the barrel and the pennant behind it, and above them the tag, a pill with the name of the tank, which stays readable when the tank faces left.
"""

import json
import sys
from pathlib import Path
from typing import ClassVar

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class TankPacker:
    """Packs the painted parts of the tank of the Nodes test into their atlas and writes the prefab that puts them together."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "nodes-2d"
    HULL = 132
    DENSITY = 2.5
    WHEELS = 5
    GAP = 4
    # The color of the band inside the track, and how much of its height a road wheel fills.
    BAND = (66, 80, 83)
    WHEEL_FILL = 0.92
    # Places on the painting: the middle of the bottom of the turret on the deck of the hull, the socket of the barrel on the turret, the collar of the barrel, the foot of the pennant pole on the turret and the foot of the pole on the pennant.
    SEAT = (405, 412)
    SOCKET = (1338, 316)
    COLLAR = (984, 505)
    MAST = (1084, 250)
    POLE = (1310, 834)
    # The pill of the tag in units: its size, its border and the gap between it and the top of the pennant.
    PILL = (100, 34)
    PILL_BORDER = 2.5
    TAG_GAP = 10
    PILL_FILL = (47, 51, 82, 235)
    PILL_RIM = (21, 23, 42, 255)
    LABEL: ClassVar[dict[str, object]] = {"size": 22, "color": "#FFF2F3FF", "anchor": [0.5, 0.5], "layer": 1}

    @staticmethod
    def area(box: tuple[int, int, int, int]) -> int:
        return (box[2] - box[0]) * (box[3] - box[1])

    @staticmethod
    def identify(boxes: list[tuple[int, int, int, int]]) -> dict:
        """Names the parts by their shapes: the largest is the hull, the longest the barrel, the tallest the pennant, and of the other two the smaller is the wheel."""
        rest = sorted(boxes, key=TankPacker.area, reverse=True)
        names = {"hull": rest.pop(0)}
        names["barrel"] = max(rest, key=lambda box: (box[2] - box[0]) / (box[3] - box[1]))
        rest.remove(names["barrel"])
        names["flag"] = max(rest, key=lambda box: (box[3] - box[1]) / (box[2] - box[0]))
        rest.remove(names["flag"])
        names["wheel"], names["turret"] = sorted(rest, key=TankPacker.area)
        return names

    @staticmethod
    def band(painted: Image, hull: tuple[int, int, int, int]) -> tuple[int, int, int, int]:
        """Returns the box of the band inside the track, the pixels of the hull of its color."""
        xs, ys = [], []
        for y in range(hull[1], hull[3]):
            for x in range(hull[0], hull[2], 2):
                color = painted.pixels[(y * painted.width + x) * 4 : (y * painted.width + x) * 4 + 3]
                if all(abs(value - target) <= 6 for value, target in zip(color, TankPacker.BAND, strict=True)):
                    xs.append(x)
                    ys.append(y)
        return min(xs), min(ys), max(xs), max(ys)

    @staticmethod
    def pill(width: int, height: int, border: float) -> Image:
        """Draws a pill with round ends, its rim inside its edge, sampled four times on each axis so its edges are smooth."""
        image = Image.blank(width, height)
        radius = height / 2
        fill_color, rim_color = TankPacker.PILL_FILL, TankPacker.PILL_RIM
        for y in range(height):
            for x in range(width):
                fill = rim = 0
                for sy in range(4):
                    for sx in range(4):
                        px, py = x + (sx + 0.5) / 4, y + (sy + 0.5) / 4
                        cx = min(max(px, radius), width - radius)
                        distance = ((px - cx) ** 2 + (py - radius) ** 2) ** 0.5
                        if distance <= radius:
                            if distance >= radius - border:
                                rim += 1
                            else:
                                fill += 1
                cover = (fill + rim) / 16
                if cover:
                    color = [(fill_color[channel] * fill + rim_color[channel] * rim) / (fill + rim) for channel in range(3)]
                    alpha = (fill_color[3] * fill + rim_color[3] * rim) / (fill + rim) * cover
                    image.pixels[(y * width + x) * 4 : (y * width + x) * 4 + 4] = bytes((*(round(value) for value in color), round(alpha)))
        return image

    @staticmethod
    def sprite(places: dict[str, tuple[int, int, int, int]], name: str, **extra: object) -> dict:
        """Returns the components of a node that shows the sprite of a part from its place in the atlas."""
        left, top, width, height = places[name]
        density = TankPacker.DENSITY
        size = [round(width / density, 2), round(height / density, 2)]
        return {"sprite2d": {"texture": "nodes-2d/parts.png", "filter": "linear", "source": [left, top, width, height], "size": size, **extra}}

    @staticmethod
    def middle(box: tuple[int, int, int, int]) -> tuple[float, float]:
        return (box[0] + box[2]) / 2, (box[1] + box[3]) / 2

    @staticmethod
    def offset(point: tuple[float, float], origin: tuple[float, float], unit: float) -> tuple[float, float]:
        """Returns where a point of the painting lies from an origin, in units."""
        return round((point[0] - origin[0]) * unit, 2), round((point[1] - origin[1]) * unit, 2)

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the painting, such as "uv run samples/tests/tools/nodes-2d/pack-tank.py build/art/anim".')
        painted = Image.read(Path(sys.argv[1]) / "tank-parts.png")
        boxes = TankPacker.identify(PaintedSheet.parts(PaintedSheet.key(painted)))
        hull = boxes["hull"]
        unit = TankPacker.HULL / (hull[2] - hull[0])
        density = TankPacker.DENSITY
        track = TankPacker.band(painted, hull)
        wheel_size = (track[3] - track[1]) * TankPacker.WHEEL_FILL
        wheel_box = boxes["wheel"]
        scales = {name: unit * density for name in boxes}
        scales["wheel"] = wheel_size / (wheel_box[2] - wheel_box[0]) * unit * density
        images = {name: PaintedSheet.trimmed(PaintedSheet.cut(painted, box, scales[name], margin=8), margin=1) for name, box in boxes.items()}
        pill = TankPacker.PILL
        images["pill"] = TankPacker.pill(round(pill[0] * density), round(pill[1] * density), TankPacker.PILL_BORDER * density)

        # The parts sit in one row, tallest first, in an atlas as wide as they need.
        order = ["hull", "turret", "flag", "barrel", "wheel", "pill"]
        places, x = {}, TankPacker.GAP
        for name in order:
            places[name] = (x, TankPacker.GAP, images[name].width, images[name].height)
            x += images[name].width + TankPacker.GAP
        atlas = Image.blank(x, max(image.height for image in images.values()) + 2 * TankPacker.GAP)
        for name, (left, top, _, _) in places.items():
            atlas.paste(images[name], left, top)
        atlas.write(TankPacker.CONTENT / "parts.png")

        hull_middle, turret_box = TankPacker.middle(hull), boxes["turret"]
        turret_middle = TankPacker.middle(turret_box)
        turret_x, turret_y = TankPacker.offset((TankPacker.SEAT[0], TankPacker.SEAT[1] - (turret_box[3] - turret_middle[1])), hull_middle, unit)
        barrel_box, flag_box = boxes["barrel"], boxes["flag"]
        barrel_x, barrel_y = TankPacker.offset(TankPacker.SOCKET, turret_middle, unit)
        flag_x, flag_y = TankPacker.offset(TankPacker.MAST, turret_middle, unit)
        flag_top = turret_y + flag_y - (flag_box[3] - flag_box[1]) * unit
        wheel_y = round(((track[1] + track[3]) / 2 - hull_middle[1]) * unit, 2)
        first, last = track[0] + wheel_size / 2, track[2] - wheel_size / 2
        count = TankPacker.WHEELS
        wheel = TankPacker.sprite(places, "wheel")
        wheels = [{"name": f"wheel{index + 1}", "x": round((first + (last - first) * index / (count - 1) - hull_middle[0]) * unit, 2), "y": wheel_y, "components": wheel} for index in range(count)]
        barrel_pivot = round((TankPacker.COLLAR[0] - barrel_box[0]) / (barrel_box[2] - barrel_box[0]), 3)
        flag_pivot = round((TankPacker.POLE[0] - flag_box[0]) / (flag_box[2] - flag_box[0]), 3)
        pill_frame = {
            "texture": "nodes-2d/parts.png",
            "filter": "linear",
            "source": list(places["pill"]),
            "borders": [pill[1] * density / 2] * 4,
            "size": [pill[0], pill[1]],
            "borderScale": round(1 / density, 3),
        }
        turret = {
            "name": "turret",
            "x": turret_x,
            "y": turret_y,
            "components": TankPacker.sprite(places, "turret"),
            "children": [
                {"name": "barrel", "x": barrel_x, "y": barrel_y, "layer": -1, "components": TankPacker.sprite(places, "barrel", pivot=[barrel_pivot, 0.5])},
                {"name": "flag", "x": flag_x, "y": flag_y, "layer": -1, "components": TankPacker.sprite(places, "flag", pivot=[flag_pivot, 1])},
            ],
        }
        tag = {
            "name": "tag",
            "y": round(flag_top - TankPacker.TAG_GAP - pill[1] / 2, 2),
            "layer": 2,
            "children": [{"name": "pill", "components": {"frame2d": pill_frame}}, {"name": "label", "components": {"text2d": {"text": "Tank", **TankPacker.LABEL}}}],
        }
        prefab = {"dimension": 2, "name": "tank", "components": TankPacker.sprite(places, "hull"), "children": [*wheels, turret, tag]}
        (TankPacker.CONTENT / "tank.prefab").write_text(json.dumps(prefab, indent=4) + "\n", encoding="utf-8")


if __name__ == "__main__":
    TankPacker.main()
