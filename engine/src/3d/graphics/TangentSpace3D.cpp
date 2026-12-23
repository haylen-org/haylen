#include "3d/graphics/TangentSpace3D.hpp"

#include <mikktspace.h>

#include <cmath>
#include <new>

#include "haylen/3d/graphics/MeshData3D.hpp"

namespace haylen::graphics3d {

std::vector<math::Vec4> TangentSpace3D::compute(const MeshData3D& mesh) {
    std::vector<math::Vec4> tangents(mesh.getIndexCount());
    Work work{&mesh, &tangents};
    SMikkTSpaceInterface callbacks{};
    callbacks.m_getNumFaces = &getFaceCount;
    callbacks.m_getNumVerticesOfFace = &getCornerCount;
    callbacks.m_getPosition = &getPosition;
    callbacks.m_getNormal = &getNormal;
    callbacks.m_getTexCoord = &getUv;
    callbacks.m_setTSpaceBasic = &setTangent;
    const SMikkTSpaceContext context{&callbacks, &work};

    // MikkTSpace fails only when it cannot allocate the memory of its work.
    if (genTangSpaceDefault(&context) == 0) {
        throw std::bad_alloc();
    }

    // A tangent of length 0 or along the normal spans no plane for a normal map.
    for (std::size_t corner = 0; corner < tangents.size(); ++corner) {
        const math::Vec3 normal = mesh.normals[mesh.getCorner(corner)];
        const math::Vec3 tangent{tangents[corner].x, tangents[corner].y, tangents[corner].z};
        if (tangent.isZero() || math::Vec3::cross(tangent, normal).getLengthSquared() < 1e-6F * normal.getLengthSquared()) {
            const math::Vec3 across = findAcross(normal);
            tangents[corner] = {across.x, across.y, across.z, 1.0F};
        }
    }

    return tangents;
}

// The axis of the world farthest from the normal gives the most exact vector across it.
math::Vec3 TangentSpace3D::findAcross(math::Vec3 normal) noexcept {
    if (normal.isZero()) {
        return {1.0F, 0.0F, 0.0F};
    }

    const math::Vec3 size{std::abs(normal.x), std::abs(normal.y), std::abs(normal.z)};
    math::Vec3 axis{0.0F, 0.0F, 1.0F};
    if (size.x <= size.y && size.x <= size.z) {
        axis = {1.0F, 0.0F, 0.0F};
    } else if (size.y <= size.z) {
        axis = {0.0F, 1.0F, 0.0F};
    }

    return math::Vec3::cross(axis, normal).getNormalized();
}

const TangentSpace3D::Work& TangentSpace3D::getWork(const SMikkTSpaceContext* context) noexcept {
    return *static_cast<const Work*>(context->m_pUserData);
}

int TangentSpace3D::getFaceCount(const SMikkTSpaceContext* context) {
    return static_cast<int>(getWork(context).mesh->getIndexCount() / 3);
}

int TangentSpace3D::getCornerCount(const SMikkTSpaceContext*, int) {
    return 3;
}

void TangentSpace3D::getPosition(const SMikkTSpaceContext* context, float* position, int face, int corner) {
    const MeshData3D& mesh = *getWork(context).mesh;
    const math::Vec3 value = mesh.positions[mesh.getCorner(static_cast<std::size_t>(face * 3 + corner))];
    position[0] = value.x;
    position[1] = value.y;
    position[2] = value.z;
}

void TangentSpace3D::getNormal(const SMikkTSpaceContext* context, float* normal, int face, int corner) {
    const MeshData3D& mesh = *getWork(context).mesh;
    const math::Vec3 value = mesh.normals[mesh.getCorner(static_cast<std::size_t>(face * 3 + corner))];
    normal[0] = value.x;
    normal[1] = value.y;
    normal[2] = value.z;
}

// The second texture coordinate of glTF runs down the image while the normal textures that glTF reads take their y up the image, so MikkTSpace sees it turned up, which gives the handedness of the files that tools write.
void TangentSpace3D::getUv(const SMikkTSpaceContext* context, float* uv, int face, int corner) {
    const MeshData3D& mesh = *getWork(context).mesh;
    const math::Vec2 value = mesh.uv0[mesh.getCorner(static_cast<std::size_t>(face * 3 + corner))];
    uv[0] = value.x;
    uv[1] = 1.0F - value.y;
}

void TangentSpace3D::setTangent(const SMikkTSpaceContext* context, const float* tangent, float sign, int face, int corner) {
    (*getWork(context).tangents)[static_cast<std::size_t>(face * 3 + corner)] = {tangent[0], tangent[1], tangent[2], sign};
}

} // namespace haylen::graphics3d
