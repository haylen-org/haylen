"""Builds the cutout puppet of the skeleton test from its painting: the atlas of its parts and the skeleton that rigs them.

The painting is `puppet-parts.png`, the nine parts of the puppet in a grid of five columns and two rows on flat magenta, painted with the "codex" command line in the style of the README of the test project: the head, the torso, the upper arm, the forearm, the thigh, the shin with its boot, the cap, the crown and the cape. Every limb is a capsule with round ends, so the parts overlap at round joints and the cuts never show. Run it from the repository with `uv run samples/tests/tools/animation-2d/pack-puppet.py <folder of the painting>`.

The tool cuts the parts, scales the head up and the limbs down from the size of the torso so the puppet has the proportions of the characters of the repository, and packs them at `DENSITY` pixels for each unit of the skeleton into `content/animation-2d/puppet.png` with their frames in `puppet.json`. It measures the joints on the parts, the round end of each limb, the neck, the shoulders and the hips of the torso, and writes `puppet.skeleton`: a puppet that stands on its root at the feet, a little over 200 units tall, with its limbs pointing down in a relaxed pose, the forearms under the sleeves and the thighs over the shins, a cape mesh behind the torso, a cap on the head that the skin `royal` swaps for a crown, the inverse kinematics of the front arm and the animations `idle`, `walk`, `wave` and `flap`, whose walk reports the steps of both feet.
"""

import json
import sys
from pathlib import Path
from typing import ClassVar

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class PuppetPacker:
    """Packs the painted parts of the cutout puppet into their atlas and writes the skeleton that rigs them, from the joints it measures on the parts."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "animation-2d"
    NAMES = ("head", "torso", "upperArm", "forearm", "thigh", "shin", "cap", "crown", "cape")
    # How much larger or smaller than the torso each part is drawn.
    SIZES: ClassVar[dict[str, float]] = {"head": 1.3, "upperArm": 0.85, "forearm": 0.85, "thigh": 0.85, "shin": 0.85, "cap": 1.3, "crown": 1.3}
    HEIGHT = 205
    DENSITY = 2.5
    ATLAS_WIDTH = 1024
    GAP = 4
    # Places on the parts at the size of the painting: where the neck of the torso meets the head, the shoulders, the hips and the clasp of the cape, the point of each hat that sits on its spot of the head, and how deep the elbow sits inside the sleeve.
    NECK = (96, 14)
    SHOULDERS: ClassVar[dict[str, tuple[int, int]]] = {"front": (156, 62), "back": (26, 62)}
    HIPS: ClassVar[dict[str, tuple[int, int]]] = {"front": (121, 182), "back": (77, 182)}
    CLASP = (68, 34)
    HEAD_NECK = (128, 206)
    HATS: ClassVar[dict[str, tuple[tuple[int, int], tuple[int, int]]]] = {"cap": ((100, 118), (122, 44)), "crown": ((69, 96), (122, 22))}
    ELBOW_DEPTH = 34
    # The relaxed pose in degrees, clockwise from the right, where 90 points straight down.
    POSE: ClassVar[dict[str, int]] = {"frontUpper": 82, "frontFore": -14, "backUpper": 90, "backFore": -16, "frontThigh": 86, "frontShin": 4, "backThigh": 95, "backShin": -5}
    SHADE = "#FFBDBDCC"
    # The cape hangs from its clasp behind the neck as a mesh of this many columns and rows of cells, whose lower rows the flap pushes back.
    CAPE_COLUMNS = 2
    CAPE_ROWS = 3

    def __init__(self, raw: dict[str, Image], images: dict[str, Image], unit: float) -> None:
        self.raw = raw
        self.images = images
        self.unit = unit
        self.hip = ((PuppetPacker.HIPS["front"][0] + PuppetPacker.HIPS["back"][0]) / 2, PuppetPacker.HIPS["front"][1])

    @staticmethod
    def middle(part: Image, y: int) -> tuple[float, float]:
        """Returns the middle of the columns that a row of a part covers, and their width."""
        xs = [x for x in range(part.width) if part.alpha(x, y) > PaintedSheet.VISIBLE]
        return (min(xs) + max(xs)) / 2, max(xs) - min(xs)

    @staticmethod
    def measure(part: Image) -> dict:
        """Returns the joints of a limb: the middle of its round top end and of its round bottom end, from the columns its top and bottom rows cover."""
        top_x, top_width = PuppetPacker.middle(part, round(part.height * 0.3))
        bottom_x, bottom_width = PuppetPacker.middle(part, round(part.height * 0.7))
        return {"top": (top_x, top_width / 2), "bottom": (bottom_x, part.height - bottom_width / 2)}

    @staticmethod
    def pack(images: dict[str, Image]) -> tuple[Image, dict]:
        """Packs the parts in shelves, tallest first, and returns the atlas with the place of each part."""
        gap = PuppetPacker.GAP
        order = sorted(images, key=lambda name: -images[name].height)
        places, x, y, shelf = {}, gap, gap, 0
        for name in order:
            image = images[name]
            if x + image.width + gap > PuppetPacker.ATLAS_WIDTH:
                x, y, shelf = gap, y + shelf + gap, 0
            places[name] = (x, y, image.width, image.height)
            x, shelf = x + image.width + gap, max(shelf, image.height)
        height = y + shelf + gap
        atlas = Image.blank(PuppetPacker.ATLAS_WIDTH, height)
        for name, (left, top, _, _) in places.items():
            atlas.paste(images[name], left, top)
        return atlas, places

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the painting, such as "uv run samples/tests/tools/animation-2d/pack-puppet.py build/art/anim".')
        painted = Image.read(Path(sys.argv[1]) / "puppet-parts.png")
        boxes = dict(zip(PuppetPacker.NAMES, PaintedSheet.parts(PaintedSheet.key(painted)), strict=True))

        # The legs, the torso and the head set the height of the puppet, so one unit of the skeleton is this share of a pixel of the painting.
        raw = {name: PaintedSheet.key(painted.crop(box[0], box[1], box[2] - box[0], box[3] - box[1])) for name, box in boxes.items()}
        thigh, shin, upper, fore = (PuppetPacker.measure(raw[name]) for name in ("thigh", "shin", "upperArm", "forearm"))
        sizes = PuppetPacker.SIZES
        leg = sizes["thigh"] * (thigh["bottom"][1] - thigh["top"][1]) + sizes["shin"] * (raw["shin"].height - shin["top"][1])
        stature = leg + PuppetPacker.HIPS["front"][1] - PuppetPacker.NECK[1] + sizes["head"] * PuppetPacker.HEAD_NECK[1]
        unit = PuppetPacker.HEIGHT / stature

        images = {name: PaintedSheet.trimmed(PaintedSheet.cut(painted, box, unit * PuppetPacker.DENSITY * sizes.get(name, 1.0), margin=8), margin=1) for name, box in boxes.items()}
        atlas, places = PuppetPacker.pack(images)
        atlas.write(PuppetPacker.CONTENT / "puppet.png")
        frames = {name: {"frame": {"x": x, "y": y, "w": w, "h": h}} for name, (x, y, w, h) in places.items()}
        (PuppetPacker.CONTENT / "puppet.json").write_text(
            json.dumps({"frames": frames, "meta": {"image": "puppet.png", "size": {"w": atlas.width, "h": atlas.height}}}, indent=4) + "\n", encoding="utf-8"
        )
        skeleton = PuppetPacker(raw, images, unit).skeleton(thigh, shin, upper, fore, leg)
        (PuppetPacker.CONTENT / "puppet.skeleton").write_text(json.dumps(skeleton, indent=4) + "\n", encoding="utf-8")

    def units(self, name: str, value: float) -> float:
        """Returns a length in pixels of the painting of a part as units of the skeleton."""
        return round(value * self.unit * PuppetPacker.SIZES.get(name, 1.0), 2)

    def size(self, name: str) -> dict:
        return {"width": round(self.images[name].width / PuppetPacker.DENSITY, 2), "height": round(self.images[name].height / PuppetPacker.DENSITY, 2)}

    def limb(self, name: str, joint: tuple[float, float]) -> dict:
        """A region of a vertical limb on a bone that points down along it, turned back upright, with its top joint on the bone."""
        part = self.raw[name]
        return {"frame": name, "x": self.units(name, part.height / 2 - joint[1]), "y": self.units(name, joint[0] - part.width / 2), "rotation": -90, **self.size(name)}

    def placed(self, name: str, anchor: tuple[float, float], at: tuple[float, float] = (0, 0)) -> dict:
        """A region of an upright part whose point `anchor` sits on `at` of its bone."""
        part = self.raw[name]
        return {"frame": name, "x": round(at[0] + self.units(name, part.width / 2 - anchor[0]), 2), "y": round(at[1] + self.units(name, part.height / 2 - anchor[1]), 2), **self.size(name)}

    def torso_point(self, point: tuple[float, float]) -> tuple[float, float]:
        """Returns a place on the torso as units from the middle of the hips."""
        return self.units("torso", point[0] - self.hip[0]), self.units("torso", point[1] - self.hip[1])

    @staticmethod
    def flap(amount: float) -> list[float]:
        """Returns the offsets of the vertices of the cape that push its lower rows back by up to `amount`."""
        columns, rows = PuppetPacker.CAPE_COLUMNS, PuppetPacker.CAPE_ROWS
        return [value for row in range(rows + 1) for column in range(columns + 1) for value in (round(-amount * (row / rows) ** 2, 2), 0)]

    @staticmethod
    def rotations(keys: list[tuple[float, float]]) -> list[dict]:
        return [{"time": time, "value": value, "curve": "sineInOut"} for time, value in keys]

    def bones(self, shin: dict, upper: dict, fore: dict, leg: float, thigh_length: float) -> list[dict]:
        """Returns the bones of the puppet: the root at the feet, the hip, the torso with the head, the arms from the shoulders and the legs from the hips, and the target of the reach."""
        pose = PuppetPacker.POSE
        upper_length = self.units("upperArm", self.raw["upperArm"].height - PuppetPacker.ELBOW_DEPTH - upper["top"][1])
        fist = self.units("forearm", fore["bottom"][1] - fore["top"][1])
        neck = self.torso_point(PuppetPacker.NECK)
        bones = [
            {"name": "root"},
            {"name": "hip", "parent": "root", "y": -round(leg * self.unit, 2)},
            {"name": "torso", "parent": "hip", "length": round(-neck[1], 2)},
            {"name": "head", "parent": "torso", "x": neck[0], "y": neck[1]},
        ]
        for side in ("back", "front"):
            x, y = self.torso_point(PuppetPacker.SHOULDERS[side])
            bones.append({"name": f"{side}Upper", "parent": "torso", "x": x, "y": y, "rotation": pose[f"{side}Upper"], "length": upper_length})
            bones.append({"name": f"{side}Fore", "parent": f"{side}Upper", "x": upper_length, "rotation": pose[f"{side}Fore"], "length": fist})
        for side in ("back", "front"):
            x, y = self.torso_point(PuppetPacker.HIPS[side])
            bones.append({"name": f"{side}Thigh", "parent": "hip", "x": x, "rotation": pose[f"{side}Thigh"], "length": thigh_length})
            bones.append({"name": f"{side}Shin", "parent": f"{side}Thigh", "x": thigh_length, "rotation": pose[f"{side}Shin"], "length": self.units("shin", self.raw["shin"].height - shin["top"][1])})
        bones.append({"name": "aim", "parent": "root", "x": 110, "y": -150})
        return bones

    def cape(self) -> dict:
        """Returns the mesh of the cape, which hangs from its clasp behind the neck."""
        columns, rows = PuppetPacker.CAPE_COLUMNS, PuppetPacker.CAPE_ROWS
        cape = self.raw["cape"]
        clasp = self.torso_point(PuppetPacker.CLASP)
        left, top = clasp[0] - self.units("cape", cape.width / 2), clasp[1] - self.units("cape", 18)
        width, height = self.units("cape", cape.width), self.units("cape", cape.height)
        vertices, uvs, triangles = [], [], []
        for row in range(rows + 1):
            for column in range(columns + 1):
                vertices += [round(left + width * column / columns, 2), round(top + height * row / rows, 2)]
                uvs += [column / columns, row / rows]
        for row in range(rows):
            for column in range(columns):
                first = row * (columns + 1) + column
                below = first + columns + 1
                triangles += [first, first + 1, below + 1, first, below + 1, below]
        return {"type": "mesh", "frame": "cape", "vertices": vertices, "uvs": uvs, "triangles": triangles}

    def skeleton(self, thigh: dict, shin: dict, upper: dict, fore: dict, leg: float) -> dict:
        thigh_length = self.units("thigh", thigh["bottom"][1] - thigh["top"][1])
        fist = self.units("forearm", fore["bottom"][1] - fore["top"][1])
        shade = PuppetPacker.SHADE
        slots = [
            {"name": "backFore", "bone": "backFore", "attachment": "forearm", "color": shade},
            {"name": "backUpper", "bone": "backUpper", "attachment": "upperArm", "color": shade},
            {"name": "backShin", "bone": "backShin", "attachment": "shin", "color": shade},
            {"name": "backThigh", "bone": "backThigh", "attachment": "thigh", "color": shade},
            {"name": "cape", "bone": "torso", "attachment": "cape"},
            {"name": "frontShin", "bone": "frontShin", "attachment": "shin"},
            {"name": "frontThigh", "bone": "frontThigh", "attachment": "thigh"},
            {"name": "torso", "bone": "torso", "attachment": "torso"},
            {"name": "head", "bone": "head", "attachment": "head"},
            {"name": "hat", "bone": "head", "attachment": "hat"},
            {"name": "frontFore", "bone": "frontFore", "attachment": "forearm"},
            {"name": "frontUpper", "bone": "frontUpper", "attachment": "upperArm"},
            {"name": "hand", "bone": "frontFore", "attachment": "hand"},
        ]

        head_neck = PuppetPacker.HEAD_NECK
        hats = {name: self.placed(name, anchor, (self.units("head", spot[0] - head_neck[0]), self.units("head", spot[1] - head_neck[1]))) for name, (anchor, spot) in PuppetPacker.HATS.items()}
        default = {
            "backUpper": {"upperArm": self.limb("upperArm", upper["top"])},
            "frontUpper": {"upperArm": self.limb("upperArm", upper["top"])},
            "backFore": {"forearm": self.limb("forearm", fore["top"])},
            "frontFore": {"forearm": self.limb("forearm", fore["top"])},
            "backThigh": {"thigh": self.limb("thigh", thigh["top"])},
            "frontThigh": {"thigh": self.limb("thigh", thigh["top"])},
            "backShin": {"shin": self.limb("shin", shin["top"])},
            "frontShin": {"shin": self.limb("shin", shin["top"])},
            "torso": {"torso": self.placed("torso", self.hip)},
            "head": {"head": self.placed("head", head_neck)},
            "hat": {"hat": hats["cap"]},
            "cape": {"cape": self.cape()},
            "hand": {"hand": {"type": "point", "x": fist}},
        }

        rotations = PuppetPacker.rotations
        bob = [{"time": time, "x": 0, "y": y, "curve": "sineInOut"} for time, y in ((0, 0), (0.2, -4), (0.4, 0), (0.6, -4), (0.8, 0))]
        walk = {
            "duration": 0.8,
            "bones": {
                "frontThigh": {"rotate": rotations([(0, 24), (0.4, -24), (0.8, 24)])},
                "backThigh": {"rotate": rotations([(0, -24), (0.4, 24), (0.8, -24)])},
                "frontShin": {"rotate": rotations([(0, 0), (0.2, -36), (0.4, 0), (0.8, 0)])},
                "backShin": {"rotate": rotations([(0, 0), (0.4, 0), (0.6, -36), (0.8, 0)])},
                "frontUpper": {"rotate": rotations([(0, -22), (0.4, 22), (0.8, -22)])},
                "backUpper": {"rotate": rotations([(0, 22), (0.4, -22), (0.8, 22)])},
                "frontFore": {"rotate": rotations([(0, -18), (0.4, 0), (0.8, -18)])},
                "backFore": {"rotate": rotations([(0, 0), (0.4, -18), (0.8, 0)])},
                "head": {"rotate": rotations([(0, 0), (0.2, 2), (0.4, 0), (0.6, 2), (0.8, 0)])},
                "hip": {"translate": bob},
            },
            "events": [{"time": 0.0, "name": "step", "text": "front"}, {"time": 0.4, "name": "step", "text": "back"}],
        }
        idle = {
            "duration": 2.4,
            "bones": {
                "torso": {"translate": [{"time": time, "x": 0, "y": y, "curve": "sineInOut"} for time, y in ((0, 0), (1.2, 1.5), (2.4, 0))], "rotate": rotations([(0, 0), (1.2, -1.5), (2.4, 0)])},
                "head": {"rotate": rotations([(0, 0), (1.2, 3), (2.4, 0)])},
                "frontUpper": {"rotate": rotations([(0, -3), (1.2, 4), (2.4, -3)])},
                "backUpper": {"rotate": rotations([(0, 3), (1.2, -4), (2.4, 3)])},
                "frontFore": {"rotate": rotations([(0, 0), (1.2, -5), (2.4, 0)])},
            },
        }
        wave = {"duration": 0.8, "bones": {"backUpper": {"rotate": rotations([(0, 112), (0.8, 112)])}, "backFore": {"rotate": rotations([(0, 15), (0.4, 60), (0.8, 15)])}}}
        flap = PuppetPacker.flap
        flapping = {
            "duration": 1.2,
            "deform": {"cape": {"cape": [{"time": 0, "offsets": flap(0), "curve": "sineInOut"}, {"time": 0.6, "offsets": flap(16), "curve": "sineInOut"}, {"time": 1.2, "offsets": flap(0)}]}},
        }
        return {
            "atlas": "puppet.json",
            "bones": self.bones(shin, upper, fore, leg, thigh_length),
            "slots": slots,
            "skins": {"default": default, "royal": {"hat": {"hat": hats["crown"]}}},
            "ik": [{"name": "reach", "bones": ["frontUpper", "frontFore"], "target": "aim", "bendPositive": False, "mix": 0}],
            "animations": {"walk": walk, "idle": idle, "wave": wave, "flap": flapping},
        }


if __name__ == "__main__":
    PuppetPacker.main()
