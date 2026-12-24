#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "model/GltfRepacker.hpp"
#include "model/LightmapCopies.hpp"
#include "model/LightmapPages.hpp"
#include "model/ProbeBaker.hpp"
#include "model/ProbeRooms.hpp"
#include "model/ShadowChannels.hpp"

namespace haylen::tools::model {

// Writes the lightmaps of a bake into a glTF file through the extension `HAYLEN_lightmap`: the pages as images that the materials name, the coordinates of the lightmaps as the second set of the meshes, and the place of each copy in its page on its node. The lights that the pages hold leave their nodes, and the extension names them. The light probes and the reflection probes of the rooms become nodes of the scene through `HAYLEN_light_probes` and `HAYLEN_reflection_probe`. A reader without the extensions draws the file with its own materials.
class LightmapFile final {
  public:
    // The bytes of the PNG images of a page: its light as RGBM up to the range, as `MeshTools3D::encodeLightmap` writes it, and the directions of the light and the shadow masks, empty for a bake without them.
    struct Page {
        std::vector<std::uint8_t> light{};
        float range = 1.0F;
        std::vector<std::uint8_t> directions{};
        std::vector<std::uint8_t> masks{};
    };

    // The nodes among those of the copies take their pages and places from the layout, in the same order.
    struct Content {
        std::span<const LightmapCopies::Mesh> meshes{};
        std::span<const LightmapCopies::Node> nodes{};
        const LightmapPages::Layout& layout;
        std::span<const Page> pages{};

        // The baked light of the rooms, each of which becomes a node of the scene.
        std::span<const ProbeBaker::Grid> grids{};
        std::span<const ProbeBaker::Reflection> reflections{};

        // The nodes whose lights the pages hold, and the mixed lights, whose nodes keep them.
        std::span<const std::size_t> lights{};
        std::span<const ShadowChannels::Light> mixed{};

        // Whether the materials read the pages through a cubic filter.
        bool bicubic = false;
    };

    // The file with the lightmaps, and the extensions that it no longer holds, since the bake could not follow what they name.
    struct Written {
        GltfRepacker::File file;
        std::vector<std::string> droppedExtensions{};
    };

    // Takes the document that the reader made of the file and the JSON of the file, and returns the file with the lightmaps. The materials that draw on several pages, or on a page and on a mesh without one, become a material for each, and the animations of a material move all of them.
    [[nodiscard]] static Written write(const gltf::GltfDocument3D& document, core::Json json, const Content& content);

  private:
    using Owner = std::pair<std::optional<std::size_t>, std::size_t>;

    LightmapFile(const gltf::GltfDocument3D& source, core::Json json, const Content& bake);

    void addPages();

    // Adds a PNG image with its texture and returns the texture as a material names it.
    [[nodiscard]] core::Json addTexture(const std::string& name, const std::vector<std::uint8_t>& image, std::size_t sampler);
    void collectOutside();
    void addMeshes();
    void addPlaces();
    void moveLights();
    void copyAnimations();
    void addGrids();
    [[nodiscard]] std::size_t addFloats(gltf::GltfAccessor3D::Type type, std::size_t count, const std::vector<float>& values);
    void addReflections();

    // Adds a node at the root of the scene that holds an extension in the middle of a room.
    void addRoom(std::string_view kind, const ProbeRooms::Room& room, std::string_view extension, core::Json value);

    // Adds a PNG image and returns its place among the images.
    [[nodiscard]] std::size_t addImage(const std::string& name, const std::vector<std::uint8_t>& image);
    [[nodiscard]] static core::Json toJson(math::Vec3 value);

    // Gives the primitives of a mesh, in every variant, the materials of a page.
    void setMaterials(core::Json& mesh, std::size_t page);
    void setMaterial(core::Json& owner, std::size_t page);

    // The material that draws like the material of the file, or like the default one, with the light of a page.
    [[nodiscard]] std::size_t getMaterial(std::optional<std::size_t> material, std::size_t page);
    [[nodiscard]] math::Vec4 getPlace(std::size_t node, std::size_t copy) const;

    const gltf::GltfDocument3D& document;
    const Content& content;
    GltfRepacker repacker;
    std::set<std::size_t> written;

    // The meshes and the materials that something without a lightmap still draws, which stay as they are.
    std::set<std::size_t> outsideMeshes;
    std::set<std::size_t> outsideMaterials;

    // What the extension of the materials of each page holds, the mesh of each mesh and page, and the material of each material and page.
    std::vector<core::Json> layers;
    std::map<std::pair<std::size_t, std::size_t>, std::size_t> meshes;
    std::map<Owner, std::size_t> materials;
    std::set<std::size_t> takenMaterials;
};

} // namespace haylen::tools::model
