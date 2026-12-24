import hashlib
import json
import struct
from pathlib import Path
from typing import ClassVar

from haylen.shaders.shader_package_code import ShaderPackageCode


class PageShaders:
    """Joins the shader packages of 3D into the files that a page downloads from next to the runtime script for the graphics API that it draws through: an index, a file for each surface shader of the engine, which few apps draw with, and one with every other package. The index holds the header and the index of each package, from which the engine answers what a script asks of a shader before any frame, and where the ranges of the package lie. The files hold the ranges with the code in the shader language of the API alone, so nobody downloads the code of the other one. The index of the package that only the renderer opens, the largest of all, comes with its code. The class `PageShaderPackage` of the engine reads the files."""

    FOLDER = "haylen-shaders"
    LANGUAGES: ClassVar[dict[str, str]] = {"webGpu": "wgsl", "webGl2": "glsl300es"}
    RENDERER = "mesh3d"
    SURFACES = frozenset({"bend3d", "effects3d", "energy3d", "foliage3d", "fur3d", "impostor3d", "particle3d", "retro3d", "terrain3d", "trail3d", "vertexanimation3d", "water3d"})
    VERSION_LENGTH = 16

    @staticmethod
    def write(packages: Path, api: str, player: Path) -> dict[str, int]:
        """Writes the files of the packages of the folder for the graphics API into the folder of the player, and returns their sizes by their paths in it."""
        read = {path.stem: ShaderPackageCode(path.stem, path.read_bytes()) for path in sorted(packages.glob("*.shader"))}
        files = {f"{PageShaders.FOLDER}/{api}.shaders": [name for name in read if name not in PageShaders.SURFACES]}
        files |= {f"{PageShaders.FOLDER}/{api}-{name}.shaders": [name] for name in read if name in PageShaders.SURFACES}

        index = {}
        heads = b""
        written = {}
        for path, names in files.items():
            content = b""
            for name in names:
                code = read[name]
                head = b"" if name == PageShaders.RENDERER else code.package[: code.head]
                kept = code.ranges(PageShaders.LANGUAGES[api])
                ranges = kept if head else [(0, code.head), *kept]
                index[name] = {"file": path, "offset": len(content), "size": len(code.package), "ranges": ranges, "headOffset": len(heads), "headSize": len(head)}
                heads += head
                content += b"".join(code.package[start : start + size] for start, size in ranges)
            version = hashlib.sha256(content).hexdigest()[: PageShaders.VERSION_LENGTH]
            for name in names:
                index[name]["version"] = version
            written[path] = content

        text = json.dumps({"packages": index}, separators=(",", ":")).encode("utf-8")
        written[f"{PageShaders.FOLDER}/{api}.index"] = struct.pack("<I", len(text)) + text + heads
        (player / PageShaders.FOLDER).mkdir(exist_ok=True)
        for path, content in written.items():
            (player / path).write_bytes(content)
        return {path: len(content) for path, content in written.items()}
