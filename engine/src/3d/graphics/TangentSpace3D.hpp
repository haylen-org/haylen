#pragma once

#include <cstddef>
#include <vector>

#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

struct SMikkTSpaceContext;

namespace haylen::graphics3d {

class MeshData3D;

// Computes tangents in the MikkTSpace convention, the one that normal maps are baked in, for each corner of the triangles of a mesh with positions, normals and first texture coordinates, with the handedness of the bitangent in `w`. A corner whose triangles have no area in the texture has no such tangent, so it takes a unit vector across its normal with a handedness of 1.
class TangentSpace3D final {
  public:
    [[nodiscard]] static std::vector<math::Vec4> compute(const MeshData3D& mesh);

  private:
    // The tangent that MikkTSpace starts every corner with, which stays where no triangle gives a direction.
    static constexpr math::Vec4 kStart{1.0F, 0.0F, 0.0F, -1.0F};

    // What the callbacks of MikkTSpace read and write through its context.
    struct Work {
        const MeshData3D* mesh = nullptr;
        std::vector<math::Vec4>* tangents = nullptr;
    };

    [[nodiscard]] static const Work& getWork(const SMikkTSpaceContext* context) noexcept;
    [[nodiscard]] static int getFaceCount(const SMikkTSpaceContext* context);
    [[nodiscard]] static int getCornerCount(const SMikkTSpaceContext* context, int face);
    static void getPosition(const SMikkTSpaceContext* context, float* position, int face, int corner);
    static void getNormal(const SMikkTSpaceContext* context, float* normal, int face, int corner);
    static void getUv(const SMikkTSpaceContext* context, float* uv, int face, int corner);
    // Whether a triangle covers an area of the texture, below which MikkTSpace takes no direction from it.
    [[nodiscard]] static bool hasTextureArea(const MeshData3D& mesh, std::size_t face);
    [[nodiscard]] static math::Vec3 turnAcross(math::Vec3 tangent, math::Vec3 normal) noexcept;
    [[nodiscard]] static math::Vec3 findAcross(math::Vec3 normal) noexcept;
    static void setTangent(const SMikkTSpaceContext* context, const float* tangent, float sign, int face, int corner);
};

} // namespace haylen::graphics3d
