import json
import posixpath
import re
import struct
import urllib.parse
from pathlib import Path


class GltfReferences:
    """The files beside a glTF file that its JSON names by their URIs, its buffers and its images, which belong to the model wherever it goes."""

    # The JSON chunk of a GLB file follows its header of three words, after the length and the type of the chunk.
    MAGIC = b"glTF"
    HEADER = struct.Struct("<4sIIII")
    # The scheme that starts a URI which names no file beside the model, such as `data:`.
    SCHEME = re.compile(r"[A-Za-z][A-Za-z0-9+.-]*:")

    @staticmethod
    def read(file: Path) -> dict[str, object]:
        """The JSON of a glTF file, or an empty document for a damaged file, which the model tool refuses with what is wrong."""
        with file.open("rb") as opened:
            header = opened.read(GltfReferences.HEADER.size)
            glb = header.startswith(GltfReferences.MAGIC) and len(header) == GltfReferences.HEADER.size
            data = opened.read(GltfReferences.HEADER.unpack(header)[3]) if glb else header + opened.read()
        try:
            document = json.loads(data)
        except ValueError:
            return {}
        return document if isinstance(document, dict) else {}

    @staticmethod
    def paths(document: dict[str, object], path: str, kind: str) -> tuple[str, ...]:
        """The package paths of the files that the `buffers` or the `images` of a glTF file at a package path name, without the data that the file holds itself."""
        named = document.get(kind)
        uris = [item.get("uri") for item in named if isinstance(item, dict)] if isinstance(named, list) else []
        files = [uri for uri in uris if isinstance(uri, str) and GltfReferences.SCHEME.match(uri) is None]
        folder = posixpath.dirname(path)
        return tuple(dict.fromkeys(posixpath.normpath(posixpath.join(folder, urllib.parse.unquote(uri))) for uri in files))
