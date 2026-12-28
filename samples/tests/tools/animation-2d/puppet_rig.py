from typing import ClassVar

from puppet_part import PuppetPart


class PuppetRig:
    """The skeleton that rigs the parts of the cutout puppet: its bones, the slots that draw the parts and their attachments. The bones of the limbs point down along them at rest. Each arm and each leg is one mesh that bends over its elbow or knee by weights, the boot bends over the ankle, the glove covers the wrist, and the mantle and the skirt of the tunic cover the shoulders and the hips, so no joint shows a cut."""

    # Places on the paintings, in their pixels.
    NECK = (772, 270)
    HIP = (778, 660)
    SHOULDERS: ClassVar[dict[str, tuple[int, int]]] = {"front": (676, 398), "back": (876, 398)}
    HEAD_NECK = (561, 800)
    MANTLE = ((1296, 480), (802, 368))
    CAPE = ((1136, 134), (748, 366))
    HATS: ClassVar[dict[str, tuple[tuple[int, int], tuple[int, int]]]] = {"cap": ((400, 690), (490, 400)), "crown": ((1143, 706), (480, 330))}
    # Each limb runs down one axis of its painting through the joints at its top, its middle and its end. The axis lies toward the side that the limb folds to, so the fold stays flat.
    ARM: ClassVar[dict[str, int]] = {"axis": 372, "top": 425, "middle": 540, "end": 640}
    LEG: ClassVar[dict[str, int]] = {"axis": 596, "top": 395, "middle": 575, "end": 640}
    ANKLE = (182, 560)
    CUFF = 366
    HEEL = 105
    BALL = 370
    SOLE = 688
    WRISTS: ClassVar[dict[str, tuple[int, int]]] = {"hand": (602, 430), "fist": (937, 430), "open": (1298, 610)}
    # The middle of the palm of the fist, which holds what the puppet carries.
    PALM = (950, 580)
    # The shaft of the boot is this much shorter than its painting, so the shin is as long as the thigh.
    SHAFT = 0.9
    # How far each leg stands from the middle of the hips, in units.
    HIPS: ClassVar[dict[str, float]] = {"front": -9, "back": 3.5}
    # The half of the length over which a limb bends, in units.
    BEND: ClassVar[dict[str, float]] = {"elbow": 6, "knee": 12, "ankle": 7}
    # How much higher the bend of the ankle lies for each unit toward the toe.
    INSTEP = 0.45
    SHADE = "#FFD6CCD8"
    CAPE_COLUMNS = 4
    CAPE_ROWS = 9
    # The cape narrows as it is seen from the side, and hangs back from the shoulders by this share of its length.
    CAPE_WIDTH = 0.85
    CAPE_LEAN = 0.16

    def __init__(self, parts: dict[str, PuppetPart]) -> None:
        self.parts = parts
        self.upper_arm = parts["arm"].units(self.ARM["middle"] - self.ARM["top"])
        self.forearm = parts["arm"].units(self.ARM["end"] - self.ARM["middle"])
        self.palm = self.forearm + parts["fist"].units(self.PALM[1] - self.WRISTS["fist"][1])
        self.thigh = parts["leg"].units(self.LEG["middle"] - self.LEG["top"])
        self.shin = parts["leg"].units(self.LEG["end"] - self.LEG["middle"]) + parts["boot"].units(self.ANKLE[1] - self.CUFF) * self.SHAFT
        self.ankle = parts["boot"].units(self.SOLE - self.ANKLE[1])
        self.heel = parts["boot"].units(self.ANKLE[0] - self.HEEL)
        self.ball = parts["boot"].units(self.BALL - self.ANKLE[0])
        self.hip = self.thigh + self.shin + self.ankle

    def torso_place(self, point: tuple[int, int]) -> tuple[float, float]:
        """Returns a place on the painting of the torso as units from the hips."""
        return self.parts["torso"].offset(point, self.HIP)

    def bones(self) -> list[dict]:
        neck = self.torso_place(self.NECK)
        cape = self.torso_place(self.CAPE[1])
        bones = [
            {"name": "root"},
            {"name": "hip", "parent": "root", "y": -self.hip},
            {"name": "torso", "parent": "hip"},
            {"name": "head", "parent": "torso", "x": neck[0], "y": neck[1]},
            {"name": "cape", "parent": "torso", "x": cape[0], "y": cape[1]},
        ]
        for side in ("back", "front"):
            x, y = self.torso_place(self.SHOULDERS[side])
            bones += [
                {"name": f"{side}Upper", "parent": "torso", "x": x, "y": y, "rotation": 90, "length": self.upper_arm},
                {"name": f"{side}Fore", "parent": f"{side}Upper", "x": self.upper_arm, "length": self.palm},
                {"name": f"{side}Hand", "parent": f"{side}Fore", "x": self.forearm},
                {"name": f"{side}Thigh", "parent": "hip", "x": self.HIPS[side], "rotation": 90, "length": self.thigh},
                {"name": f"{side}Shin", "parent": f"{side}Thigh", "x": self.thigh, "length": self.shin},
                {"name": f"{side}Foot", "parent": f"{side}Shin", "x": self.shin, "rotation": -90},
            ]
        bones.append({"name": "aim", "parent": "root", "x": 60, "y": -130})
        return [{key: round(value, 2) if isinstance(value, float) else value for key, value in bone.items()} for bone in bones]

    def slots(self) -> list[dict]:
        """Returns the slots in the order they draw: the limbs of the far side in the shade, the cape behind the body, the near leg, the body, the near arm and the mantle over its shoulder."""
        far = {"color": self.SHADE}
        return [
            {"name": "cape", "bone": "cape", "attachment": "cape"},
            {"name": "backArm", "bone": "backUpper", "attachment": "arm", **far},
            {"name": "backHand", "bone": "backHand", "attachment": "hand", **far},
            {"name": "backLeg", "bone": "backThigh", "attachment": "leg", **far},
            {"name": "backBoot", "bone": "backFoot", "attachment": "boot", **far},
            {"name": "frontLeg", "bone": "frontThigh", "attachment": "leg"},
            {"name": "frontBoot", "bone": "frontFoot", "attachment": "boot"},
            {"name": "torso", "bone": "torso", "attachment": "torso"},
            {"name": "head", "bone": "head", "attachment": "head"},
            {"name": "hat", "bone": "head", "attachment": "hat"},
            {"name": "frontArm", "bone": "frontUpper", "attachment": "arm"},
            {"name": "frontHand", "bone": "frontHand", "attachment": "hand"},
            {"name": "mantle", "bone": "torso", "attachment": "mantle"},
            {"name": "hand", "bone": "frontFore", "attachment": "hand"},
        ]

    def skins(self) -> dict:
        """Returns the attachments of the slots, where the skin `royal` swaps the cap for the crown."""
        parts = self.parts
        hats = {name: parts[name].region(anchor, parts["head"].offset(spot, self.HEAD_NECK)) for name, (anchor, spot) in self.HATS.items()}
        default = {
            "cape": {"cape": self.cape()},
            "torso": {"torso": parts["torso"].region(self.HIP)},
            "head": {name: parts[name].region(self.HEAD_NECK) for name in ("head", "blink")},
            "hat": {"hat": hats["cap"]},
            "mantle": {"mantle": parts["mantle"].region(self.MANTLE[0], self.torso_place(self.MANTLE[1]))},
            "hand": {"hand": {"type": "point", "x": round(self.palm, 2)}},
        }
        for side in ("back", "front"):
            default[f"{side}Arm"] = {"arm": self.limb("arm", self.ARM, (f"{side}Upper", f"{side}Fore"), self.upper_arm, self.BEND["elbow"])}
            default[f"{side}Leg"] = {"leg": self.limb("leg", self.LEG, (f"{side}Thigh", f"{side}Shin"), self.thigh, self.BEND["knee"])}
            default[f"{side}Boot"] = {"boot": self.boot(side)}
            default[f"{side}Hand"] = {name: parts[name].region(wrist, turn=90 if name == "open" else -90) for name, wrist in self.WRISTS.items()}
        return {"default": default, "royal": {"hat": {"hat": hats["crown"]}}}

    @staticmethod
    def share(distance: float, bend: float) -> float:
        """Returns how much the lower of two bones holds a vertex at a distance past their joint, easing over the bend."""
        progress = min(1.0, max(0.0, (distance + bend) / (2 * bend)))
        return progress * progress * (3 - 2 * progress)

    @staticmethod
    def weights(upper: tuple[str, float, float], lower: tuple[str, float, float], share: float) -> list[dict]:
        """Returns the weights of a vertex between two bones, each given with the place of the vertex in its space."""
        return [{"bone": bone, "x": round(x, 2), "y": round(y, 2), "weight": round(weight, 3)} for (bone, x, y), weight in ((upper, 1 - share), (lower, share)) if weight > 0]

    @staticmethod
    def grid(columns: int, rows: int) -> dict:
        """Returns the texture coordinates and the triangles of a grid of cells over a part, row by row from the top left."""
        uvs = [value for row in range(rows + 1) for column in range(columns + 1) for value in (column / columns, round(row / rows, 4))]
        triangles = []
        for row in range(rows):
            for column in range(columns):
                first = row * (columns + 1) + column
                below = first + columns + 1
                triangles += [first, first + 1, below + 1, first, below + 1, below]
        return {"uvs": uvs, "triangles": triangles}

    def points(self, name: str, grid: dict) -> list[tuple[float, float]]:
        """Returns the vertices of a grid as places on the painting of a part."""
        left, top, width, height = self.parts[name].frame()
        uvs = grid["uvs"]
        return [(left + width * uvs[index], top + height * uvs[index + 1]) for index in range(0, len(uvs), 2)]

    def limb(self, name: str, joints: dict[str, int], bones: tuple[str, str], length: float, bend: float) -> dict:
        """Returns the mesh of a limb that bends between its two bones."""
        part, grid = self.parts[name], self.grid(4, 20)
        weights = []
        for x, y in self.points(name, grid):
            along, across = part.units(y - joints["top"]), -part.units(x - joints["axis"])
            share = self.share(along - length, bend)
            weights.append(self.weights((bones[0], along, across), (bones[1], along - length, across), share))
        return {"type": "mesh", "frame": name, **grid, "weights": weights}

    def boot(self, side: str) -> dict:
        """Returns the mesh of a boot, whose shaft follows the shin and whose foot turns at the ankle."""
        part, grid = self.parts["boot"], self.grid(6, 18)
        weights = []
        for x, y in self.points("boot", grid):
            across, down = part.offset((x, y), self.ANKLE)
            down *= self.SHAFT if down < 0 else 1
            # The bend runs down from the instep to the heel, so the whole toe turns with the foot.
            share = self.share(down + self.INSTEP * across, self.BEND["ankle"])
            weights.append(self.weights((f"{side}Shin", self.shin + down, -across), (f"{side}Foot", across, down), share))
        return {"type": "mesh", "frame": "boot", **grid, "weights": weights}

    def cape(self) -> dict:
        """Returns the mesh of the cape, which hangs from the shoulders a little behind the body."""
        part, grid = self.parts["cape"], self.grid(self.CAPE_COLUMNS, self.CAPE_ROWS)
        vertices = []
        for point in self.points("cape", grid):
            across, down = part.offset(point, self.CAPE[0])
            vertices += [round(across * self.CAPE_WIDTH - down * self.CAPE_LEAN, 2), round(down, 2)]
        return {"type": "mesh", "frame": "cape", **grid, "vertices": vertices}
