#pragma once

#include <compare>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "3d/procedural/TextureGraph3D.hpp"
#include "3d/procedural/TextureGraphParser3D.hpp"
#include "3d/procedural/TextureProgram3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfMaterial3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::graphics3d {

// The procedural graphs of `KHR_texture_procedurals` that the textures of a glTF document name, compiled once for each output into the program that paints it or that a material graph writes again.
class GltfTexturePrograms3D final {
  public:
    using Program = procedural3d::TextureProgram3D;

    // An output of a graph, or its only output for an empty name.
    struct Output {
        std::size_t graph = 0;
        std::string name{};

        friend auto operator<=>(const Output&, const Output&) = default;
    };

    explicit GltfTexturePrograms3D(const gltf::GltfDocument3D& document);

    // The place of the graph that a texture of a material names, or nothing for a texture without one.
    [[nodiscard]] static std::optional<std::size_t> findGraph(const gltf::GltfMaterial3D::TextureInfo& info);

    // The output of its graph that a texture shows, and the program of an output, which lives as long as this object. They throw `std::invalid_argument` for a graph that no texture shows, with a sentence that continues the name of the graph.
    [[nodiscard]] Output readOutput(const gltf::GltfMaterial3D::TextureInfo& info);
    [[nodiscard]] const Program& compile(const Output& output);

    // The place of a graph and its name, or the place alone for a graph without one.
    [[nodiscard]] std::string describe(std::size_t graph) const;

  private:
    static constexpr const char* kExtension = "KHR_texture_procedurals";

    [[nodiscard]] const procedural3d::TextureGraph3D& readGraph(std::size_t graph);

    core::Json extension{};
    std::optional<std::vector<procedural3d::TextureGraphParser3D::Definition>> definitions{};
    std::map<std::size_t, procedural3d::TextureGraph3D> graphs{};
    std::map<Output, Program> programs{};
};

} // namespace haylen::graphics3d
