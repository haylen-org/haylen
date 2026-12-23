#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include "haylen/3d/gltf/Document.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Vec4.hpp"
#include "model/GltfRepacker.hpp"
#include "model/LightmapCopies.hpp"
#include "model/LightmapPages.hpp"

namespace haylen::tools::model {

// Writes the lightmaps of a bake into a glTF file through the extension `HAYLEN_lightmap`: the pages as images that the materials name, the coordinates of the lightmaps as the second set of the meshes, and the place of each copy in its page on its node. The lights that the pages hold leave their nodes, and the extension names them. A reader without the extension draws the file with its own materials.
class LightmapFile final {
  public:
    // The bytes of the PNG of a page, whose light is RGBM up to the range, as `MeshTools3D::encodeLightmap` writes it.
    struct Page {
        std::vector<std::uint8_t> image{};
        float range = 1.0F;
    };

    // The nodes among those of the copies take their pages and places from the layout, in the same order.
    struct Content {
        std::span<const LightmapCopies::Mesh> meshes{};
        std::span<const LightmapCopies::Node> nodes{};
        const LightmapPages::Layout& layout;
        std::span<const Page> pages{};

        // The nodes whose lights the pages hold.
        std::span<const std::size_t> lights{};
    };

    // Takes the document that the reader made of the file and the JSON of the file, and returns the file with the lightmaps. The materials that draw on several pages, or on a page and on a mesh without one, become a material for each, and the animations of a material move all of them.
    [[nodiscard]] static GltfRepacker::File write(const gltf::Document& document, core::Json json, const Content& content);

  private:
    using Owner = std::pair<std::optional<std::size_t>, std::size_t>;

    LightmapFile(const gltf::Document& source, core::Json json, const Content& bake);

    void addPages();
    void collectOutside();
    void addMeshes();
    void addPlaces();
    void moveLights();
    void copyAnimations();

    // Gives the primitives of a mesh, in every variant, the materials of a page.
    void setMaterials(core::Json& mesh, std::size_t page);
    void setMaterial(core::Json& owner, std::size_t page);

    // The material that draws like the material of the file, or like the default one, with the light of a page.
    [[nodiscard]] std::size_t getMaterial(std::optional<std::size_t> material, std::size_t page);
    [[nodiscard]] math::Vec4 getPlace(std::size_t node, std::size_t copy) const;

    const gltf::Document& document;
    const Content& content;
    GltfRepacker repacker;
    std::set<std::size_t> written;

    // The meshes and the materials that something without a lightmap still draws, which stay as they are.
    std::set<std::size_t> outsideMeshes;
    std::set<std::size_t> outsideMaterials;

    // The texture of each page, the mesh of each mesh and page, and the material of each material and page.
    std::vector<std::size_t> textures;
    std::map<std::pair<std::size_t, std::size_t>, std::size_t> meshes;
    std::map<Owner, std::size_t> materials;
    std::set<std::size_t> takenMaterials;
};

} // namespace haylen::tools::model
