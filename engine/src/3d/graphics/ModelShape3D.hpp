#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Joins the meshes that a model shows into one, where its nodes, its skeleton and its morph targets have them now, as the bakers that turn a whole model into something simpler need. It starts at rest, and whoever plays a clip moves the nodes and the pose before each join.
class ModelShape3D final {
  public:
    // The state of a node: its transform relative to its parent, its morph weights, whether it shows, its matrix in the space of the model and whether it and every node above it show.
    struct NodeState {
        math::Transform3D transform{};
        std::vector<float> weights{};
        bool visible = true;
        math::Mat4 matrix{};
        bool shown = true;
    };

    // Takes the meshes at and under the node of the name, with the place of that node at rest as the origin, or the whole scene that the file shows for an empty name. The model outlives the shape. Throws `std::invalid_argument` with a sentence that names the file for a name that no node or several nodes of the model have and for a node or a model without a mesh.
    ModelShape3D(const ModelData3D& source, std::string_view node);

    // The vertices that the joined mesh holds.
    [[nodiscard]] std::size_t getVertexCount() const noexcept;

    [[nodiscard]] NodeState& getState(std::size_t node) noexcept {
        return states[node];
    }

    // The pose of the skeleton of the model, or none for a model without one, whose matrices whoever moves it computes.
    [[nodiscard]] std::optional<animation3d::Pose3D>& getPose() noexcept {
        return pose;
    }

    // Puts every node and the pose at rest.
    void rest();

    // Places every node by the transforms of the states.
    void placeAll();

    // Joins the parts where the nodes and the pose have them now, with their tangents when asked for. The joined mesh keeps the count and the order of its vertices from one join to the next, so a part that a node hides shrinks to one point, whose triangles draw nothing.
    [[nodiscard]] MeshData3D join(bool tangents) const;

    // The material of each slot of the joined mesh by its place among the materials of the model, or none for the default material of glTF. The triangles of one material draw through one slot, which costs one draw.
    [[nodiscard]] const std::vector<std::optional<std::size_t>>& getMaterials() const noexcept {
        return materials;
    }

  private:
    // A mesh that a node shows, or one of its copies by its matrix in the space of the node.
    struct Part {
        std::size_t node = 0;
        std::size_t mesh = 0;
        std::optional<math::Mat4> copy{};
    };

    void collectParts(std::size_t node);
    void placeSlots();
    void place(std::size_t node, const math::Mat4& parent, bool shown);
    [[nodiscard]] MeshData3D posePart(const Part& part, bool tangents) const;

    const ModelData3D& model;
    std::vector<Part> parts;
    std::vector<std::optional<std::size_t>> materials;

    // The slot of the joined mesh for each slot of a mesh of the model, by the place of the mesh.
    std::map<std::size_t, std::vector<std::uint32_t>> slotsOfMeshes;
    std::vector<NodeState> states;
    std::optional<animation3d::Pose3D> pose;
    math::Vec3 origin{};
};

} // namespace haylen::graphics3d
