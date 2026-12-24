"""Writes `buddy.glb`, the skinned character of the 3D animation tests, into `content/animation-3d/`.

The character is made for the project in the chunky style of the samples: a round mint body with a cream belly, a round head with dark eyes and pink cheeks, coral sleeves with a cream stripe along the top of each arm, cream mittens and brown boots. One mesh with vertex colors bends with a skin of thirteen bones, each vertex following one or two of them, and the forearms blend from the elbow to the wrist, so a twist of the hand shows how matrices pinch a twisted arm while dual quaternions keep its volume. The file holds the clips `idle`, `walk` and `wave`, baked at 30 keys a second with a key on every bone in every clip. Run it from the repository with `uv run samples/tests/tools/animation-3d/write-buddy.py`. The same run always writes the same file.
"""

import math
from pathlib import Path

from haylen_art.gltf_builder import GltfBuilder
from haylen_art.srgb import Srgb
from haylen_art.vector_math import VectorMath


class BuddyModel:
    """Builds the mesh, the skin and the clips of the character and writes them as a GLB file."""

    OUTPUT = Path(__file__).resolve().parents[2] / "content" / "animation-3d" / "buddy.glb"

    # Each bone with its parent and its place relative to the parent at rest, in meters, parents first.
    BONES = (
        ("Hips", None, (0.0, 0.62, 0.0)),
        ("Spine", "Hips", (0.0, 0.22, 0.0)),
        ("Head", "Spine", (0.0, 0.30, 0.0)),
        ("UpperArmL", "Spine", (0.20, 0.12, 0.0)),
        ("ForearmL", "UpperArmL", (0.30, 0.0, 0.0)),
        ("HandL", "ForearmL", (0.24, 0.0, 0.0)),
        ("UpperArmR", "Spine", (-0.20, 0.12, 0.0)),
        ("ForearmR", "UpperArmR", (-0.30, 0.0, 0.0)),
        ("HandR", "ForearmR", (-0.24, 0.0, 0.0)),
        ("LegL", "Hips", (0.14, -0.04, 0.0)),
        ("FootL", "LegL", (0.0, -0.44, 0.0)),
        ("LegR", "Hips", (-0.14, -0.04, 0.0)),
        ("FootR", "LegR", (0.0, -0.44, 0.0)),
    )

    # The colors of the parts in sRGB.
    MINT = (0.36, 0.74, 0.66)
    CREAM = (0.99, 0.91, 0.76)
    CORAL = (0.96, 0.48, 0.38)
    PINK = (0.98, 0.62, 0.64)
    INK = (0.13, 0.11, 0.16)
    BOOT = (0.55, 0.33, 0.22)

    # The clips with their lengths in seconds, and the keys of each second.
    CLIPS = (("idle", 2.0), ("walk", 1.0), ("wave", 1.6))
    RATE = 30

    def __init__(self) -> None:
        self.positions = []
        self.normals = []
        self.colors = []
        self.joints = []
        self.weights = []
        self.indices = []
        self.index = {name: place for place, (name, _, _) in enumerate(BuddyModel.BONES)}

    @staticmethod
    def smooth(edge0: float, edge1: float, value: float) -> float:
        t = min(max((value - edge0) / (edge1 - edge0), 0.0), 1.0)
        return t * t * (3.0 - 2.0 * t)

    def rest(self, name: str) -> tuple:
        """Returns the place of a bone in the space of the model at rest."""
        x, y, z = 0.0, 0.0, 0.0
        while name is not None:
            _, parent, offset = BuddyModel.BONES[self.index[name]]
            x, y, z = x + offset[0], y + offset[1], z + offset[2]
            name = parent
        return (x, y, z)

    def influences(self, pairs: list) -> tuple:
        """Returns the four joints and weights of a vertex from its pairs of bone names and weights, which add up to one."""
        kept = [(self.index[name], weight) for name, weight in pairs if weight > 0.0]
        total = sum(weight for _, weight in kept)
        kept = [(joint, weight / total) for joint, weight in kept]
        while len(kept) < 4:
            kept.append((0, 0.0))
        return tuple(joint for joint, _ in kept), tuple(weight for _, weight in kept)

    def surface(self, rings: int, segments: int, point, paint, bind) -> None:
        """Adds a grid of vertices that `point(u, v)` places with their normals, `paint` colors and `bind` gives their bones, with triangles turned so they face along their normals."""
        first = len(self.positions)
        for ring in range(rings + 1):
            for segment in range(segments + 1):
                position, normal = point(ring / rings, segment / segments)
                joints, weights = self.influences(bind(position))
                self.positions.append(position)
                self.normals.append(VectorMath.normalize(normal))
                self.colors.append(Srgb.linear_color(paint(position, normal)))
                self.joints.append(joints)
                self.weights.append(weights)
        for ring in range(rings):
            for segment in range(segments):
                a = first + ring * (segments + 1) + segment
                b = a + segments + 1
                for triangle in ((a, b, b + 1), (a, b + 1, a + 1)):
                    self.add_triangle(triangle)

    def add_triangle(self, triangle: tuple) -> None:
        """Adds a triangle whose corners run counter-clockwise seen from the side its normals face, and drops one whose corners meet."""
        p0, p1, p2 = (self.positions[corner] for corner in triangle)
        edge1 = tuple(p1[axis] - p0[axis] for axis in range(3))
        edge2 = tuple(p2[axis] - p0[axis] for axis in range(3))
        cross = (edge1[1] * edge2[2] - edge1[2] * edge2[1], edge1[2] * edge2[0] - edge1[0] * edge2[2], edge1[0] * edge2[1] - edge1[1] * edge2[0])
        if sum(component * component for component in cross) < 1e-14:
            return
        facing = sum(sum(self.normals[corner][axis] for corner in triangle) * cross[axis] for axis in range(3))
        self.indices.extend(triangle if facing > 0 else (triangle[0], triangle[2], triangle[1]))

    def drop_unused(self) -> None:
        """Drops the vertices that no triangle uses, such as the last center of a disc, and keeps the others in their order, so the vertices of the file are the ones that a loaded model keeps."""
        used = sorted(set(self.indices))
        place = {vertex: index for index, vertex in enumerate(used)}
        self.indices = [place[vertex] for vertex in self.indices]
        for name in ("positions", "normals", "colors", "joints", "weights"):
            values = getattr(self, name)
            setattr(self, name, [values[vertex] for vertex in used])

    @staticmethod
    def ellipsoid_point(center: tuple, radii: tuple, u: float, v: float) -> tuple:
        """Returns the place and the normal of a point of an ellipsoid, from its top at `u` of zero around by `v`."""
        polar, azimuth = math.pi * u, 2.0 * math.pi * v
        unit = (math.sin(polar) * math.sin(azimuth), math.cos(polar), math.sin(polar) * math.cos(azimuth))
        position = tuple(center[axis] + unit[axis] * radii[axis] for axis in range(3))
        return position, tuple(unit[axis] / radii[axis] for axis in range(3))

    @staticmethod
    def tube_point(start: tuple, axis: int, length: float, radius: float, u: float, v: float) -> tuple:
        """Returns the place and the normal of a point of a tube from `start` along an axis, at the share `u` of its length and around by `v`."""
        across = [index for index in range(3) if index != axis]
        angle = 2.0 * math.pi * v
        normal = [0.0, 0.0, 0.0]
        normal[across[0]], normal[across[1]] = math.cos(angle), math.sin(angle)
        position = list(start)
        position[axis] += length * u
        position[across[0]] += normal[across[0]] * radius
        position[across[1]] += normal[across[1]] * radius
        return tuple(position), tuple(normal)

    @staticmethod
    def disc_point(start: tuple, axis: int, facing: float, radius: float, u: float, v: float) -> tuple:
        """Returns the place and the normal of a point of a disc around `start` across an axis, at the share `u` of its radius and around by `v`, where the rim of a tube lies."""
        rim, _ = BuddyModel.tube_point(start, axis, 0.0, radius, 0.0, v)
        normal = tuple(facing if index == axis else 0.0 for index in range(3))
        return (rim if u == 1.0 else tuple(start[index] + (rim[index] - start[index]) * u for index in range(3))), normal

    def ellipsoid(self, center: tuple, radii: tuple, rings: int, segments: int, paint, bind) -> None:
        self.surface(rings, segments, lambda u, v: BuddyModel.ellipsoid_point(center, radii, u, v), paint, bind)

    def tube(self, start: tuple, axis: int, length: float, radius: float, rings: int, segments: int, paint, bind) -> None:
        """Adds a closed tube of the radius from `start` along an axis by the length, negative to run backward, whose ends hide inside the parts it joins, so the character stays a solid that a clip plane may cut."""
        self.surface(rings, segments, lambda u, v: BuddyModel.tube_point(start, axis, length, radius, u, v), paint, bind)
        end = tuple(start[index] + (length if index == axis else 0.0) for index in range(3))
        for center, facing in ((start, -math.copysign(1.0, length)), (end, math.copysign(1.0, length))):
            self.surface(1, segments, lambda u, v, center=center, facing=facing: BuddyModel.disc_point(center, axis, facing, radius, u, v), paint, bind)

    @staticmethod
    def body_color(position: tuple, normal: tuple) -> tuple:
        """The body is mint with a cream belly in front."""
        facing = VectorMath.normalize(normal)
        return BuddyModel.CREAM if facing[2] > 0.55 and 0.42 < position[1] < 0.98 else BuddyModel.MINT

    @staticmethod
    def body_bones(position: tuple) -> list:
        """The lower body follows the hips and the upper body the spine, blending over the waist."""
        spine = BuddyModel.smooth(0.64, 0.9, position[1])
        return [("Hips", 1.0 - spine), ("Spine", spine)]

    @staticmethod
    def head_color(normal: tuple) -> tuple:
        """The head is mint with a pink cheek under each eye."""
        facing = VectorMath.normalize(normal)
        near = max(facing[0] * side * 0.62 - facing[1] * 0.22 + facing[2] * 0.75 for side in (1.0, -1.0)) / math.sqrt(0.62**2 + 0.22**2 + 0.75**2)
        return BuddyModel.PINK if near > 0.965 else BuddyModel.MINT

    def arm_bones(self, suffix: str, position: tuple) -> list:
        """The upper arm, an elbow that blends over a short stretch and a forearm that blends from the elbow to the wrist."""
        upper, forearm, hand = "UpperArm" + suffix, "Forearm" + suffix, "Hand" + suffix
        elbow, wrist = abs(self.rest(forearm)[0]), abs(self.rest(hand)[0])
        reach = abs(position[0])
        bent = BuddyModel.smooth(elbow - 0.07, elbow + 0.05, reach)
        twisted = min(max((reach - (elbow + 0.05)) / (wrist - elbow - 0.05), 0.0), 1.0)
        return [(upper, 1.0 - bent), (forearm, bent * (1.0 - twisted)), (hand, bent * twisted)]

    def leg_bones(self, suffix: str, position: tuple) -> list:
        """The leg follows its hip and blends into the foot above the ankle."""
        ankle = self.rest("Foot" + suffix)
        lower = BuddyModel.smooth(ankle[1] + 0.06, ankle[1] + 0.16, position[1])
        return [("Leg" + suffix, lower), ("Foot" + suffix, 1.0 - lower)]

    def build_body(self) -> None:
        self.ellipsoid((0.0, 0.76, 0.0), (0.3, 0.42, 0.27), 24, 32, BuddyModel.body_color, BuddyModel.body_bones)

    def build_head(self) -> None:
        self.ellipsoid((0.0, 1.38, 0.0), (0.3, 0.29, 0.29), 20, 32, lambda position, normal: BuddyModel.head_color(normal), lambda position: [("Head", 1.0)])
        for side in (1.0, -1.0):
            self.ellipsoid((side * 0.11, 1.43, 0.24), (0.055, 0.065, 0.05), 8, 12, lambda position, normal: BuddyModel.INK, lambda position: [("Head", 1.0)])

    def build_arm(self, side: float, suffix: str) -> None:
        """Adds the arm of one side, along `x` on the left and `-x` on the right, coral with a cream stripe along its top, and its mitten."""
        height, wrist = self.rest("UpperArm" + suffix)[1], abs(self.rest("Hand" + suffix)[0])
        self.tube(
            (side * 0.14, height, 0.0),
            0,
            side * (wrist - 0.12),
            0.085,
            48,
            20,
            lambda position, normal: BuddyModel.CREAM if normal[1] > 0.88 else BuddyModel.CORAL,
            lambda position: self.arm_bones(suffix, position),
        )
        self.ellipsoid((side * (wrist + 0.06), height, 0.0), (0.11, 0.105, 0.11), 12, 20, lambda position, normal: BuddyModel.CREAM, lambda position: [("Hand" + suffix, 1.0)])

    def build_leg(self, side: float, suffix: str) -> None:
        hip, ankle = self.rest("Leg" + suffix), self.rest("Foot" + suffix)
        self.tube((hip[0], hip[1], 0.0), 1, ankle[1] - hip[1] - 0.02, 0.09, 16, 20, lambda position, normal: BuddyModel.MINT, lambda position: self.leg_bones(suffix, position))
        self.ellipsoid((side * 0.14, 0.09, 0.05), (0.11, 0.09, 0.16), 12, 20, lambda position, normal: BuddyModel.BOOT, lambda position: [("Foot" + suffix, 1.0)])

    @staticmethod
    def axis_angle(axis: tuple, angle: float) -> tuple:
        half = angle * 0.5
        unit = VectorMath.normalize(axis)
        return (unit[0] * math.sin(half), unit[1] * math.sin(half), unit[2] * math.sin(half), math.cos(half))

    @staticmethod
    def multiply(a: tuple, b: tuple) -> tuple:
        """Returns the rotation that turns by `b` first and then by `a`."""
        ax, ay, az, aw = a
        bx, by, bz, bw = b
        return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)

    @staticmethod
    def turns(*parts: tuple) -> tuple:
        """Returns the rotation of turns about the axes `x`, `y` and `z`, each a pair of an axis and an angle, the first applied last."""
        rotation = (0.0, 0.0, 0.0, 1.0)
        for axis, angle in parts:
            rotation = BuddyModel.multiply(rotation, BuddyModel.axis_angle(axis, angle))
        return rotation

    @staticmethod
    def pose(clip: str, time: float, length: float) -> tuple:
        """Returns the rotation of every bone that moves and the place of the hips at a time of a clip."""
        x, y, z = (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)
        phase = 2.0 * math.pi * time / length
        if clip == "idle":
            breath = math.sin(phase)
            turns = {
                "Spine": BuddyModel.turns((x, 0.04 * breath)),
                "Head": BuddyModel.turns((z, 0.1 * breath), (x, 0.05 * math.sin(2.0 * phase))),
                "UpperArmL": BuddyModel.turns((z, -1.05 + 0.05 * breath)),
                "UpperArmR": BuddyModel.turns((z, 1.05 - 0.05 * breath)),
                "ForearmL": BuddyModel.turns((y, -0.2)),
                "ForearmR": BuddyModel.turns((y, 0.2)),
            }
            return turns, (0.0, 0.62 + 0.008 * math.sin(2.0 * phase), 0.0)
        if clip == "walk":
            stride = math.sin(phase)
            turns = {
                "Spine": BuddyModel.turns((y, 0.12 * stride)),
                "Head": BuddyModel.turns((z, 0.06 * stride)),
                "UpperArmL": BuddyModel.turns((z, -0.95), (y, 0.5 * stride)),
                "UpperArmR": BuddyModel.turns((z, 0.95), (y, 0.5 * stride)),
                "ForearmL": BuddyModel.turns((y, -0.35)),
                "ForearmR": BuddyModel.turns((y, 0.35)),
                "LegL": BuddyModel.turns((x, -0.55 * stride)),
                "LegR": BuddyModel.turns((x, 0.55 * stride)),
                "FootL": BuddyModel.turns((x, 0.25 * math.sin(phase + 0.9))),
                "FootR": BuddyModel.turns((x, -0.25 * math.sin(phase + 0.9))),
            }
            return turns, (0.0, 0.62 + 0.025 * abs(math.cos(phase)), 0.0)
        wave = math.sin(2.0 * phase)
        turns = {
            "Spine": BuddyModel.turns((z, 0.05 * math.sin(phase))),
            "Head": BuddyModel.turns((z, -0.14), (x, -0.06)),
            "UpperArmL": BuddyModel.turns((z, -1.05)),
            "UpperArmR": BuddyModel.turns((z, -1.15), (y, -0.25)),
            "ForearmL": BuddyModel.turns((y, -0.2)),
            "ForearmR": BuddyModel.turns((z, -0.35 + 0.45 * wave)),
            "HandR": BuddyModel.turns((z, 0.3 * math.sin(2.0 * phase + 0.6))),
        }
        return turns, (0.0, 0.62, 0.0)

    def add_clip(self, builder: GltfBuilder, nodes: dict, clip: str, length: float) -> None:
        """Adds a clip with a rotation track of every bone and a position track of the hips, baked at the rate, whose last key repeats the first so a loop wraps without a jump."""
        count = round(length * BuddyModel.RATE)
        times = [length * key / count for key in range(count + 1)]
        poses = [BuddyModel.pose(clip, time, length) for time in times[:-1]]
        poses.append(poses[0])
        timeline = builder.accessor(times, "float", "SCALAR")
        samplers, channels = [], []
        for name, _, _ in BuddyModel.BONES:
            rotations = [turns.get(name, (0.0, 0.0, 0.0, 1.0)) for turns, _ in poses]
            samplers.append({"input": timeline, "output": builder.accessor(rotations, "float", "VEC4", bounds=False)})
            channels.append({"sampler": len(samplers) - 1, "target": {"node": nodes[name], "path": "rotation"}})
        samplers.append({"input": timeline, "output": builder.accessor([hips for _, hips in poses], "float", "VEC3", bounds=False)})
        channels.append({"sampler": len(samplers) - 1, "target": {"node": nodes["Hips"], "path": "translation"}})
        builder.add("animations", {"name": clip, "samplers": samplers, "channels": channels})

    def glb(self) -> bytes:
        self.build_body()
        self.build_head()
        self.build_arm(1.0, "L")
        self.build_arm(-1.0, "R")
        self.build_leg(1.0, "L")
        self.build_leg(-1.0, "R")
        self.drop_unused()

        builder = GltfBuilder()
        primitive = {
            "attributes": {
                "POSITION": builder.accessor(self.positions, "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER),
                "NORMAL": builder.accessor(self.normals, "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
                "COLOR_0": builder.accessor(self.colors, "float", "VEC4", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
                "JOINTS_0": builder.accessor(self.joints, "unsignedByte", "VEC4", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
                "WEIGHTS_0": builder.accessor(self.weights, "float", "VEC4", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
            },
            "indices": builder.accessor(self.indices, "unsignedShort", "SCALAR", target=GltfBuilder.ELEMENT_ARRAY_BUFFER),
        }
        mesh = builder.add("meshes", {"name": "Buddy", "primitives": [primitive]})

        # The root holds the mesh and the hips, and every bone follows its parent in the list of nodes.
        root = builder.add("nodes", {"name": "Buddy", "children": []})
        body = builder.add("nodes", {"name": "Body", "mesh": mesh, "skin": 0})
        nodes = {}
        for name, parent, offset in BuddyModel.BONES:
            nodes[name] = builder.add("nodes", {"name": name, "translation": list(offset)})
            owner = builder.document["nodes"][nodes[parent]] if parent else builder.document["nodes"][root]
            owner.setdefault("children", []).append(nodes[name])
        builder.document["nodes"][root]["children"].insert(0, body)

        inverse = []
        for name, _, _ in BuddyModel.BONES:
            x, y, z = self.rest(name)
            inverse.append((1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, -x, -y, -z, 1.0))
        matrices = builder.accessor(inverse, "float", "MAT4", bounds=False)
        builder.add("skins", {"name": "Rig", "inverseBindMatrices": matrices, "skeleton": root, "joints": [nodes[name] for name, _, _ in BuddyModel.BONES]})
        builder.add("scenes", {"nodes": [root]})
        builder.document["scene"] = 0
        for clip, length in BuddyModel.CLIPS:
            self.add_clip(builder, nodes, clip, length)
        return builder.glb()

    @staticmethod
    def main() -> None:
        data = BuddyModel().glb()
        BuddyModel.OUTPUT.parent.mkdir(parents=True, exist_ok=True)
        BuddyModel.OUTPUT.write_bytes(data)
        print(f"Wrote `{BuddyModel.OUTPUT.name}` with {len(data)} bytes.")


if __name__ == "__main__":
    BuddyModel.main()
