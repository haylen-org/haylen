from collections.abc import Mapping


class GltfClouds:
    """The clouds of points of a glTF file, which its JSON tells without the points."""

    # The mode of a primitive that draws points, and the extensions of points that no octree splits: gaussian splats and the points that hold one already.
    POINTS = 0
    OTHERS = frozenset({"KHR_gaussian_splatting", "HAYLEN_point_octree"})

    @staticmethod
    def largest(document: Mapping[str, object]) -> int:
        """How many points the largest cloud of a glTF file draws, or 0 for a file without one and for a damaged file, which the engine refuses with what is wrong."""
        try:
            return max((GltfClouds.count(document, primitive) for mesh in document.get("meshes", ()) for primitive in mesh["primitives"]), default=0)
        except AttributeError, IndexError, KeyError, TypeError:
            return 0

    @staticmethod
    def count(document: Mapping[str, object], primitive: Mapping[str, object]) -> int:
        if primitive.get("mode") != GltfClouds.POINTS or GltfClouds.OTHERS & primitive.get("extensions", {}).keys():
            return 0
        return document["accessors"][primitive.get("indices", primitive["attributes"]["POSITION"])]["count"]
