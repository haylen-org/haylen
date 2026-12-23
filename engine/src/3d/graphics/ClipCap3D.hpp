#pragma once

#include <cstddef>

#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The cap that closes the cut of one clip plane through a body: a quad on the plane that covers the body, which the renderer draws only where the body is solid behind it.
class ClipCap3D final {
  public:
    // The steps of the sizes of the quads, each twice as wide as the one before it, from 2 meters on.
    static constexpr std::size_t kSizes = 20;

    // The cap of a plane among those that cut a body inside the sphere.
    ClipCap3D(const Material3D& surface, const ClipPlanes3D& planes, std::size_t index, const math::Sphere3D& body);

    // Whether the body reaches the plane where the other planes leave a part of the cap.
    [[nodiscard]] static bool closes(const ClipPlanes3D& planes, std::size_t index, const math::Sphere3D& body);

    // The quad of a size: it stands on the plane `x, y` from the origin on and faces `+z`, and its texture coordinates count its meters, `v` down the quad.
    [[nodiscard]] static MeshData3D makeQuad(std::size_t size);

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

    // The matrix of the quad, whose corner lies a whole number of meters from the origin along the plane, so the textures of all the caps of a plane join.
    [[nodiscard]] const math::Mat4& getTransform() const noexcept {
        return transform;
    }

    [[nodiscard]] std::size_t getSize() const noexcept {
        return size;
    }

    // Whether an eye at the point stands on the cut side of the plane, from where alone the cap shows.
    [[nodiscard]] bool facesPoint(math::Vec3 eye) const noexcept;

    // Whether parallel rays along the direction reach the plane from its cut side.
    [[nodiscard]] bool facesDirection(math::Vec3 direction) const noexcept;

  private:
    Material3D material;
    ClipPlanes3D plane;
    ClipPlanes3D cut;
    math::Mat4 transform;
    std::size_t size = 0;
};

} // namespace haylen::graphics3d
