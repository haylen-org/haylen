"""Writes `cottage-draco.glb`, the cottage of `cottage.glb` with its meshes compressed by `KHR_draco_mesh_compression`, into `content/models-3d/` from Blender.

Blender reads the cottage that `write-models.py` writes and exports it again through the Draco encoder of its exporter, which keeps the positions in 14 bits, the normals in 10 bits and the texture coordinates in 12 bits. Blender runs it without a window, with the folder of the files after `--`:

`/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python samples/tests/tools/models-3d/compress-cottage.py -- samples/tests/content/models-3d`
"""

import sys
from pathlib import Path

import bpy


class CottageCompression:
    """Reads the cottage and writes it again with its meshes compressed by Draco."""

    @staticmethod
    def main() -> None:
        """Writes the compressed cottage beside the cottage in the folder after `--` on the command line."""
        folder = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.import_scene.gltf(filepath=str(folder / "cottage.glb"))
        bpy.ops.export_scene.gltf(
            filepath=str(folder / "cottage-draco.glb"),
            export_format="GLB",
            export_yup=True,
            export_draco_mesh_compression_enable=True,
            export_draco_mesh_compression_level=6,
            export_draco_position_quantization=14,
            export_draco_normal_quantization=10,
            export_draco_texcoord_quantization=12,
        )


if __name__ == "__main__":
    CottageCompression.main()
