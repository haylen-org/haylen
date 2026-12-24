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
    # The extensions whose images hold light, which no compressed format keeps: the baked light of a material, the light around a scene and the baked reflections of a room.
    LIGHTMAP = "HAYLEN_lightmap"
    IMAGE_LIGHTS = "EXT_lights_image_based"
    REFLECTION_PROBE = "HAYLEN_reflection_probe"
    # The extensions of a texture that name its image in another format than PNG and JPEG.
    IMAGE_FORMATS = ("EXT_texture_webp", "KHR_texture_basisu")
    # The extensions whose images the engine reads by their pixels: those that add a layer to a material, by the start of their names, the videos of textures and the graphs that paint textures.
    LAYERS = "KHR_materials_"
    VIDEO = "KHR_texture_video"
    PROCEDURALS = "KHR_texture_procedurals"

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
        return GltfReferences.resolve([item.get("uri") for item in GltfReferences.objects(document, kind)], path)

    @staticmethod
    def files(document: dict[str, object], path: str) -> tuple[str, ...]:
        """The package paths of every file that a glTF file at a package path names: its buffers, its images and what its extensions name, such as videos and sounds."""
        return GltfReferences.resolve(GltfReferences.uris(document), path)

    @staticmethod
    def uris(part: object) -> list[object]:
        """The URIs in a part of a glTF document, without those of its `extras`, which belong to the app."""
        if isinstance(part, list):
            return [uri for item in part for uri in GltfReferences.uris(item)]
        if not isinstance(part, dict):
            return []
        return [part.get("uri"), *(uri for key, item in part.items() if key != "extras" for uri in GltfReferences.uris(item))]

    @staticmethod
    def lights(document: dict[str, object], path: str) -> tuple[str, ...]:
        """The package paths of the images beside a glTF file at a package path that hold light, the baked light of its materials and the faces of its image-based lights and of the reflection probes of its nodes."""
        baked = [GltfReferences.extension(material, GltfReferences.LIGHTMAP) for material in GltfReferences.objects(document, "materials")]
        named = [texture.get("index") for light in baked for texture in light.values() if isinstance(texture, dict)]
        sources = GltfReferences.sources(document, named)
        for light in GltfReferences.objects(GltfReferences.extension(document, GltfReferences.IMAGE_LIGHTS), "lights"):
            levels = light.get("specularImages")
            sources += [image for level in levels if isinstance(level, list) for image in level] if isinstance(levels, list) else []
        for node in GltfReferences.objects(document, "nodes"):
            faces = GltfReferences.extension(node, GltfReferences.REFLECTION_PROBE).get("faces")
            sources += faces if isinstance(faces, list) else []
        return GltfReferences.images(document, path, sources)

    @staticmethod
    def pixels(document: dict[str, object], path: str) -> tuple[str, ...]:
        """The package paths of the images beside a glTF file at a package path whose pixels the engine reads as the model loads: the maps of the layers of its materials, the images of its textures with a video and those that its procedural graphs read."""
        named = [index for index, texture in enumerate(GltfReferences.objects(document, "textures")) if GltfReferences.extension(texture, GltfReferences.VIDEO)]
        named += GltfReferences.values(GltfReferences.extension(document, GltfReferences.PROCEDURALS), "texture")
        for material in GltfReferences.objects(document, "materials"):
            extensions = material.get("extensions")
            for name, layer in extensions.items() if isinstance(extensions, dict) else ():
                if name.startswith(GltfReferences.LAYERS):
                    named += GltfReferences.values(layer, "index")
        return GltfReferences.images(document, path, GltfReferences.sources(document, named))

    @staticmethod
    def values(part: object, key: str) -> list[object]:
        """Every value of a key in a part of a glTF document at any depth, without those of the extensions of what it holds."""
        if isinstance(part, list):
            return [value for item in part for value in GltfReferences.values(item, key)]
        if not isinstance(part, dict):
            return []
        return [*([part[key]] if key in part else []), *(value for name, item in part.items() if name != "extensions" for value in GltfReferences.values(item, key))]

    @staticmethod
    def sources(document: dict[str, object], textures: list[object]) -> list[object]:
        """The places of the images that textures of a glTF document show, those of the extensions of image formats too."""
        shown = [texture for index, texture in enumerate(GltfReferences.objects(document, "textures")) if index in textures]
        return [source for texture in shown for source in (texture.get("source"), *(GltfReferences.extension(texture, name).get("source") for name in GltfReferences.IMAGE_FORMATS))]

    @staticmethod
    def images(document: dict[str, object], path: str, places: list[object]) -> tuple[str, ...]:
        """The package paths of the images at some places of a glTF document that lie beside its file."""
        return GltfReferences.resolve([image.get("uri") for index, image in enumerate(GltfReferences.objects(document, "images")) if index in places], path)

    @staticmethod
    def extension(item: dict[str, object], name: str) -> dict[str, object]:
        """The data of an extension of an object of a glTF document, or an empty object without it."""
        extensions = item.get("extensions")
        data = extensions.get(name) if isinstance(extensions, dict) else None
        return data if isinstance(data, dict) else {}

    @staticmethod
    def objects(document: dict[str, object], kind: str) -> list[dict[str, object]]:
        """The objects of a list of a glTF document at their places, with an empty one in place of a value that is no object."""
        listed = document.get(kind)
        return [item if isinstance(item, dict) else {} for item in listed] if isinstance(listed, list) else []

    @staticmethod
    def resolve(uris: list[object], path: str) -> tuple[str, ...]:
        """The package paths of the files that the URIs of a glTF file at a package path name, each once."""
        files = [uri for uri in uris if isinstance(uri, str) and GltfReferences.SCHEME.match(uri) is None]
        folder = posixpath.dirname(path)
        return tuple(dict.fromkeys(posixpath.normpath(posixpath.join(folder, urllib.parse.unquote(uri))) for uri in files))
