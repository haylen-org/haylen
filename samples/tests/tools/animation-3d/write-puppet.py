"""Writes `puppet.glb`, the wooden puppet of the tests of 3D animation, into `content/animation-3d/`: one model for each of its 16 bones, in the space of the bone, whose limbs hang down along `y` to the next joint.

Each part names its color of the palette of `categories/animation-3d/parts.lua` as its material, such as `coral` or `wood`, and the tests give it the material. Run it from the repository with `uv run samples/tests/tools/animation-3d/write-puppet.py`. The same run always writes the same file.
"""

from pathlib import Path

from haylen_art.gltf_scene import GltfScene
from haylen_art.mesh_shape import MeshShape
from haylen_art.toy_parts import ToyParts


class PuppetModels:
    """Builds the parts of the puppet and writes them."""

    PATH = Path(__file__).resolve().parents[2] / "content" / "animation-3d" / "puppet.glb"
    COLORS = ("coral", "wood", "cream", "ink", "pink", "sun")

    @staticmethod
    def ball(place: tuple, radius: float, scale: tuple = (1, 1, 1)) -> dict:
        return MeshShape.place(MeshShape.sphere(radius, 12, 18), place, scale)

    @staticmethod
    def limb(length: float, thick: float, thin: float) -> dict:
        """Returns a turned limb that hangs from its joint: a ball, a neck, a belly that narrows and a ring above the next joint."""
        profile = [
            (0.0, -length),
            (thin * 0.7, -length + 0.02),
            (thin * 1.12, -length + 0.045),
            (thin * 1.12, -length + 0.065),
            (thin * 0.82, -length + 0.08),
            (thick, -length * 0.42),
            (thick * 0.95, -length * 0.25),
            (thick * 0.6, -thick * 0.8),
            (0.0, -thick * 0.6),
        ]
        return MeshShape.merge(ToyParts.lathe(profile, 18), PuppetModels.ball((0, 0, 0), thick * 0.98))

    @staticmethod
    def hips() -> list:
        pelvis = ToyParts.lathe([(0.0, -0.1), (0.09, -0.1), (0.155, -0.05), (0.165, 0.0), (0.14, 0.06), (0.0, 0.075)], 24)
        belt = ToyParts.lathe([(0.1, 0.02), (0.172, 0.025), (0.172, 0.055), (0.1, 0.06)], 24)
        flat = (1.0, 1.0, 0.74)
        return [("coral", MeshShape.place(pelvis, scale=flat)), ("ink", MeshShape.place(belt, scale=flat)), ("sun", ToyParts.block((0.055, 0.045, 0.02), (0, 0.04, 0.13), 0.008))]

    @staticmethod
    def spine() -> list:
        return [("wood", MeshShape.merge(PuppetModels.ball((0, 0.04, 0), 0.105, (1, 0.72, 0.82)), PuppetModels.ball((0, 0.13, 0), 0.09, (1, 0.7, 0.82))))]

    @staticmethod
    def chest() -> list:
        shirt = ToyParts.lathe([(0.0, -0.06), (0.11, -0.06), (0.15, -0.02), (0.19, 0.08), (0.185, 0.16), (0.13, 0.225), (0.06, 0.245), (0.0, 0.245)], 28)
        collar = ToyParts.lathe([(0.03, 0.225), (0.085, 0.225), (0.085, 0.25), (0.05, 0.265), (0.03, 0.265)], 20)
        sleeves = [PuppetModels.ball((side * 0.19, 0.125, 0), 0.075, (0.9, 1, 1)) for side in (-1, 1)]
        buttons = [PuppetModels.ball((0, height, depth), 0.016, (1, 1, 0.5)) for height, depth in ((0.02, 0.121), (0.085, 0.136), (0.15, 0.134))]
        neck = ToyParts.rod((0, 0.22, 0), (0, 0.31, 0), 0.042, 14)
        return [("coral", MeshShape.merge(MeshShape.place(shirt, scale=(1.0, 1.0, 0.7)), *sleeves)), ("cream", collar), ("sun", MeshShape.merge(*buttons)), ("wood", neck)]

    @staticmethod
    def head() -> list:
        face = PuppetModels.ball((0, 0.14, 0), 0.155, (1, 1.06, 0.97))
        nose = PuppetModels.ball((0, 0.125, 0.158), 0.024)
        ears = [PuppetModels.ball((side * 0.153, 0.125, 0), 0.03, (0.6, 1, 1)) for side in (-1, 1)]
        eyes = [PuppetModels.ball((side * 0.055, 0.165, 0.136), 0.02, (0.85, 1.3, 0.6)) for side in (-1, 1)]
        cheeks = [PuppetModels.ball((side * 0.087, 0.105, 0.122), 0.022, (1.2, 0.9, 0.45)) for side in (-1, 1)]
        crown = ToyParts.lathe([(0.0, 0.215), (0.15, 0.2), (0.162, 0.215), (0.15, 0.235), (0.115, 0.25), (0.1, 0.33), (0.06, 0.355), (0.0, 0.36)], 24)
        band = ToyParts.lathe([(0.09, 0.248), (0.119, 0.25), (0.115, 0.275), (0.09, 0.276)], 24)
        return [("cream", MeshShape.merge(face, *ears)), ("ink", MeshShape.merge(*eyes)), ("pink", MeshShape.merge(nose, *cheeks)), ("coral", crown), ("sun", band)]

    @staticmethod
    def hand(side: int) -> list:
        cuff = ToyParts.lathe([(0.0, -0.008), (0.05, -0.008), (0.054, 0.015), (0.045, 0.032), (0.0, 0.032)], 16)
        palm = PuppetModels.ball((0, -0.055, 0.004), 0.052, (0.72, 1.15, 0.95))
        return [("coral", cuff), ("cream", MeshShape.merge(palm, PuppetModels.ball((-side * 0.012, -0.035, 0.046), 0.021, (0.8, 1.3, 0.9))))]

    @staticmethod
    def foot() -> list:
        shoe = MeshShape.merge(PuppetModels.ball((0, -0.03, 0.075), 0.068, (0.95, 0.72, 1.25)), PuppetModels.ball((0, -0.012, -0.005), 0.062, (0.95, 0.95, 1.0)))
        sole = ToyParts.block((0.12, 0.022, 0.235), (0, -0.069, 0.045), 0.01)
        cuff = ToyParts.lathe([(0.0, 0.026), (0.056, 0.026), (0.058, 0.045), (0.0, 0.05)], 16)
        return [("ink", shoe), ("wood", sole), ("cream", cuff)]

    @staticmethod
    def models() -> dict:
        models = {"Hips": PuppetModels.hips(), "Spine": PuppetModels.spine(), "Chest": PuppetModels.chest(), "Head": PuppetModels.head()}
        for name, side in (("L", 1), ("R", -1)):
            models[f"UpperArm{name}"] = [("wood", PuppetModels.limb(0.3, 0.05, 0.038))]
            models[f"Forearm{name}"] = [("wood", PuppetModels.limb(0.26, 0.045, 0.032))]
            models[f"Hand{name}"] = PuppetModels.hand(side)
            models[f"Thigh{name}"] = [("wood", PuppetModels.limb(0.42, 0.068, 0.046))]
            models[f"Shin{name}"] = [("wood", PuppetModels.limb(0.4, 0.058, 0.038))]
            models[f"Foot{name}"] = PuppetModels.foot()
        return models

    @staticmethod
    def main() -> None:
        builder = GltfScene()
        builder.document["asset"]["copyright"] = "Made for the tests of Haylen."
        colors = {"coral": "#F57A61", "wood": "#8C5438", "cream": "#FCE8C2", "ink": "#211C29", "pink": "#FA9EA3", "sun": "#FFC74D"}
        materials = {name: builder.material(name, colors[name], 0.62) for name in PuppetModels.COLORS}
        roots = []
        for name, parts in PuppetModels.models().items():
            mesh = builder.add_mesh(name, [(shape, materials[color]) for color, shape in parts])
            roots.append(builder.node(name, mesh=mesh))
        builder.scene("Puppet", roots)
        PuppetModels.PATH.write_bytes(builder.glb())
        print(f"Wrote `{PuppetModels.PATH.name}` with {len(roots)} parts in {PuppetModels.PATH.stat().st_size} bytes.")


if __name__ == "__main__":
    PuppetModels.main()
