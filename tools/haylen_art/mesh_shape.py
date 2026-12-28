import itertools
import math

from haylen_art.vector_math import VectorMath


class MeshShape:
    """The closed shapes that the models of the samples join, in meters with `y` up: each mesh is a table of positions, normals, texture coordinates and the indices of its triangles, which run counter-clockwise seen from outside."""

    @staticmethod
    def empty() -> dict:
        """Returns a mesh without vertices."""
        return {"positions": [], "normals": [], "uvs": [], "indices": []}

    @staticmethod
    def polygon(mesh: dict, points: list, uv_size: float = 1.0) -> None:
        """Adds a flat polygon whose corners run counter-clockwise seen from its front, with texture coordinates laid along its first edge, one repeat for each `uv_size` meters."""
        first = tuple(points[1][axis] - points[0][axis] for axis in range(3))
        second = tuple(points[2][axis] - points[0][axis] for axis in range(3))
        normal = VectorMath.normalize(VectorMath.cross(first, second))
        tangent = VectorMath.normalize(first)
        bitangent = VectorMath.cross(normal, tangent)
        base = len(mesh["positions"])
        for point in points:
            mesh["positions"].append(tuple(point))
            mesh["normals"].append(normal)
            mesh["uvs"].append((VectorMath.dot(point, tangent) / uv_size, -VectorMath.dot(point, bitangent) / uv_size))
        for index in range(1, len(points) - 1):
            mesh["indices"].extend((base, base + index, base + index + 1))

    @staticmethod
    def box(size: tuple, tile: float = 1.0, without: tuple = ()) -> dict:
        """Returns a box of the size around its middle, each face with its own normal and texture coordinates from 0 to `tile`. The faces whose normals `without` lists stay out, those that another part of the model always hides."""
        mesh = MeshShape.empty()
        faces = [((1, 0, 0), (0, 0, -1)), ((-1, 0, 0), (0, 0, 1)), ((0, 1, 0), (1, 0, 0)), ((0, -1, 0), (1, 0, 0)), ((0, 0, 1), (1, 0, 0)), ((0, 0, -1), (-1, 0, 0))]
        for normal, tangent in faces:
            if normal in without:
                continue
            bitangent = VectorMath.cross(normal, tangent)
            base = len(mesh["positions"])
            for u, v in ((0, 0), (1, 0), (1, 1), (0, 1)):
                point = tuple((0.5 * normal[axis] + (u - 0.5) * tangent[axis] + (v - 0.5) * bitangent[axis]) * size[axis] for axis in range(3))
                mesh["positions"].append(point)
                mesh["normals"].append(tuple(float(value) for value in normal))
                mesh["uvs"].append((u * tile, (1 - v) * tile))
            mesh["indices"].extend((base, base + 1, base + 2, base, base + 2, base + 3))
        return mesh

    @staticmethod
    def rounded_box(size: tuple, radius: float, segments: int = 4) -> dict:
        """Returns a box around its middle whose edges and corners are rounded with the radius, each corner in `segments` steps on every face that meets there."""
        mesh = MeshShape.empty()
        inner = tuple(length / 2 - radius for length in size)
        steps = [radius * math.tan(math.pi / 4 * step / segments) for step in range(segments + 1)]
        for axis, side in itertools.product(range(3), (1, -1)):
            first, second = (axis + 1) % 3, (axis + 2) % 3
            columns = [-inner[first] - step for step in reversed(steps)] + [inner[first] + step for step in steps]
            rows = [-inner[second] - step for step in reversed(steps)] + [inner[second] + step for step in steps]
            base = len(mesh["positions"])
            for row, column in itertools.product(rows, columns):
                outer = [0.0, 0.0, 0.0]
                outer[axis], outer[first], outer[second] = side * (inner[axis] + radius), column, row
                core = [min(max(value, -limit), limit) for value, limit in zip(outer, inner, strict=True)]
                normal = VectorMath.normalize(tuple(value - middle for value, middle in zip(outer, core, strict=True)))
                mesh["positions"].append(tuple(middle + radius * component for middle, component in zip(core, normal, strict=True)))
                mesh["normals"].append(normal)
                mesh["uvs"].append((column / size[first] + 0.5, 0.5 - row / size[second]))
            width = len(columns)
            for row, column in itertools.product(range(len(rows) - 1), range(width - 1)):
                corner = base + row * width + column
                mesh["indices"].extend((corner, corner + 1, corner + width + 1) if side > 0 else (corner, corner + width + 1, corner + 1))
                mesh["indices"].extend((corner, corner + width + 1, corner + width) if side > 0 else (corner, corner + width, corner + width + 1))
        return mesh

    @staticmethod
    def soft_box(size: tuple, bevel: float) -> dict:
        """Returns a box whose edges are cut by the bevel, or sharp where the bevel is too small to show on a model."""
        return MeshShape.box(size) if bevel <= 0.025 else MeshShape.beveled_box(size, bevel)

    @staticmethod
    def beveled_box(size: tuple, bevel: float) -> dict:
        """Returns a box around its middle whose edges and corners are cut once by the bevel and shade as round ones, in 44 triangles, for the many small boxes of a model that nobody sees from close by."""
        mesh = MeshShape.empty()
        corners = list(itertools.product((-1, 1), repeat=3))
        places = {}
        for corner, axis in itertools.product(corners, range(3)):
            first, second = (axis + 1) % 3, (axis + 2) % 3
            position = tuple(sign * (length / 2 - (0.0 if index == axis else bevel)) for index, (sign, length) in enumerate(zip(corner, size, strict=True)))
            places[corner, axis] = len(mesh["positions"])
            mesh["positions"].append(position)
            mesh["normals"].append(tuple(float(sign) if index == axis else 0.0 for index, sign in enumerate(corner)))
            mesh["uvs"].append((position[first] / size[first] + 0.5, 0.5 - position[second] / size[second]))

        for axis in range(3):
            first, second = (axis + 1) % 3, (axis + 2) % 3
            for side in (-1, 1):
                ring = [MeshShape.corner({axis: side, first: across, second: up}) for across, up in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
                MeshShape.fan(mesh, [places[corner, axis] for corner in ring])
            for across, up in itertools.product((-1, 1), repeat=2):
                low, high = (MeshShape.corner({axis: end, first: across, second: up}) for end in (-1, 1))
                MeshShape.fan(mesh, [places[low, first], places[high, first], places[high, second], places[low, second]])
        for corner in corners:
            MeshShape.fan(mesh, [places[corner, axis] for axis in range(3)])
        return mesh

    @staticmethod
    def corner(signs: dict) -> tuple:
        """Returns the signs of a corner of a box in the order of its axes."""
        return tuple(signs[axis] for axis in range(3))

    @staticmethod
    def fan(mesh: dict, points: list) -> None:
        """Adds the triangles of a flat outline of a shape around the middle, turned so they face out."""
        first, second, third = (mesh["positions"][point] for point in points[:3])
        across = VectorMath.cross(tuple(b - a for a, b in zip(first, second, strict=True)), tuple(b - a for a, b in zip(first, third, strict=True)))
        ordered = points if sum(a * b for a, b in zip(across, first, strict=True)) > 0 else points[::-1]
        for index in range(1, len(ordered) - 1):
            mesh["indices"].extend((ordered[0], ordered[index], ordered[index + 1]))

    @staticmethod
    def picture_plane(width: float, height: float) -> dict:
        """Returns a flat rectangle around its middle that faces along `z` and shows one whole picture."""
        mesh = MeshShape.empty()
        for u, v in ((0, 1), (1, 1), (1, 0), (0, 0)):
            mesh["positions"].append(((u - 0.5) * width, (0.5 - v) * height, 0.0))
            mesh["normals"].append((0.0, 0.0, 1.0))
            mesh["uvs"].append((float(u), float(v)))
        mesh["indices"].extend((0, 1, 2, 0, 2, 3))
        return mesh

    @staticmethod
    def prism(width: float, height: float, depth: float, uv_size: float = 1.0) -> dict:
        """Returns a roof: a prism of the width along `x` whose ridge runs along `x` at the height over the middle of its depth, standing on `y` 0."""
        mesh = MeshShape.empty()
        x, z = width / 2, depth / 2
        MeshShape.polygon(mesh, [(-x, 0, z), (x, 0, z), (x, height, 0), (-x, height, 0)], uv_size)
        MeshShape.polygon(mesh, [(x, 0, -z), (-x, 0, -z), (-x, height, 0), (x, height, 0)], uv_size)
        MeshShape.polygon(mesh, [(-x, 0, -z), (-x, 0, z), (-x, height, 0)], uv_size)
        MeshShape.polygon(mesh, [(x, 0, z), (x, 0, -z), (x, height, 0)], uv_size)
        MeshShape.polygon(mesh, [(-x, 0, -z), (x, 0, -z), (x, 0, z), (-x, 0, z)], uv_size)
        return mesh

    @staticmethod
    def cylinder(radius: float, height: float, segments: int, top_radius: float | None = None) -> dict:
        """Returns a cylinder standing on `y` 0, or a cone cut flat at the top when `top_radius` differs from `radius`, with its sides and its caps."""
        top_radius = radius if top_radius is None else top_radius
        mesh = MeshShape.empty()
        slope = (radius - top_radius) / height
        for index in range(segments + 1):
            angle = 2 * math.pi * index / segments
            normal = VectorMath.normalize((math.cos(angle), slope, -math.sin(angle)))
            for level, ring in ((0.0, radius), (height, top_radius)):
                mesh["positions"].append((ring * math.cos(angle), level, -ring * math.sin(angle)))
                mesh["normals"].append(normal)
                mesh["uvs"].append((index / segments, 1 - level / height))
        for index in range(segments):
            low, high, next_low, next_high = 2 * index, 2 * index + 1, 2 * index + 2, 2 * index + 3
            mesh["indices"].extend((low, next_low, next_high, low, next_high, high))
        for level, ring, normal in ((height, top_radius, (0.0, 1.0, 0.0)), (0.0, radius, (0.0, -1.0, 0.0))):
            if ring <= 0:
                continue
            center = len(mesh["positions"])
            mesh["positions"].append((0.0, level, 0.0))
            mesh["normals"].append(normal)
            mesh["uvs"].append((0.5, 0.5))
            for index in range(segments + 1):
                angle = 2 * math.pi * index / segments
                mesh["positions"].append((ring * math.cos(angle), level, -ring * math.sin(angle)))
                mesh["normals"].append(normal)
                mesh["uvs"].append((0.5 + 0.5 * math.cos(angle), 0.5 + 0.5 * math.sin(angle)))
            for index in range(segments):
                first, second = center + 1 + index, center + 2 + index
                mesh["indices"].extend((center, first, second) if normal[1] > 0 else (center, second, first))
        return mesh

    @staticmethod
    def cone(radius: float, height: float, segments: int) -> dict:
        """Returns a cone standing on `y` 0, whose tip takes one vertex for each side so its sides stay smooth."""
        mesh = MeshShape.empty()
        for index in range(segments + 1):
            angle = 2 * math.pi * index / segments
            normal = VectorMath.normalize((height * math.cos(angle), radius, -height * math.sin(angle)))
            mesh["positions"].append((radius * math.cos(angle), 0.0, -radius * math.sin(angle)))
            mesh["normals"].append(normal)
            mesh["uvs"].append((index / segments, 1.0))
        for index in range(segments):
            angle = 2 * math.pi * (index + 0.5) / segments
            mesh["positions"].append((0.0, height, 0.0))
            mesh["normals"].append(VectorMath.normalize((height * math.cos(angle), radius, -height * math.sin(angle))))
            mesh["uvs"].append(((index + 0.5) / segments, 0.0))
            mesh["indices"].extend((index, index + 1, segments + 1 + index))
        center = len(mesh["positions"])
        mesh["positions"].append((0.0, 0.0, 0.0))
        mesh["normals"].append((0.0, -1.0, 0.0))
        mesh["uvs"].append((0.5, 0.5))
        for index in range(segments + 1):
            angle = 2 * math.pi * index / segments
            mesh["positions"].append((radius * math.cos(angle), 0.0, -radius * math.sin(angle)))
            mesh["normals"].append((0.0, -1.0, 0.0))
            mesh["uvs"].append((0.5 + 0.5 * math.cos(angle), 0.5 + 0.5 * math.sin(angle)))
        for index in range(segments):
            mesh["indices"].extend((center, center + 2 + index, center + 1 + index))
        return mesh

    @staticmethod
    def sphere(radius: float, rings: int, segments: int) -> dict:
        """Returns a sphere around its middle made of rings from the top to the bottom, without the flat triangles at its poles."""
        mesh = MeshShape.empty()
        for ring in range(rings + 1):
            polar = math.pi * ring / rings
            for index in range(segments + 1):
                angle = 2 * math.pi * index / segments
                normal = (math.sin(polar) * math.cos(angle), math.cos(polar), -math.sin(polar) * math.sin(angle))
                mesh["positions"].append(tuple(radius * value for value in normal))
                mesh["normals"].append(VectorMath.normalize(normal) if ring not in (0, rings) else (0.0, math.cos(polar), 0.0))
                mesh["uvs"].append((index / segments, ring / rings))
        for ring in range(rings):
            for index in range(segments):
                upper, lower = ring * (segments + 1) + index, (ring + 1) * (segments + 1) + index
                if ring > 0:
                    mesh["indices"].extend((lower, upper + 1, upper))
                if ring < rings - 1:
                    mesh["indices"].extend((lower, lower + 1, upper + 1))
        return mesh

    @staticmethod
    def place(mesh: dict, offset: tuple = (0, 0, 0), scale: tuple = (1, 1, 1), yaw: float = 0.0) -> dict:
        """Returns the mesh scaled, turned around `y` and moved, with normals that stay at right angles to its surface."""
        cosine, sine = math.cos(yaw), math.sin(yaw)
        result = MeshShape.empty()
        for point, normal in zip(mesh["positions"], mesh["normals"], strict=True):
            x, y, z = (point[axis] * scale[axis] for axis in range(3))
            result["positions"].append((x * cosine + z * sine + offset[0], y + offset[1], -x * sine + z * cosine + offset[2]))
            nx, ny, nz = VectorMath.normalize(tuple(normal[axis] / scale[axis] for axis in range(3)))
            result["normals"].append((nx * cosine + nz * sine, ny, -nx * sine + nz * cosine))
        result["uvs"] = list(mesh["uvs"])
        result["indices"] = list(mesh["indices"])
        return result

    @staticmethod
    def roll(mesh: dict, angle: float) -> dict:
        """Returns the mesh turned around the `z` axis."""
        cosine, sine = math.cos(angle), math.sin(angle)
        result = MeshShape.empty()
        for point, normal in zip(mesh["positions"], mesh["normals"], strict=True):
            result["positions"].append((point[0] * cosine - point[1] * sine, point[0] * sine + point[1] * cosine, point[2]))
            result["normals"].append((normal[0] * cosine - normal[1] * sine, normal[0] * sine + normal[1] * cosine, normal[2]))
        result["uvs"] = list(mesh["uvs"])
        result["indices"] = list(mesh["indices"])
        return result

    @staticmethod
    def merge(*meshes: dict) -> dict:
        """Returns one mesh of the triangles of every mesh."""
        result = MeshShape.empty()
        for mesh in meshes:
            base = len(result["positions"])
            for key in ("positions", "normals", "uvs"):
                result[key].extend(mesh[key])
            result["indices"].extend(index + base for index in mesh["indices"])
        return result
