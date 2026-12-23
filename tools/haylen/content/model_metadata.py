import json
from collections.abc import Mapping
from dataclasses import dataclass
from pathlib import Path

from haylen.content.gltf_references import GltfReferences


@dataclass(frozen=True)
class ModelMetadata:
    """Where a model came from, under which license and by whom, which a converted GLB file keeps in the packet of metadata of `KHR_xmp_json_ld` that its asset names, in the terms of Dublin Core, as the model tool keeps them in the models that it prepares."""

    EXTENSION = "KHR_xmp_json_ld"
    DUBLIN_CORE = "http://purl.org/dc/elements/1.1/"
    RDF = "http://www.w3.org/1999/02/22-rdf-syntax-ns#"

    # The path of the model in the app, which names where a model came from that nothing else names.
    path: str
    source: str | None = None
    license: str | None = None
    author: str | None = None

    @property
    def is_given(self) -> bool:
        """Whether the person named a term, which a model that needs no conversion then takes too."""
        return any((self.source, self.license, self.author))

    def write(self, glb: Path, original: Mapping[str, object]) -> None:
        """Writes the terms into the packet of the asset of a GLB file, with what the document of the glTF file that it came from, `original`, holds in its own packet and in its asset, which the terms that the person named win over."""
        data = glb.read_bytes()
        size = GltfReferences.HEADER.size
        magic, version, _, length, kind = GltfReferences.HEADER.unpack_from(data)
        document = json.loads(data[size : size + length])
        packets = document.setdefault("extensions", {}).setdefault(ModelMetadata.EXTENSION, {}).setdefault("packets", [])
        named = document["asset"].setdefault("extensions", {}).setdefault(ModelMetadata.EXTENSION, {})
        if "packet" not in named:
            named["packet"] = len(packets)
            packets.append({})
        packets[named["packet"]] = self.packet(original)
        document["extensionsUsed"] = sorted({*document.get("extensionsUsed", []), ModelMetadata.EXTENSION})

        text = json.dumps(document, ensure_ascii=False, separators=(",", ":")).encode()
        text += b" " * (-len(text) % 4)
        rest = data[size + length :]
        glb.write_bytes(GltfReferences.HEADER.pack(magic, version, size + len(text) + len(rest), len(text), kind) + text + rest)

    def packet(self, original: Mapping[str, object]) -> dict[str, object]:
        """The packet of a converted model: the one of the file that it came from, with the terms of the conversion over it, and what the asset of that file names, as exporters write it, for the terms that are still missing."""
        packet = ModelMetadata.packet_of(original)
        context = packet.setdefault("@context", {})
        if not isinstance(context, dict):
            return packet
        asset = original.get("asset")
        asset = asset if isinstance(asset, dict) else {}
        extras = asset.get("extras")
        extras = extras if isinstance(extras, dict) else {}
        context.setdefault("dc", ModelMetadata.DUBLIN_CORE)
        if self.source or "dc:source" not in packet:
            packet["dc:source"] = self.source or extras.get("source") or self.path

        rights = self.license or extras.get("license") or asset.get("copyright")
        if rights and (self.license or "dc:rights" not in packet):
            context.setdefault("rdf", ModelMetadata.RDF)
            packet["dc:rights"] = {"@type": "rdf:Alt", "rdf:_1": {"@language": "x-default", "@value": rights}}
        author = self.author or extras.get("author")
        if author and (self.author or "dc:creator" not in packet):
            packet["dc:creator"] = {"@list": [author]}
        return packet

    @staticmethod
    def packet_of(document: Mapping[str, object]) -> dict[str, object]:
        """A copy of the packet that the asset of a glTF document names, or an empty one for a document without it."""
        try:
            index = document["asset"]["extensions"][ModelMetadata.EXTENSION]["packet"]
            packet = document["extensions"][ModelMetadata.EXTENSION]["packets"][index]
        except KeyError, IndexError, TypeError:
            return {}
        return json.loads(json.dumps(packet)) if isinstance(packet, dict) else {}
