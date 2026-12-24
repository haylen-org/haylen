"""Writes the toy town of the test of world cells into `content/stress/town/`, made for the project in the chunky toy style of the samples.

The files are four kinds of blocks of two meters, a row of cottages, a windmill, a market and a park, each a painted model with a plain model of a few triangles that stands in for it from afar, a flag, and the prefab of each kind, which holds its model and the flag that stays hidden until the person raises it. Run it from the repository with `uv run samples/tests/tools/stress/write-town.py`. The same run always writes the same files.
"""

import json
import math
from pathlib import Path
from typing import ClassVar

from haylen_art.gltf_scene import GltfScene
from haylen_art.mesh_shape import MeshShape


class TownFiles:
    """Builds the blocks of the town in tenths of a block, so a block spans ten units, and writes them scaled to two meters."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "stress" / "town"
    SCALE = 0.2
    # The colors of sRGB and the roughness of the materials, of which the plain blocks take the last two.
    MATERIALS: ClassVar[dict[str, tuple[str, float]]] = {
        "Grass": ("#7CC56B", 1.0),
        "Path": ("#E3CFA4", 0.95),
        "Walls": ("#F6E7C8", 0.85),
        "Roof": ("#E0533F", 0.7),
        "Slate": ("#4D7FC4", 0.7),
        "Wood": ("#8A5A3B", 0.8),
        "Glass": ("#9ED8FF", 0.2),
        "Stone": ("#A89C94", 0.9),
        "Leaves": ("#4FAE57", 0.9),
        "Blossom": ("#FF9EB5", 0.9),
        "Water": ("#4FA8E0", 0.15),
        "White": ("#FFFFFF", 0.8),
        "Gold": ("#FFC93C", 0.45),
        "Plain base": ("#A7A294", 0.95),
        "Plain block": ("#DDD5C4", 0.9),
    }
    # The cottages of the row: the place, the turn, the size of the walls and the material of the roof of each.
    COTTAGES = (
        ((-2.6, -2.2), 0.0, (3.2, 2.2, 2.8), "Roof"),
        ((2.3, -2.5), 0.25, (3.6, 2.6, 2.6), "Slate"),
        ((-1.9, 2.6), -0.2, (3.4, 2.0, 2.6), "Roof"),
    )
    COTTAGE_TREES = ((3.4, 2.9, 1.1), (1.6, 3.6, 0.8), (-4.0, 0.3, 0.8))
    MILL_TREES = ((-3.4, -3.2, 1.1), (3.5, -3.3, 0.9), (3.7, 3.4, 1.0), (-3.7, 2.2, 0.8))
    PARK_TREES = ((-3.4, -3.3, 1.2), (-0.4, -3.7, 1.0), (3.4, -3.0, 1.2), (3.7, 0.4, 0.9), (3.0, 3.5, 1.1), (-3.6, 3.5, 1.0), (-3.9, 0.1, 0.8))
    # The stalls of the market: the place, the turn and the material of the stripes of the awning of each.
    STALLS = (((-2.7, -2.7), 0.0, "Roof"), ((2.7, -2.7), 0.0, "Slate"), ((-2.7, 2.9), math.pi, "Gold"), ((2.7, 2.9), math.pi, "Roof"))

    @staticmethod
    def base(material: str) -> list:
        """Returns the slab with rounded edges that a block stands on, whose top lies at 0.3."""
        return [(material, MeshShape.place(MeshShape.rounded_box((10.0, 0.6, 10.0), 0.25, 3)))]

    @staticmethod
    def at(parts: list, place: tuple, yaw: float = 0.0) -> list:
        """Returns the parts turned around `y` and moved to a place of the block, on the top of its slab."""
        return [(material, MeshShape.place(mesh, (place[0], 0.3, place[1]), yaw=yaw)) for material, mesh in parts]

    @staticmethod
    def tree(size: float, crown: str = "Leaves") -> list:
        return [
            ("Wood", MeshShape.cylinder(0.18 * size, 0.9 * size, 8, 0.13 * size)),
            (crown, MeshShape.merge(MeshShape.place(MeshShape.sphere(0.85 * size, 8, 12), (0, 1.5 * size, 0)), MeshShape.place(MeshShape.sphere(0.6 * size, 8, 12), (0.1 * size, 2.3 * size, 0)))),
        ]

    @staticmethod
    def cottage(size: tuple, roof: str) -> list:
        width, height, depth = size
        panes = [MeshShape.place(MeshShape.box((0.6, 0.6, 0.12)), (x, height * 0.55, depth / 2)) for x in (-width * 0.3, width * 0.3)]
        return [
            ("Walls", MeshShape.place(MeshShape.rounded_box((width, height, depth), 0.12, 2), (0, height / 2, 0))),
            (roof, MeshShape.place(MeshShape.prism(width + 0.5, height * 0.65, depth + 0.6), (0, height - 0.08, 0))),
            ("Wood", MeshShape.place(MeshShape.rounded_box((0.7, 1.2, 0.2), 0.06, 2), (0, 0.6, depth / 2))),
            ("Glass", MeshShape.merge(*panes)),
            ("Stone", MeshShape.place(MeshShape.rounded_box((0.45, 1.3, 0.45), 0.06, 2), (width * 0.28, height + 0.75, -depth * 0.2))),
        ]

    @staticmethod
    def awning(stripes: list) -> dict:
        """Returns the stripes of an awning over the posts of a stall, lower at the front than at the back."""
        sideways = MeshShape.roll(MeshShape.place(MeshShape.merge(*stripes), yaw=math.pi / 2), -0.34)
        return MeshShape.place(sideways, (0, 2.2, 0), yaw=-math.pi / 2)

    @staticmethod
    def stall(stripe: str) -> list:
        """Returns a stall with a counter, crates of fruit, two posts and an awning of seven stripes that slopes to its front."""
        posts = [MeshShape.place(MeshShape.cylinder(0.08, 1.9, 8), (x, 0, 0.7)) for x in (-1.6, 1.6)]
        stripes = [MeshShape.place(MeshShape.box((0.5, 0.1, 2.0)), ((index - 3) * 0.5, 0, 0)) for index in range(7)]
        fruit = [MeshShape.place(MeshShape.sphere(0.2, 6, 8), ((index - 2) * 0.55, 1.05, 0.15)) for index in range(5)]
        return [
            (
                "Wood",
                MeshShape.merge(
                    MeshShape.place(MeshShape.rounded_box((3.2, 0.95, 1.1), 0.08, 2), (0, 0.475, 0)), *posts, *[MeshShape.place(MeshShape.cylinder(0.08, 2.4, 8), (x, 0, -0.7)) for x in (-1.6, 1.6)]
                ),
            ),
            (stripe, TownFiles.awning(stripes[::2])),
            ("White", TownFiles.awning(stripes[1::2])),
            ("Blossom", MeshShape.merge(*fruit)),
        ]

    @staticmethod
    def mill() -> list:
        """Returns the tower with its cap and its four sails, which face along `z`."""
        blade = MeshShape.merge(MeshShape.place(MeshShape.box((0.7, 2.7, 0.08)), (0.25, 1.75, 0)), MeshShape.place(MeshShape.box((0.12, 3.2, 0.14)), (0, 1.6, 0)))
        sails = MeshShape.merge(*[MeshShape.roll(blade, math.pi / 4 + quarter * math.pi / 2) for quarter in range(4)])
        return [
            ("Walls", MeshShape.cylinder(1.7, 4.8, 16, 1.15)),
            ("Roof", MeshShape.place(MeshShape.cone(1.55, 1.7, 16), (0, 4.75, 0))),
            ("Wood", MeshShape.merge(MeshShape.place(MeshShape.rounded_box((0.9, 1.5, 0.3), 0.08, 2), (0, 0.75, 1.6)), MeshShape.place(MeshShape.sphere(0.3, 8, 12), (0, 4.5, 1.55)))),
            ("White", MeshShape.place(sails, (0, 4.5, 1.6))),
        ]

    @staticmethod
    def cottages_block() -> list:
        parts = TownFiles.base("Grass")
        parts += TownFiles.at([("Path", MeshShape.place(MeshShape.box((9.0, 0.08, 1.3)), (0, 0.02, 0)))], (0.2, 0.3))
        for place, yaw, size, roof in TownFiles.COTTAGES:
            parts += TownFiles.at(TownFiles.cottage(size, roof), place, yaw)
        for x, z, size in TownFiles.COTTAGE_TREES:
            parts += TownFiles.at(TownFiles.tree(size), (x, z))
        return parts

    @staticmethod
    def mill_block() -> list:
        parts = TownFiles.base("Grass")
        parts += TownFiles.at([("Path", MeshShape.place(MeshShape.cylinder(2.6, 0.06, 24)))], (0, 0))
        parts += TownFiles.at(TownFiles.mill(), (0, 0), 0.5)
        for x, z, size in TownFiles.MILL_TREES:
            parts += TownFiles.at(TownFiles.tree(size), (x, z))
        return parts

    @staticmethod
    def market_block() -> list:
        parts = TownFiles.base("Path")
        for place, yaw, stripe in TownFiles.STALLS:
            parts += TownFiles.at(TownFiles.stall(stripe), place, yaw)
        fountain = [
            ("Stone", MeshShape.merge(MeshShape.cylinder(1.3, 0.5, 20), MeshShape.cylinder(0.25, 1.4, 10), MeshShape.place(MeshShape.cylinder(0.3, 0.25, 14, 0.7), (0, 1.3, 0)))),
            ("Water", MeshShape.merge(MeshShape.place(MeshShape.cylinder(1.1, 0.06, 20), (0, 0.5, 0)), MeshShape.place(MeshShape.cylinder(0.6, 0.05, 14), (0, 1.54, 0)))),
        ]
        return parts + TownFiles.at(fountain, (0, 0.1))

    @staticmethod
    def park_block() -> list:
        parts = TownFiles.base("Grass")
        parts += TownFiles.at([("Path", MeshShape.cylinder(2.5, 0.05, 28)), ("Water", MeshShape.place(MeshShape.cylinder(2.0, 0.05, 28), (0, 0.04, 0)))], (-0.3, 0.2))
        for index, (x, z, size) in enumerate(TownFiles.PARK_TREES):
            parts += TownFiles.at(TownFiles.tree(size, "Blossom" if index % 3 == 1 else "Leaves"), (x, z))
        return parts

    @staticmethod
    def plain_base() -> list:
        return [("Plain base", MeshShape.box((10.0, 0.6, 10.0)))]

    @staticmethod
    def plain_tree(x: float, z: float, size: float) -> list:
        return TownFiles.at([("Plain block", MeshShape.cone(0.85 * size, 2.8 * size, 6))], (x, z))

    @staticmethod
    def plain_blocks() -> dict:
        """Returns the plain stand-in of each kind of block, whose shapes keep the outline of the painted ones."""
        cottages = TownFiles.plain_base()
        for place, yaw, (width, height, depth), _ in TownFiles.COTTAGES:
            cottages += TownFiles.at(
                [
                    (
                        "Plain block",
                        MeshShape.merge(
                            MeshShape.place(MeshShape.box((width, height, depth)), (0, height / 2, 0)), MeshShape.place(MeshShape.prism(width + 0.5, height * 0.65, depth + 0.6), (0, height, 0))
                        ),
                    )
                ],
                place,
                yaw,
            )
        for x, z, size in TownFiles.COTTAGE_TREES:
            cottages += TownFiles.plain_tree(x, z, size)

        mill = TownFiles.plain_base()
        mill += TownFiles.at([("Plain block", MeshShape.merge(MeshShape.cylinder(1.7, 4.8, 8, 1.15), MeshShape.place(MeshShape.cone(1.55, 1.7, 8), (0, 4.8, 0))))], (0, 0), 0.5)
        for x, z, size in TownFiles.MILL_TREES:
            mill += TownFiles.plain_tree(x, z, size)

        market = TownFiles.plain_base()
        for place, yaw, _ in TownFiles.STALLS:
            market += TownFiles.at([("Plain block", MeshShape.place(MeshShape.box((3.5, 2.2, 1.9)), (0, 1.1, 0)))], place, yaw)
        market += TownFiles.at([("Plain block", MeshShape.cylinder(1.3, 0.6, 8))], (0, 0.1))

        park = TownFiles.plain_base()
        for x, z, size in TownFiles.PARK_TREES:
            park += TownFiles.plain_tree(x, z, size)
        return {"cottages": cottages, "mill": mill, "market": market, "park": park}

    @staticmethod
    def flag() -> list:
        """Returns the flag that the person raises, tall enough to show over every roof."""
        return [
            ("Wood", MeshShape.cylinder(0.16, 9.0, 10)),
            ("Gold", MeshShape.place(MeshShape.sphere(0.4, 8, 12), (0, 9.2, 0))),
            ("Roof", MeshShape.place(MeshShape.box((3.6, 2.2, 0.14)), (1.9, 7.6, 0))),
        ]

    @staticmethod
    def model(name: str, parts: list) -> bytes:
        """Returns the GLB file of a model of one mesh, whose parts of one material join into one primitive."""
        builder = GltfScene()
        builder.document["asset"]["copyright"] = "Made for the tests of Haylen."
        joined: dict[str, list] = {}
        for material, mesh in parts:
            joined.setdefault(material, []).append(mesh)
        scale = (TownFiles.SCALE,) * 3
        primitives = [(MeshShape.place(MeshShape.merge(*meshes), scale=scale), builder.material(material, *TownFiles.MATERIALS[material])) for material, meshes in joined.items()]
        builder.scene(name, [builder.node(name, mesh=builder.add_mesh(name, primitives))])
        return builder.glb()

    @staticmethod
    def prefab(kind: str) -> bytes:
        """Returns the prefab of a kind of block: its painted model and the hidden flag at a corner of the slab."""
        corner = 4.1 * TownFiles.SCALE
        children = [
            {"prefab": f"stress/town/{kind}.glb", "name": "model"},
            {"prefab": "stress/town/flag.glb", "name": "flag", "position": [-round(corner, 4), 0, round(corner, 4)], "visible": False},
        ]
        return (json.dumps({"dimension": 3, "name": kind, "children": children}, indent=4) + "\n").encode()

    @staticmethod
    def main() -> None:
        painted = {"cottages": TownFiles.cottages_block(), "mill": TownFiles.mill_block(), "market": TownFiles.market_block(), "park": TownFiles.park_block()}
        files = {"flag.glb": TownFiles.model("Flag", TownFiles.flag())}
        for kind, parts in painted.items():
            files[f"{kind}.glb"] = TownFiles.model(kind.capitalize(), parts)
            files[f"{kind}.prefab"] = TownFiles.prefab(kind)
        for kind, parts in TownFiles.plain_blocks().items():
            files[f"{kind}-far.glb"] = TownFiles.model(f"{kind.capitalize()} from afar", parts)

        TownFiles.CONTENT.mkdir(parents=True, exist_ok=True)
        for name, data in files.items():
            (TownFiles.CONTENT / name).write_bytes(data)
        print(f"Wrote the toy town in `{TownFiles.CONTENT}`.")


if __name__ == "__main__":
    TownFiles.main()
