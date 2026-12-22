"""Writes `blob.glb`, the face of the test of morph targets, into `content/animation-3d/` from Blender.

The character is made for the project in the chunky toy style of the samples: a round warm yellow blob that sits on two orange feet, with pink cheeks, button eyes with a spark of light, coral lips that roll into a dark mouth with a tongue and two front teeth. Its body is one closed sheet laid out in rings around the mouth, which crowd where the lips bend and spread toward the back of the head, so the lips, the corners of the mouth and the cheeks have the vertices their shapes need. One mesh holds a primitive for each part, each named after its material, and every primitive moves with the seven targets of the face, named after the face expressions of face tracking: `jawOpen`, `mouthSmileLeft`, `mouthSmileRight`, `mouthPucker`, `cheekPuff`, `eyeBlinkLeft` and `eyeBlinkRight`. Blender writes the change of the normals of each target with its positions. Blender runs it without a window, with the folder of the file after `--`:

`/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python samples/tests/tools/animation-3d/write-blob.py -- samples/tests/content/animation-3d`

The script works in the axes of glTF, `y` up with the face toward `+z`, and hands Blender each point as `(x, -z, y)`, since Blender models with `z` up and the exporter turns it back. The left of the character is `+x`. Every run writes the same file.
"""

import itertools
import math
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector


class BlobModel:
    """Builds the parts of the blob with the place of every vertex in each target and exports them as one mesh with shape keys."""

    # The targets of the face in the order of the file.
    TARGETS = ("jawOpen", "mouthSmileLeft", "mouthSmileRight", "mouthPucker", "cheekPuff", "eyeBlinkLeft", "eyeBlinkRight")

    # The colors of the parts in sRGB with their roughness: the skin takes its color and its blush from the colors of its vertices.
    MATERIALS = (
        ("skin", (1.0, 1.0, 1.0), 0.55),
        ("lips", (0.93, 0.40, 0.40), 0.35),
        ("mouth", (0.33, 0.10, 0.17), 0.8),
        ("tongue", (0.94, 0.47, 0.53), 0.45),
        ("teeth", (1.0, 0.97, 0.9), 0.3),
        ("eyes", (0.118, 0.106, 0.2), 0.15),
        ("spark", (1.0, 1.0, 1.0), 0.3),
        ("feet", (0.95, 0.58, 0.20), 0.6),
    )
    SKIN = (1.0, 0.79, 0.24)
    BLUSH = (1.0, 0.52, 0.50)

    # The body: its middle, its radii across, up and along, and the height under which its bottom flattens onto the floor, with the softness of that bend.
    CENTER = Vector((0.0, 0.6, 0.0))
    RADII = Vector((0.62, 0.6, 0.56))
    FLAT = 0.09
    FLAT_SOFTNESS = 0.09

    # The mouth: the direction of its middle from the middle of the body, the radius that turns a distance on the face into an angle, the half width of the mouth, how far its corners curve up at rest, the half gap between the closed lips, the half height and the thickness of each lip, with the share of the thickness at the corners.
    MOUTH = Vector((0.0, -0.33, 1.0)).normalized()
    FACE_RADIUS = 0.6
    MOUTH_WIDTH = 0.11
    MOUTH_CURVE = 0.016
    LIP_GAP = 0.003
    LIP_HEIGHT = 0.03
    LIP_THICKNESS = 0.014
    CORNER_THICKNESS = 0.35

    # The rings of the sheet: around the mouth, from the lips to the back of the head, along the inner lip, and through the mouth to its back.
    SEGMENTS = 96
    FACE_RINGS = 60
    INNER_LIP_RINGS = 5
    MOUTH_RINGS = 12

    # The mouth inside: its middle behind the lips, its radii across, up and along, and how deep the inner lips reach.
    CAVITY_DEPTH = 0.12
    CAVITY_RADII = Vector((0.165, 0.1, 0.09))
    INNER_LIP_DEPTH = 0.035

    # The jaw turns about an axis across the head far behind the mouth, so the lower lip and the chin drop with little turn, while the upper lip lifts a little.
    JAW_HINGE = 0.45
    JAW_ANGLE = math.radians(15)
    UPPER_LIP_LIFT = 0.015

    # The eyes: the direction of the left eye from the middle of the body, the radii of a button eye across, up and out, and how far its middle stands out of the skin.
    EYE = Vector((0.29, 0.3, 1.0)).normalized()
    EYE_RADII = Vector((0.068, 0.088, 0.045))
    EYE_RISE = 0.012
    SPARK_RADIUS = 0.019

    # The feet: the place of the left foot across and along, standing on the floor that the bottom of the body rests on, and its radii across, up and along.
    FOOT = Vector((0.21, 0.0, 0.27))
    FOOT_RADII = Vector((0.13, 0.075, 0.17))

    def __init__(self) -> None:
        self.positions: list[Vector] = []
        self.targets: dict[str, list[Vector]] = {name: [] for name in BlobModel.TARGETS}
        self.colors: list[tuple] = []
        self.faces: list[tuple] = []
        self.materials: list[int] = []
        self.right = Vector((1.0, 0.0, 0.0))
        self.up = BlobModel.MOUTH.cross(self.right).normalized()
        self.eyes = {side: self.eye_frame(side) for side in (1, -1)}

    @staticmethod
    def main() -> None:
        """Writes the model into the folder after `--` on the command line."""
        folder = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
        folder.mkdir(parents=True, exist_ok=True)
        bpy.ops.wm.read_factory_settings(use_empty=True)
        model = BlobModel()
        model.build()
        model.lower()
        model.to_blender()
        BlobModel.export(folder / "blob.glb")

    @staticmethod
    def export(path: Path) -> None:
        """Exports the scene as one GLB file with normals, the colors of the vertices, the materials and the shape keys with their normals."""
        bpy.ops.export_scene.gltf(
            filepath=str(path),
            export_format="GLB",
            export_yup=True,
            export_apply=False,
            export_texcoords=False,
            export_normals=True,
            export_tangents=False,
            export_vertex_color="ACTIVE",
            export_all_vertex_colors=False,
            export_materials="EXPORT",
            export_morph=True,
            export_morph_normal=True,
            export_morph_tangent=False,
            export_morph_animation=False,
            export_cameras=False,
            export_lights=False,
            export_animations=False,
            export_extras=False,
        )

    @staticmethod
    def smooth(edge0: float, edge1: float, value: float) -> float:
        """The smooth step from 0 at `edge0` to 1 at `edge1`."""
        t = min(max((value - edge0) / (edge1 - edge0), 0.0), 1.0)
        return t * t * (3.0 - 2.0 * t)

    @staticmethod
    def bell(distance: float, spread: float) -> float:
        """A Gaussian bump of a distance, 1 where it is 0, lowered so it reaches exactly 0 at three spreads, where the targets leave the vertices put and the file keeps only the vertices that move."""
        floor = math.exp(-4.5)
        return max(0.0, (math.exp(-0.5 * (distance / spread) ** 2) - floor) / (1.0 - floor))

    @staticmethod
    def linear(color: tuple) -> tuple:
        """Returns an sRGB color in linear light with an alpha of one, as Blender keeps the colors of vertices."""
        channels = [value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4 for value in color]
        return (*channels, 1.0)

    def direction(self, q: tuple) -> Vector:
        """The direction from the middle of the body of a place on the face, given by its distances across and up from the middle of the mouth, which bend around the head."""
        length = math.hypot(q[0], q[1])
        if length < 1e-9:
            return BlobModel.MOUTH.copy()
        along = (self.right * q[0] + self.up * q[1]) / length
        angle = min(length / BlobModel.FACE_RADIUS, math.pi)
        return (BlobModel.MOUTH * math.cos(angle) + along * math.sin(angle)).normalized()

    @staticmethod
    def surface(direction: Vector) -> Vector:
        """The point of the body along a direction from its middle, whose bottom flattens onto the floor."""
        radii = BlobModel.RADII
        reach = 1.0 / math.sqrt((direction.x / radii.x) ** 2 + (direction.y / radii.y) ** 2 + (direction.z / radii.z) ** 2)
        point = BlobModel.CENTER + direction * reach
        flat, softness = BlobModel.FLAT, BlobModel.FLAT_SOFTNESS
        point.y = (point.y + flat + math.sqrt((point.y - flat) ** 2 + softness * softness)) * 0.5
        return point

    def skin_point(self, q: tuple, rise: float) -> Vector:
        """The point of the face at a place, raised along its direction by `rise`, or sunk below it where `rise` is negative. The places around the mouth curve up toward its corners, so the face rests in a small smile."""
        near = 1.0 - BlobModel.smooth(0.15, 0.35, math.hypot(q[0], q[1]))
        curve = BlobModel.MOUTH_CURVE * min((q[0] / BlobModel.MOUTH_WIDTH) ** 2, 1.5) * near
        direction = self.direction((q[0], q[1] + curve))
        return BlobModel.surface(direction) + direction * rise

    def lip_rise(self, b: float, angle: float) -> float:
        """How far the lips stand out of the face at a ring of half height `b`: each lip swells from the closed line of the mouth, where it turns straight inward, to the skin, where it meets the face without a crease, thinner at the corners."""
        share = (b - BlobModel.LIP_GAP) / (2.0 * BlobModel.LIP_HEIGHT)
        if share <= 0.0 or share >= 1.0:
            return 0.0
        thickness = BlobModel.LIP_THICKNESS * (BlobModel.CORNER_THICKNESS + (1.0 - BlobModel.CORNER_THICKNESS) * abs(math.sin(angle)) ** 0.7)
        # The swell is largest at a fifth of the lip, where the square root of the share times its fall reaches its peak of 0.286.
        return thickness * math.sqrt(share) * (1.0 - share) ** 2 / 0.286

    def build(self) -> None:
        """Builds every part: the sheet of the body with its mouth, the tongue, the teeth, the eyes with their sparks and the feet."""
        self.sheet()
        self.tongue()
        self.teeth()
        for side in (1, -1):
            self.eye(side)
        for side in (1, -1):
            floor = BlobModel.surface(Vector((0.0, -1.0, 0.0))).y
            frame = Matrix.Translation(Vector((BlobModel.FOOT.x * side, floor + BlobModel.FOOT_RADII.y, BlobModel.FOOT.z)))
            self.ellipsoid("feet", frame, BlobModel.FOOT_RADII, 32, 16, lambda point: {})

    @staticmethod
    def rings() -> list[tuple]:
        """The rings of the sheet from the back of the mouth to the back of the head, each the part it belongs to, the half width and the half height of its ellipse around the middle of the mouth, and its depth under the skin inside the mouth, or none on the face."""
        rings = []
        width, gap = BlobModel.MOUTH_WIDTH, BlobModel.LIP_GAP
        radii, depth = BlobModel.CAVITY_RADII, BlobModel.CAVITY_DEPTH

        # The mouth inside is part of an ellipsoid whose front opens behind the lips, closed at its back by one point.
        front = math.acos((depth - 0.06) / radii.z)
        for step in range(BlobModel.MOUTH_RINGS + 1):
            turn = math.pi - (math.pi - front) * step / BlobModel.MOUTH_RINGS
            a, b = radii.x * math.sin(turn), radii.y * math.sin(turn)
            rings.append(("mouth", a, b, -(depth - radii.z * math.cos(turn))))

        # The back of the lips turns from the open mouth to the closed line, and the inner lips run straight back from that line.
        rings.append(("mouth", width * 0.97, 0.045, -0.053))
        rings.append(("mouth", width * 0.96, 0.02, -0.045))
        for step in range(BlobModel.INNER_LIP_RINGS, 0, -1):
            share = step / BlobModel.INNER_LIP_RINGS
            rings.append(("lips", width * (1.0 - 0.04 * share), gap, -BlobModel.INNER_LIP_DEPTH * share))

        # The rings of the face grow from the closed line of the mouth into circles around the back of the head, closest where the lips bend.
        end = math.pi * BlobModel.FACE_RADIUS
        for step in range(BlobModel.FACE_RINGS + 1):
            t = (step / BlobModel.FACE_RINGS) ** 2
            b = gap + (end - gap) * t
            part = "lips" if b < gap + 2.0 * BlobModel.LIP_HEIGHT else "skin"
            rings.append((part, width + (end - width) * t, b, None))
        return rings

    def sheet(self) -> None:
        """The closed sheet of the body, laid out in rings around the mouth with a point at the back of the mouth and one at the back of the head."""
        rings = self.rings()
        placed = []
        for part, a, b, depth in rings:
            if a == 0.0 or (depth is None and a >= math.pi * BlobModel.FACE_RADIUS):
                placed.append(([self.sheet_vertex(part, (0.0, 0.0) if depth is not None else (0.0, math.pi * BlobModel.FACE_RADIUS), 0.0, depth, a, b)], part))
                continue
            ring = []
            for segment in range(BlobModel.SEGMENTS):
                angle = math.tau * segment / BlobModel.SEGMENTS
                ring.append(self.sheet_vertex(part, (a * math.cos(angle), b * math.sin(angle)), angle, depth, a, b))
            placed.append((ring, part))
        for (lower, _), (upper, part) in itertools.pairwise(placed):
            material = [name for name, _, _ in BlobModel.MATERIALS].index(part)
            for segment in range(BlobModel.SEGMENTS):
                following = (segment + 1) % BlobModel.SEGMENTS
                if len(lower) == 1:
                    self.face((lower[0], upper[segment], upper[following]), material)
                elif len(upper) == 1:
                    self.face((lower[segment], lower[following], upper[0]), material)
                else:
                    self.face((lower[segment], lower[following], upper[following], upper[segment]), material)

    def sheet_vertex(self, part: str, q: tuple, angle: float, depth: float | None, a: float, b: float) -> int:
        """Adds a vertex of the sheet at a place of the face, under the skin by `depth` inside the mouth or raised by the swell of the lips on the face, with its place in every target."""
        rise = self.lip_rise(b, angle) if depth is None else depth
        place = self.skin_point(q, rise)
        moves = {
            "mouthSmileLeft": self.smile(q, rise, 1, depth is not None),
            "mouthSmileRight": self.smile(q, rise, -1, depth is not None),
            "mouthPucker": self.pucker(q, rise, depth is not None),
            "cheekPuff": self.puff(q, rise, depth is not None),
        }
        targets = {name: self.skin_point(*move) for name, move in moves.items()}
        # The lower half turns with the jaw and the upper lip lifts, each most in the middle of the mouth and not at all at its corners, so the mouth opens into an oval, while the chin below widens what drops with it and the jaw leaves the bottom of the body on the floor.
        lower = BlobModel.smooth(0.3, -0.3, math.sin(angle)) if a > 0.0 else 0.5
        width = BlobModel.MOUTH_WIDTH * 1.2 + 1.2 * max(0.0, -q[1])
        opening = max(0.0, 1.0 - (q[0] / width) ** 2) ** 1.5
        reach = 1.0 if depth is not None else 1.0 - BlobModel.smooth(0.12, 0.32, math.hypot(q[0] / 1.15, q[1]))
        near = 1.0 if depth is not None else 1.0 - BlobModel.smooth(0.05, 0.2, math.hypot(q[0], q[1]))
        lifted = self.skin_point((q[0], q[1] + BlobModel.UPPER_LIP_LIFT * (1.0 - lower) * opening * near), rise)
        targets["jawOpen"] = lifted + (self.jaw(lifted) - lifted) * (lower * opening * reach)
        blush = BlobModel.bell(math.hypot(abs(q[0]) - 0.27, q[1] - 0.05), 0.065) if depth is None else 0.0
        skin, pink = BlobModel.SKIN, BlobModel.BLUSH
        color = BlobModel.linear(tuple(skin[channel] + (pink[channel] - skin[channel]) * blush for channel in range(3)))
        return self.vertex(place, targets, color)

    @staticmethod
    def smile(q: tuple, rise: float, side: int, inside: bool) -> tuple:
        """The place and the rise of a point of the sheet in a smile of one side: the corner of the mouth lifts and draws back toward its cheek, which swells."""
        corner = BlobModel.bell(math.hypot(q[0] - side * BlobModel.MOUTH_WIDTH, q[1]), 0.085)
        moved = (q[0] + side * 0.03 * corner, q[1] + 0.065 * corner)
        if inside:
            return moved, rise
        cheek = BlobModel.bell(math.hypot(q[0] - side * (BlobModel.MOUTH_WIDTH + 0.08), q[1] - 0.1), 0.07)
        return moved, rise - 0.012 * corner + 0.022 * cheek

    @staticmethod
    def pucker(q: tuple, rise: float, inside: bool) -> tuple:
        """The place and the rise of a point of the sheet in a pucker: the lips gather toward the middle and push forward into a round kiss, and the inner lips follow them."""
        distance = math.hypot(q[0], q[1])
        gather = 1.0 - BlobModel.smooth(0.14, 0.3, distance)
        moved = (q[0] * (1.0 - 0.45 * gather), q[1] * (1.0 - 0.1 * gather))
        forward = 0.035 * (1.0 - BlobModel.smooth(0.13, 0.28, distance))
        if inside:
            return moved, rise + forward * (1.0 - BlobModel.smooth(0.0, 0.06, -rise))
        return moved, rise + forward

    @staticmethod
    def puff(q: tuple, rise: float, inside: bool) -> tuple:
        """The place and the rise of a point of the sheet with puffed cheeks: the cheeks fill with air and swell round, which draws the corners of the mouth in a little."""
        gather = 1.0 - BlobModel.smooth(0.14, 0.3, math.hypot(q[0], q[1]))
        moved = (q[0] * (1.0 - 0.12 * gather), q[1])
        if inside:
            return moved, rise
        swell = sum(BlobModel.bell(math.hypot(q[0] - side * 0.25, q[1] - 0.01), 0.09) for side in (1, -1))
        return moved, rise + 0.065 * swell

    def jaw(self, point: Vector) -> Vector:
        """A point turned with the jaw, about the axis across the head behind the mouth."""
        hinge = BlobModel.surface(BlobModel.MOUTH) - BlobModel.MOUTH * BlobModel.JAW_HINGE
        turn = Matrix.Rotation(BlobModel.JAW_ANGLE, 3, self.right)
        return hinge + turn @ (point - hinge)

    def eye_frame(self, side: int) -> Matrix:
        """The frame of an eye: its middle a little out of the skin, its `x` across, its `y` up the face and its `z` out of it."""
        direction = Vector((BlobModel.EYE.x * side, BlobModel.EYE.y, BlobModel.EYE.z))
        out = direction.normalized()
        across = (self.right - out * self.right.dot(out)).normalized()
        up = out.cross(across)
        middle = BlobModel.surface(out) + out * BlobModel.EYE_RISE
        frame = Matrix.Identity(4)
        for column, axis in enumerate((across, up, out)):
            for row in range(3):
                frame[row][column] = axis[row]
        frame.translation = middle
        return frame

    def blink(self, frame: Matrix, point: Vector, closing: float, back: float) -> Vector:
        """A point of an eye squashed toward the line across its middle, which bends down at its ends like a closed lid, by the share `closing`, and pushed back into the eye by `back`."""
        local = frame.inverted() @ point
        radii = BlobModel.EYE_RADII
        squashed = local.y * (1.0 - closing) - closing * 0.22 * radii.y * (local.x / radii.x) ** 2
        return frame @ Vector((local.x, squashed, local.z * (1.0 - 0.2 * closing) - back))

    def eye(self, side: int) -> None:
        """A button eye with its spark, which closes into a line as it blinks and narrows as its cheek rises in a smile."""
        frame = self.eyes[side]
        self.ellipsoid("eyes", frame, BlobModel.EYE_RADII, 40, 24, lambda point: self.eye_moves(frame, side, 0.0, point))
        radii = BlobModel.EYE_RADII
        spark = frame @ Matrix.Translation(Vector((0.3 * radii.x * side, 0.42 * radii.y, radii.z * 0.78)))
        spark_radius = BlobModel.SPARK_RADIUS
        self.ellipsoid("spark", spark, Vector((spark_radius, spark_radius, spark_radius * 0.6)), 16, 10, lambda point: self.eye_moves(frame, side, 0.03, point))

    def eye_moves(self, frame: Matrix, side: int, back: float, point: Vector) -> dict:
        """The places of a point of an eye in the blink of its side, pushed back into the eye by `back`, and in the smile of its side, which narrows the eye and lifts it with the cheek."""
        blink = "eyeBlinkLeft" if side == 1 else "eyeBlinkRight"
        smile = "mouthSmileLeft" if side == 1 else "mouthSmileRight"
        narrowed = self.blink(frame, point, 0.18, 0.0) + self.up * 0.012
        return {blink: self.blink(frame, point, 0.94, back), smile: narrowed}

    def tongue(self) -> None:
        """The tongue rests on the floor of the mouth and drops with the jaw."""
        mouth = BlobModel.surface(BlobModel.MOUTH)
        middle = mouth - BlobModel.MOUTH * 0.11 - self.up * 0.04
        frame = Matrix.Translation(middle) @ Matrix.Rotation(math.radians(-18), 4, self.right)
        self.ellipsoid("tongue", frame, Vector((0.1, 0.032, 0.075)), 32, 16, lambda point: {"jawOpen": self.jaw(point)})

    def teeth(self) -> None:
        """Two round front teeth hang from the top of the mouth behind the upper lip."""
        mouth = BlobModel.surface(BlobModel.MOUTH)
        for side in (1, -1):
            middle = mouth - BlobModel.MOUTH * 0.047 + self.right * (0.021 * side) + self.up * 0.004
            frame = Matrix.Translation(middle)
            for row in range(3):
                frame[row][0], frame[row][1], frame[row][2] = self.right[row], self.up[row], BlobModel.MOUTH[row]
            self.ellipsoid("teeth", frame, Vector((0.019, 0.024, 0.009)), 20, 12, lambda point: {})

    def ellipsoid(self, part: str, frame: Matrix, radii: Vector, segments: int, rings: int, moves) -> None:
        """Adds an ellipsoid in a frame with the places of its vertices in the targets that `moves` names, staying put in the others."""
        material = [name for name, _, _ in BlobModel.MATERIALS].index(part)
        white = BlobModel.linear((1.0, 1.0, 1.0))
        rows = []
        for ring in range(rings + 1):
            polar = math.pi * ring / rings
            if ring in (0, rings):
                point = frame @ Vector((0.0, radii.y * math.cos(polar), 0.0))
                rows.append([self.vertex(point, moves(point), white)])
                continue
            row = []
            for segment in range(segments):
                azimuth = math.tau * segment / segments
                local = Vector((radii.x * math.sin(polar) * math.sin(azimuth), radii.y * math.cos(polar), radii.z * math.sin(polar) * math.cos(azimuth)))
                point = frame @ local
                row.append(self.vertex(point, moves(point), white))
            rows.append(row)
        for upper, lower in itertools.pairwise(rows):
            for segment in range(segments):
                following = (segment + 1) % segments
                if len(upper) == 1:
                    self.face((upper[0], lower[segment], lower[following]), material)
                elif len(lower) == 1:
                    self.face((upper[segment], lower[0], upper[following]), material)
                else:
                    self.face((upper[segment], lower[segment], lower[following], upper[following]), material)

    def vertex(self, point: Vector, moves: dict, color: tuple) -> int:
        """Adds a vertex with its place in every target, where it stays put unless `moves` names the target."""
        self.positions.append(point.copy())
        for name in BlobModel.TARGETS:
            self.targets[name].append(moves.get(name, point).copy())
        self.colors.append(color)
        return len(self.positions) - 1

    def face(self, vertices: tuple, material: int) -> None:
        """Adds a face of the vertices with its material."""
        self.faces.append(vertices)
        self.materials.append(material)

    def lower(self) -> None:
        """Moves the blob down onto the floor, so the bottom of its body and its feet rest at a height of 0."""
        lowest = min(point.y for point in self.positions)
        for points in (self.positions, *self.targets.values()):
            for point in points:
                point.y -= lowest

    def to_blender(self) -> None:
        """Makes the object of the blob with its materials, the colors of its vertices and a shape key for each target, its faces turned outward and shaded smooth."""
        mesh = bpy.data.meshes.new("Blob")
        mesh.from_pydata([BlobModel.to_blender_axes(point) for point in self.positions], [], self.faces)
        for name, color, roughness in BlobModel.MATERIALS:
            material = bpy.data.materials.new(name)
            shader = material.node_tree.nodes["Principled BSDF"]
            shader.inputs["Base Color"].default_value = BlobModel.linear(color)
            shader.inputs["Roughness"].default_value = roughness
            shader.inputs["Metallic"].default_value = 0.0
            mesh.materials.append(material)
        for polygon, material in zip(mesh.polygons, self.materials, strict=True):
            polygon.material_index = material
            polygon.use_smooth = True

        attribute = mesh.color_attributes.new("Color", "FLOAT_COLOR", "POINT")
        for place, color in enumerate(self.colors):
            attribute.data[place].color = color
        mesh.color_attributes.active_color = attribute

        # The faces turn outward of the closed parts, which keeps the order of the vertices that the shape keys follow.
        turned = bmesh.new()
        turned.from_mesh(mesh)
        bmesh.ops.recalc_face_normals(turned, faces=turned.faces)
        turned.to_mesh(mesh)
        turned.free()

        blob = bpy.data.objects.new("Blob", mesh)
        bpy.context.scene.collection.objects.link(blob)
        blob.shape_key_add(name="Basis", from_mix=False)
        for name in BlobModel.TARGETS:
            key = blob.shape_key_add(name=name, from_mix=False)
            key.value = 0.0
            for place, point in enumerate(self.targets[name]):
                key.data[place].co = BlobModel.to_blender_axes(point)

    @staticmethod
    def to_blender_axes(point: Vector) -> Vector:
        """A point of the axes of glTF in the axes of Blender."""
        return Vector((point.x, -point.z, point.y))


if __name__ == "__main__":
    BlobModel.main()
