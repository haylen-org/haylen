from collections.abc import Mapping


class GltfMeshes:
    """The meshes of a glTF file, which its JSON tells without their vertices."""

    # The modes of a primitive that draw triangles: a list, a strip and a fan.
    TRIANGLES = 4
    CHAINS = frozenset({5, 6})

    @staticmethod
    def largest(document: Mapping[str, object]) -> int:
        """How many triangles the largest mesh of a glTF file draws, or 0 for a file without one and for a damaged file, which the engine refuses with what is wrong."""
        try:
            return max((sum(GltfMeshes.count(document, primitive) for primitive in mesh["primitives"]) for mesh in document.get("meshes", ())), default=0)
        except AttributeError, IndexError, KeyError, TypeError:
            return 0

    @staticmethod
    def count(document: Mapping[str, object], primitive: Mapping[str, object]) -> int:
        mode = primitive.get("mode", GltfMeshes.TRIANGLES)
        corners = document["accessors"][primitive.get("indices", primitive["attributes"]["POSITION"])]["count"]
        if mode == GltfMeshes.TRIANGLES:
            return corners // 3
        return max(corners - 2, 0) if mode in GltfMeshes.CHAINS else 0
