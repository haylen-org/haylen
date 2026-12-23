import math
from itertools import pairwise

from haylen_art.color_mesh import ColorMesh
from haylen_art.gltf_builder import GltfBuilder


class RigModel(ColorMesh):
    """Builds a skinned character of a sample: the painted surfaces of `ColorMesh` bent by a skeleton, and the clips that move its bones, baked at 30 keys a second."""

    RATE = 30
    X = (1.0, 0.0, 0.0)
    Y = (0.0, 1.0, 0.0)
    Z = (0.0, 0.0, 1.0)

    def __init__(self, bones: tuple) -> None:
        """Takes the bones, each its name, the name of its parent and its place in the model at rest, parents first."""
        super().__init__()
        self.bones = bones
        self.index = {name: place for place, (name, _, _) in enumerate(bones)}

    def rest(self, name: str) -> tuple:
        return self.bones[self.index[name]][2]

    def offset(self, name: str) -> tuple:
        """Returns the place of a bone from its parent."""
        _, parent, place = self.bones[self.index[name]]
        return ColorMesh.subtract(place, self.rest(parent)) if parent else place

    def influences(self, bones: list) -> tuple:
        kept = [(self.index[name], weight) for name, weight in bones if weight > 0.0]
        total = sum(weight for _, weight in kept)
        kept = [(joint, weight / total) for joint, weight in kept]
        kept.extend([(0, 0.0)] * (4 - len(kept)))
        return tuple(joint for joint, _ in kept), tuple(weight for _, weight in kept)

    @staticmethod
    def only(name: str):
        """Returns the binding of a part that follows one bone."""
        return lambda position: [(name, 1.0)]

    @staticmethod
    def multiply(a: tuple, b: tuple) -> tuple:
        """Returns the rotation that turns by `b` first and then by `a`."""
        ax, ay, az, aw = a
        bx, by, bz, bw = b
        return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)

    @staticmethod
    def turn(*parts: tuple) -> tuple:
        """Returns the rotation of turns, each a pair of an axis and an angle, the last one applied first."""
        rotation = (0.0, 0.0, 0.0, 1.0)
        for axis, angle in parts:
            sine = math.sin(angle / 2)
            rotation = RigModel.multiply(rotation, (axis[0] * sine, axis[1] * sine, axis[2] * sine, math.cos(angle / 2)))
        return rotation

    @staticmethod
    def keys(track: tuple, share: float) -> float:
        """Returns the value of a track of pairs of a share of the clip and a value, eased between them."""
        for (start, first), (end, second) in pairwise(track):
            if share <= end:
                return first + (second - first) * ColorMesh.smooth(start, end, share)
        return track[-1][1]

    def add_clip(self, builder: GltfBuilder, nodes: dict, name: str, length: float, loops: bool, pose) -> None:
        """Adds a clip with a rotation track of every bone and a position track of the first, from the function `pose(share)`, which returns the rotations by the names of the bones and how far the first bone moves. A clip that loops ends on its first key."""
        count = round(length * RigModel.RATE)
        poses = [pose(key / count) for key in range(count + 1)]
        if loops:
            poses[-1] = poses[0]
        timeline = builder.accessor([length * key / count for key in range(count + 1)], "float", "SCALAR")
        samplers, channels = [], []
        for bone, _, _ in self.bones:
            rotations = [turns.get(bone, (0.0, 0.0, 0.0, 1.0)) for turns, _ in poses]
            samplers.append({"input": timeline, "output": builder.accessor(rotations, "float", "VEC4", bounds=False)})
            channels.append({"sampler": len(samplers) - 1, "target": {"node": nodes[bone], "path": "rotation"}})
        root = self.bones[0][0]
        moves = [tuple(place + move for place, move in zip(self.rest(root), moved, strict=True)) for _, moved in poses]
        samplers.append({"input": timeline, "output": builder.accessor(moves, "float", "VEC3", bounds=False)})
        channels.append({"sampler": len(samplers) - 1, "target": {"node": nodes[root], "path": "translation"}})
        builder.add("animations", {"name": name, "samplers": samplers, "channels": channels})

    def rigged_glb(self, name: str, clips: list) -> bytes:
        """Returns the file of the character: a root that holds the mesh and the bones, the skin and the clips."""
        builder = GltfBuilder()
        mesh = builder.add("meshes", {"name": name, "primitives": self.primitives(builder)})
        root = builder.add("nodes", {"name": name, "children": []})
        body = builder.add("nodes", {"name": "Body Mesh", "mesh": mesh, "skin": 0})
        nodes = {}
        for bone, parent, _ in self.bones:
            nodes[bone] = builder.add("nodes", {"name": bone, "translation": list(self.offset(bone))})
            owner = builder.document["nodes"][nodes[parent] if parent else root]
            owner.setdefault("children", []).append(nodes[bone])
        builder.document["nodes"][root]["children"].insert(0, body)

        inverse = [(1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, -place[0], -place[1], -place[2], 1.0) for _, _, place in self.bones]
        matrices = builder.accessor(inverse, "float", "MAT4", bounds=False)
        builder.add("skins", {"name": "Rig", "inverseBindMatrices": matrices, "skeleton": root, "joints": [nodes[bone] for bone, _, _ in self.bones]})
        builder.add("scenes", {"nodes": [root]})
        builder.document["scene"] = 0
        for clip in clips:
            self.add_clip(builder, nodes, *clip)
        return builder.glb()
