#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/GltfTexturePrograms3D.hpp"
#include "3d/procedural/TexturePicture3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfMaterial3D.hpp"
#include "haylen/core/Json.hpp"
#include "model/ShaderGraphBuilder.hpp"

namespace haylen::tools::model {

// Turns the procedural graphs that the textures of a material of glTF name into the material graph of a surface shader, which the build compiles as it compiles the graphs of the content, and names its package in the extension `HAYLEN_material_shader` of the material. A graph that no shader computes stays a texture that the engine paints as the model loads, and a material with a part that no material graph draws stays as it is.
class MaterialShaderWriter final {
  public:
    // What became of a material that reads procedural graphs: whether it takes a surface shader, why it stayed whole as it was, and the graphs of its slots that the engine still paints, each with the reason.
    struct Material {
        // The name of a slot of the material, such as `base color`, with the graph that it shows.
        struct Painted {
            std::string slot;
            std::string graph;
            std::string reason;
        };

        std::size_t material = 0;
        bool isCompiled = false;
        std::string kept{};
        std::vector<Painted> painted{};
    };

    // Writes the graphs beside the file that the preparation writes, whose JSON names their packages, such as `ship.glb.material-0.materialgraph` for the first material of `ship.glb`.
    [[nodiscard]] static std::vector<Material> write(core::Json& json, const gltf::GltfDocument3D& document, const std::filesystem::path& output);

  private:
    using Value = ShaderGraphBuilder::Value;
    using Sampling = procedural3d::TexturePicture3D::Sampling;

    // The graph so far with the textures and the samplers that its images add to the file. A copy of it takes a procedural graph, so one that fails leaves nothing behind.
    struct Draft {
        ShaderGraphBuilder builder{};
        core::Json textures = core::Json::array();
        core::Json samplers = core::Json::array();
    };

    MaterialShaderWriter(core::Json& target, const gltf::GltfDocument3D& source, graphics3d::GltfTexturePrograms3D& compiled, std::size_t place);

    [[nodiscard]] Material write(const std::filesystem::path& output);
    [[nodiscard]] static bool readsGraph(const core::Json& value);
    [[nodiscard]] static std::string readReason(const std::invalid_argument& failure);

    // Why no material graph draws the material, or nothing for one that a graph draws.
    [[nodiscard]] std::string findReason() const;
    [[nodiscard]] std::string findLayer() const;
    [[nodiscard]] static bool pointsAt(const core::Json& value, std::string_view material);

    void writeSurface();
    [[nodiscard]] Value readSlot(const std::optional<gltf::GltfMaterial3D::TextureInfo>& info, core::Json link, bool isColor, std::string_view slot);
    [[nodiscard]] std::optional<Value> writeGraph(const gltf::GltfMaterial3D::TextureInfo& info, std::string_view slot);

    // The texture of a slot under the name of its parameter, which throws `std::invalid_argument` for one more than a material graph reads.
    [[nodiscard]] std::string addTexture(core::Json link, bool isColor);

    // The parameter of an image that a node of a graph reads, through a texture of its own whose sampler follows the node.
    [[nodiscard]] std::string addImage(Draft& draft, std::size_t texture, const Sampling& sampling, bool hasLevels) const;
    [[nodiscard]] static int getWrap(procedural3d::TexturePicture3D::Edge edge) noexcept;

    // The place of an item in a list of the file followed by the items that the draft adds to it, which gains one that neither holds.
    [[nodiscard]] static std::size_t place(const core::Json& held, core::Json& added, core::Json item);

    core::Json& json;
    const gltf::GltfDocument3D& document;
    const gltf::GltfMaterial3D& material;
    graphics3d::GltfTexturePrograms3D& programs;
    Draft made{};
    Material result{};
};

} // namespace haylen::tools::model
