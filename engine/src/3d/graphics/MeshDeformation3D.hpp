#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "haylen/3d/animation/MorphTargets3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/DualQuat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The skin and the morph targets of a mesh packed into the texels of floats that the vertex stages of 3D read from the deformation image of the mesh, as `haylen/3d/deform3d.glsl` describes, with the bounds that its instances take in a pose: a sphere around the vertices of each joint and the farthest that each target moves a vertex.
class MeshDeformation3D final {
  public:
    struct Packed {
        Mesh3D::Deformation deformation{};
        std::vector<float> texels{};
        int rows = 0;
        std::vector<Mesh3D::JointBounds> jointBounds{};
        std::vector<float> morphReaches{};
    };

    // Packs the skin and the morph targets, either of which may be missing, of a mesh with the positions, and the positions themselves after them for `restPositions`, which a device that bends them in compute programs reads. The texels fill whole rows of `Mesh3D::kDeformationWidth` texels.
    [[nodiscard]] static Packed pack(const animation3d::SkinWeights3D* skin, const animation3d::MorphTargets3D* morphs, std::span<const math::Vec3> positions, bool restPositions);

    // Whether the 3D renderer bends the deformed instances that cast shadows once in a frame in the program `preskin3d` on a device, which needs compute programs and vertex stages that read the storage buffer of the records of the instances and the one of the bent positions.
    [[nodiscard]] static bool preskins(const gpu::Device::Capabilities& capabilities) noexcept {
        return capabilities.compute && capabilities.hasStorageBuffers() && capabilities.maxVertexStorageBuffers >= 2;
    }

    // The joints and weights of the data as a skin of 4 influences whose weights add up to one, of as many joints as the largest joint it names and those before it. Throws `std::invalid_argument` for a vertex whose weights add up to 0 and as `animation3d::SkinWeights3D` does.
    [[nodiscard]] static animation3d::SkinWeights3D readSkin(const MeshData3D& data);

    // The morph targets of the data, each keeping only the vertices it moves. Throws `std::invalid_argument` as `animation3d::MorphTargets3D` does.
    [[nodiscard]] static animation3d::MorphTargets3D readMorphs(const MeshData3D& data);

    // The dual quaternion of the rotation and the translation of the matrix of a joint, whose first three rows are the floats and whose axes have a length above 0, as the vertex stages bend by it.
    [[nodiscard]] static math::DualQuat readTurn(std::span<const float, animation3d::Skin3D::kRowFloats> rows) noexcept;

  private:
    static void packSkin(const animation3d::SkinWeights3D& skin, Packed& packed);
    static void packMorphs(const animation3d::MorphTargets3D& morphs, std::size_t first, Packed& packed);
    static void packPositions(std::span<const math::Vec3> positions, Packed& packed);
    static void boundJoints(const animation3d::SkinWeights3D& skin, std::span<const math::Vec3> positions, Packed& packed);
};

} // namespace haylen::graphics3d
