#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "model/BakeScene.hpp"
#include "model/StillNodes.hpp"

namespace haylen::tools::model {

// Finds the boxes that the light probes and the reflection probes of a bake stand in: one around the whole scene, or one inside the walls of each room that the bake names by its node, along the axes of that node.
class ProbeRooms final {
  public:
    // A box of the scene with its middle, its rotation and its size along its own axes, the name of its node, empty for the whole scene, how far past its walls the light of its probes fades out in meters, nothing for the distances of the engine, and a clear place in it, away from what stands there, along its axes from its middle.
    struct Room {
        std::string name{};
        math::Vec3 center{};
        math::Quat rotation = math::Quat::identity();
        math::Vec3 size{};
        std::optional<float> blendDistance{};
        math::Vec3 eye{};
    };

    // Throws `std::invalid_argument` with a sentence that names the node for a name that no node or several nodes have, and for a node that moves, that holds no mesh or whose scale is 0 along an axis.
    [[nodiscard]] static std::vector<Room> find(const gltf::GltfDocument3D& document, const graphics3d::ModelData3D& model, const StillNodes& still, const BakeScene& scene, std::span<const std::string> names);

  private:
    // The least height of a box in meters, so a person who stands on a floor without a ceiling stands inside it, and the least size along any axis.
    static constexpr float kLeastHeight = 2.5F;
    static constexpr float kLeastSize = 0.1F;

    // About the thickness of a wall, so the light of a room goes over into that of the next one inside its doors and not in front of the wall between them.
    static constexpr float kRoomBlend = 0.25F;

    // The rays that look for the walls of a room, and the share of those that meet something on their way to a side of the box that end at the wall or before it, so the furniture in front of the wall does not move it.
    static constexpr std::uint32_t kWallRays = 4096;
    static constexpr std::size_t kWallShare = 75;

    // A ray that comes closer to a side of the box than this share of its way met that side.
    static constexpr float kSideShare = 0.999F;

    // The places along each axis of a box that an eye may take, the rays that tell how clear one is, and the distance in meters, and as a share of the shortest side of the box, that a clear one keeps.
    static constexpr int kPlaces = 5;
    static constexpr std::uint32_t kEyeRays = 128;
    static constexpr float kClearDistance = 0.25F;
    static constexpr float kClearShare = 0.1F;

    // A box along the axes of a rotation, by its lowest and highest corner along them.
    struct Frame {
        math::Quat rotation = math::Quat::identity();
        std::array<float, 3> low{};
        std::array<float, 3> high{};
    };

    [[nodiscard]] static Frame frameNode(const gltf::GltfDocument3D& document, const graphics3d::ModelData3D& model, const StillNodes& still, const std::string& name);

    // Grows a box around the meshes that stand still at a node and under it, whose space the matrix leads into.
    static void collect(const graphics3d::ModelData3D& model, const StillNodes& still, std::size_t node, const math::Mat4& toFrame, std::optional<Frame>& frame);
    static void grow(Frame& frame) noexcept;

    // Moves the sides of a box to the walls that the eye sees.
    static void fit(const BakeScene& scene, Frame& frame, const std::array<float, 3>& eye);
    [[nodiscard]] static std::array<float, 3> findEye(const BakeScene& scene, const Frame& frame);

    // The distance from a place to what stands nearest to it, 0 for a place inside a wall.
    [[nodiscard]] static float getClearance(const BakeScene& scene, math::Vec3 place);
    [[nodiscard]] static Room makeRoom(const std::string& name, const Frame& frame, const std::array<float, 3>& eye) noexcept;
    [[nodiscard]] static math::Vec3 toVector(const std::array<float, 3>& values) noexcept {
        return {values[0], values[1], values[2]};
    }
};

} // namespace haylen::tools::model
