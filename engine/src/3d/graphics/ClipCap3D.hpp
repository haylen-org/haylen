#pragma once

#include <array>
#include <cstddef>
#include <span>

#include "haylen/3d/graphics/ClipGroups3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The cap that closes the cut of one clip plane through a body: a quad on the plane that covers the body, which the renderer draws only where the body is solid behind it.
class ClipCap3D final {
  public:
    // How far around its place the cap of a body without bounds reaches, in meters.
    static constexpr float kReach = 1000.0F;

    // The quad that covers a body: half its width in meters, and the texture coordinates of its middle, which count the meters from the origin of the frame of its pattern.
    struct Quad {
        math::Vec2 middle{};
        float reach = 0.0F;

        [[nodiscard]] bool operator==(const Quad&) const noexcept = default;
    };

    // The cap of a plane among those that cut a body inside the sphere, whose pattern stands still in the frame.
    ClipCap3D(const Material3D& surface, const ClipPlanes3D& planes, std::size_t index, const ClipGroups3D::Frame& frame, const math::Sphere3D& body);

    // Whether the body reaches the plane where the other planes leave a part of the cap.
    [[nodiscard]] static bool closes(const ClipPlanes3D& planes, std::size_t index, const math::Sphere3D& body);

    // The mesh of as many quads as `count`, each a submesh of its own on the plane `x, y` that faces `+z`, whose places and texture coordinates `placeQuads` writes for the first ones.
    [[nodiscard]] static MeshData3D makeQuads(std::size_t count);
    static void placeQuads(std::span<const Quad> quads, MeshData3D& data) noexcept;

    [[nodiscard]] const Material3D& getMaterial() const noexcept {
        return material;
    }

    // The plane of the cap alone, which cuts the faces that tell where the body is solid.
    [[nodiscard]] const ClipPlanes3D& getPlane() const noexcept {
        return plane;
    }

    // The planes that cut the quad.
    [[nodiscard]] const ClipPlanes3D& getCut() const noexcept {
        return cut;
    }

    [[nodiscard]] const Quad& getQuad() const noexcept {
        return quad;
    }

    // The matrix of the quad, and the one that lays its pattern where the frame held it in the last frame that drew.
    [[nodiscard]] const math::Mat4& getTransform() const noexcept {
        return transform;
    }
    [[nodiscard]] const math::Mat4& getPreviousTransform() const noexcept {
        return previousTransform;
    }

    // Whether an eye at the point stands on the cut side of the plane, from where alone the cap shows.
    [[nodiscard]] bool facesPoint(math::Vec3 eye) const noexcept;

    // Whether parallel rays along the direction reach the plane from its cut side.
    [[nodiscard]] bool facesDirection(math::Vec3 direction) const noexcept;

  private:
    // The corners of a quad in shares of its reach, counter-clockwise from the lower left.
    static constexpr std::array<math::Vec2, 4> kCorners{{{-1.0F, -1.0F}, {1.0F, -1.0F}, {1.0F, 1.0F}, {-1.0F, 1.0F}}};

    // The meters of an offset along an axis of the plane, without whole kilometers.
    [[nodiscard]] static float measure(const math::DVec3& offset, math::Vec3 axis) noexcept;

    // The matrix that brings what a frame holds from its placement of now to the one before.
    [[nodiscard]] static math::Mat4 getMove(const ClipGroups3D::Frame& frame);

    Material3D material;
    ClipPlanes3D plane;
    ClipPlanes3D cut;
    Quad quad;
    math::Mat4 transform;
    math::Mat4 previousTransform;
};

} // namespace haylen::graphics3d
