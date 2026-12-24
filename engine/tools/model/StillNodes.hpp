#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::tools::model {

// The nodes of the scene that a glTF file shows which stand still while the app runs, so light may bake into them, with their places in the scene. A node moves with everything under it when an animation of the file changes it, a skin bends it, it is a bone, physics simulates it, the file hides it or the app names it as one that it moves.
class StillNodes final {
  public:
    // Takes the names of the nodes that the app moves. Throws `std::invalid_argument` for a name that no node or several nodes have.
    StillNodes(const gltf::GltfDocument3D& document, const graphics3d::ModelData3D& model, std::span<const std::string> moving);

    [[nodiscard]] bool isStill(std::size_t node) const noexcept {
        return still[node];
    }

    // The place in the scene of a node that stands still.
    [[nodiscard]] const math::Mat4& getMatrix(std::size_t node) const noexcept {
        return matrices[node];
    }

    // Whether an animation of the file changes the light of the place among those of the file, such as its intensity.
    [[nodiscard]] bool changesLight(std::size_t light) const noexcept {
        return changing[light];
    }

  private:
    void collectMoving(const gltf::GltfDocument3D& document);
    void visit(const graphics3d::ModelData3D& model, std::size_t node, const math::Mat4& parent);

    // The number that follows the prefix in a JSON pointer, or nothing for a pointer to something else.
    [[nodiscard]] static std::optional<std::size_t> findPlace(std::string_view pointer, std::string_view prefix) noexcept;

    std::vector<math::Mat4> matrices;
    std::vector<bool> still;
    std::vector<bool> moves;
    std::vector<bool> changing;
};

} // namespace haylen::tools::model
