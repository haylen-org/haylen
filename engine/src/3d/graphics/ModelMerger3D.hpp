#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Joins the meshes of the nodes of a model that never move into few meshes, one draw each, as `ModelData3D::mergeStaticMeshes` describes. The second texture coordinates of a joined mesh hold the places of its parts in their light map.
class ModelMerger3D final {
  public:
    // The most vertices of a joined mesh, so its indices fit 16 bits and it covers a part of a large scene that the culling skips alone.
    static constexpr std::size_t kMaxVertices = 65535;

    static void merge(ModelData3D& model);

  private:
    // The parts that one joined mesh takes share the scene, the material, which is -1 for the default one, and the attributes of their vertices.
    struct Key {
        std::size_t scene = 0;
        std::int64_t material = -1;
        std::uint32_t attributes = 0;

        friend auto operator<=>(const Key&, const Key&) = default;
    };

    // A node whose mesh may join others, with its place in its scene.
    struct Candidate {
        std::size_t node = 0;
        std::size_t scene = 0;
        math::Mat4 transform{};
    };

    // The triangles of one submesh of a candidate, with the place of its middle along a curve that keeps near places together.
    struct Part {
        Key key{};
        MeshData3D data{};
        math::Mat4 transform{};
        math::Vec3 center{};
        std::uint32_t order = 0;
    };

    explicit ModelMerger3D(ModelData3D& data) noexcept : model(data) {}

    void findCandidates();
    void visit(std::size_t node, std::size_t scene, const math::Mat4& parent);
    [[nodiscard]] bool isMergeable(const ModelData3D::Node& node) const;
    [[nodiscard]] bool joinsLightMap(const ModelData3D::Node& node, const ModelData3D::Mesh& mesh) const;
    [[nodiscard]] Key makeKey(const Candidate& candidate, std::size_t submesh) const;
    void dropLoners();
    void takeParts();
    void dropMeshes();
    void sortParts();
    void addMerged(std::span<const Part> merged);
    [[nodiscard]] std::string makeName();
    [[nodiscard]] static std::uint32_t spreadBits(std::uint32_t value) noexcept;

    ModelData3D& model;
    std::vector<bool> animated;
    std::vector<bool> taken;
    std::vector<std::size_t> scenesOfNodes;
    std::vector<std::size_t> nodesOfMeshes;
    std::vector<Candidate> candidates;
    std::vector<Part> parts;
    std::size_t names = 0;
};

} // namespace haylen::graphics3d
