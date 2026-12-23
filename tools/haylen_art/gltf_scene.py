from haylen_art.gltf_builder import GltfBuilder
from haylen_art.srgb import Srgb


class GltfScene(GltfBuilder):
    """Builds the glTF file of a model from meshes of `MeshShape`, materials in colors of sRGB and named nodes."""

    def primitive(self, mesh: dict, material: int) -> dict:
        """Adds the accessors of a mesh and returns its primitive with the material, which other primitives may copy to share the accessors."""
        index_type = "unsignedShort" if len(mesh["positions"]) < 65536 else "unsignedInt"
        attributes = {
            "POSITION": self.accessor(mesh["positions"], "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER),
            "NORMAL": self.accessor(mesh["normals"], "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
            "TEXCOORD_0": self.accessor(mesh["uvs"], "float", "VEC2", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
        }
        indices = self.accessor(mesh["indices"], index_type, "SCALAR", target=GltfBuilder.ELEMENT_ARRAY_BUFFER)
        return {"attributes": attributes, "indices": indices, "material": material}

    def add_mesh(self, name: str, parts: list) -> int:
        """Adds a mesh of one primitive for each pair of a mesh and the index of its material."""
        return self.add("meshes", {"name": name, "primitives": [self.primitive(mesh, material) for mesh, material in parts]})

    def material(self, name: str, color: str, roughness: float, metallic: float = 0.0, **extra: object) -> int:
        """Adds a material of a color of sRGB, with an optional `texture`, `emissive` color of sRGB and `strength` of its glow."""
        pbr = {"baseColorFactor": [*Srgb.linear_factors(color), 1.0], "metallicFactor": metallic, "roughnessFactor": roughness}
        if "texture" in extra:
            pbr["baseColorTexture"] = {"index": extra["texture"]}
        material = {"name": name, "pbrMetallicRoughness": pbr}
        if "emissive" in extra:
            material["emissiveFactor"] = Srgb.linear_factors(str(extra["emissive"]))
        if "strength" in extra:
            material["extensions"] = {"KHR_materials_emissive_strength": {"emissiveStrength": extra["strength"]}}
            used = self.document.setdefault("extensionsUsed", [])
            if "KHR_materials_emissive_strength" not in used:
                used.append("KHR_materials_emissive_strength")
        return self.add("materials", material)

    def node(self, name: str, **fields: object) -> int:
        """Adds a node with its name and the fields of glTF that it takes."""
        return self.add("nodes", {"name": name, **fields})

    def adopt(self, parent: int, children: list) -> None:
        """Gives a node its children."""
        self.document["nodes"][parent]["children"] = children

    def scene(self, name: str, roots: list) -> None:
        """Adds the scene of the root nodes that the file shows."""
        self.add("scenes", {"name": name, "nodes": roots})
        self.document["scene"] = 0
