#include "3d/graphics/TangentSpace3D.hpp"

#include <mikktspace.h>

#include <cmath>
#include <cstddef>
#include <limits>
#include <new>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Vec2.hpp"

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

    // MikkTSpace leaves its start value, or a tangent of length 0, to a corner without a direction in the texture, while a normal map needs a tangent across the normal.
    for (std::size_t corner = 0; corner < tangents.size(); ++corner) {
        const math::Vec3 normal = mesh.normals[mesh.getCorner(corner)];
        math::Vec4& tangent = tangents[corner];
        const math::Vec3 direction{tangent.x, tangent.y, tangent.z};
        const math::Vec3 across = turnAcross(direction, normal);
        const bool undirected = direction.isZero() || (tangent == kStart && !hasTextureArea(mesh, corner / 3));
        tangent = {across.x, across.y, across.z, undirected ? 1.0F : tangent.w};
    }

    return tangents;
}

bool TangentSpace3D::hasTextureArea(const MeshData3D& mesh, std::size_t face) {
    const math::Vec2 origin = mesh.uv0[mesh.getCorner(face * 3)];
    const math::Vec2 first = mesh.uv0[mesh.getCorner(face * 3 + 1)] - origin;
    const math::Vec2 second = mesh.uv0[mesh.getCorner(face * 3 + 2)] - origin;
    return std::abs(first.x * second.y - first.y * second.x) > std::numeric_limits<float>::min();
}

// A tangent that lies across the normal stays as it is, and any other one turns into the plane across the normal by the shortest way. The square of a long normal passes what a float holds, and the tangent then holds numbers that are not finite.
math::Vec3 TangentSpace3D::turnAcross(math::Vec3 tangent, math::Vec3 normal) noexcept {
    const float size = normal.getLengthSquared();
    const float along = math::Vec3::dot(tangent, normal);
    if (!tangent.isZero() && along * along <= 1e-6F * size) {
        return tangent;
    }

    const math::Vec3 turned = size > 0.0F ? tangent - normal * (along / size) : tangent;
    return !turned.isFinite() || turned.getLengthSquared() < 1e-6F ? findAcross(normal) : turned.getNormalized();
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
