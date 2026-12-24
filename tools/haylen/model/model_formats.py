from pathlib import PurePosixPath

from haylen.core.file_suffix import FileSuffix


class ModelFormats:
    """The formats of the models of apps by the suffixes of their files: glTF, which the engine reads, and the formats that Blender imports without extensions, which the tooling converts into GLB files."""

    GLB = ".glb"
    GLTF = frozenset({GLB, ".gltf"})
    IMPORTED = (".fbx", ".obj", ".stl", ".ply", ".usd", ".usda", ".usdc", ".usdz", ".abc", ".blend", ".bvh")

    @staticmethod
    def is_imported(path: str) -> bool:
        """Whether a file is a model of a format that Blender imports, by its path."""
        return FileSuffix.of(path) in ModelFormats.IMPORTED

    @staticmethod
    def is_gltf(path: str) -> bool:
        return FileSuffix.of(path) in ModelFormats.GLTF

    @staticmethod
    def output(path: str) -> str:
        """The path of the GLB file that a model converts into."""
        return PurePosixPath(path).with_suffix(ModelFormats.GLB).as_posix()
