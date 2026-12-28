#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfSkin3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::tools::model {

// Bends a skinned mesh at every joint of its skin, so what a mesh needs only where it bends, such as the rings of an elbow, tells itself apart from what its shape at rest can spare. A mesh without a skin has no poses.
class SkinPoses final {
  public:
    // The places and the normals of the vertices of a mesh in a pose.
    struct Pose {
        std::vector<math::Vec3> positions;
        std::vector<math::Vec3> normals;
    };

    // Reads the joints of the first skin that bends the mesh. Throws as `gltf::AccessorReader3D` does.
    SkinPoses(const gltf::GltfDocument3D& document, std::size_t mesh);

    // The poses of the vertices of the mesh, in any order and count that its preparation gave them.
    [[nodiscard]] std::vector<Pose> bend(const graphics3d::MeshData3D& mesh) const;

  private:
    // The turn of each joint against the one above it in radians, about that of an elbow of a person who walks. Each joint turns against the turn of the one above it, so a long tail winds and never rolls up.
    static constexpr float kTurn = 0.9F;

    // The place of each joint in the mesh at rest. A skin without inverse bind matrices holds every joint at the origin.
    [[nodiscard]] static std::vector<math::Vec3> readPivots(const gltf::GltfDocument3D& document, const gltf::GltfSkin3D& skin);

    // The matrices that bring each vertex from the shape at rest into a pose, one for each joint. A bone only twists around its own direction, so each pose turns around another axis.
    std::array<std::vector<math::Mat4>, 2> poses;
};

} // namespace haylen::tools::model
