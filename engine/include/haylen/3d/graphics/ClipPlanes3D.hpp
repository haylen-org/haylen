#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The clip planes that cut a draw, gathered from everything that clips it, such as its camera and its material. Each owner adds its planes with its mode, and a point stays only where every owner keeps it. A plane keeps the points on its front side, where `dot(normal, p) >= distance`.
class ClipPlanes3D final {
  public:
    // Whether the planes of one owner cut a point that lies behind any of them, `Union`, which leaves a slice or a box of a model, or only a point that lies behind all of them, `Intersection`, which cuts a corner away.
    enum class Mode : std::uint8_t {
        Union,
        Intersection,
    };

    // What the planes do to everything inside a sphere: they keep it whole, cut it away or cross it.
    enum class Side : std::uint8_t {
        Kept,
        Cut,
        Crossed,
    };

    // The most planes that cut one draw, those of all its owners together.
    static constexpr std::size_t kMaxPlanes = 8;

    // Throws `std::invalid_argument` for more planes than `kMaxPlanes`, and for a plane whose distance is not finite or whose normal has no length of one.
    static void check(std::span<const math::Plane3D> values);

    // Adds the planes of an owner. Throws `std::invalid_argument` when the planes of all owners pass `kMaxPlanes`.
    void add(std::span<const math::Plane3D> values, Mode mode);

    [[nodiscard]] bool empty() const noexcept {
        return count == 0;
    }

    [[nodiscard]] std::span<const math::Plane3D> getPlanes() const noexcept {
        return std::span(planes).first(count);
    }

    // The planes stand in sets, one for each plane of a union and one for all the planes of an intersection. A draw keeps a point that every set keeps, and a set keeps a point in front of any of its planes. The bit of a plane is set where its set ends.
    [[nodiscard]] std::uint32_t getSetEnds() const noexcept {
        return ends;
    }

    // The planes that cut the cap of one of these planes, the face that closes its cut. The cap shows where every other set keeps it, and in an intersection only where the point also lies behind the other planes of its set, since the body goes on in front of them.
    [[nodiscard]] ClipPlanes3D getCapPlanes(std::size_t capped) const;

    [[nodiscard]] Side classify(const math::Sphere3D& sphere) const noexcept;
    [[nodiscard]] bool keeps(math::Vec3 point) const noexcept {
        return classify({point, 0.0F}) != Side::Cut;
    }

    // The least distance along the ray from `from` on at which the planes keep its point, `from` itself where they keep that one, or infinity for a ray whose rest they cut away.
    [[nodiscard]] float findKept(const math::Ray3D& ray, float from) const noexcept;

  private:
    [[nodiscard]] static float findFront(const math::Plane3D& plane, const math::Ray3D& ray, float from) noexcept;

    std::array<math::Plane3D, kMaxPlanes> planes{};
    std::size_t count = 0;
    std::uint32_t ends = 0;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::ClipPlanes3D::Mode> : EnumTable<haylen::graphics3d::ClipPlanes3D::Mode> {
    static constexpr std::array<Entry, 2> kNames{{{"union", Value::Union}, {"intersection", Value::Intersection}}};
};

template <> struct EnumNames<haylen::graphics3d::ClipPlanes3D::Side> : EnumTable<haylen::graphics3d::ClipPlanes3D::Side> {
    static constexpr std::array<Entry, 3> kNames{{{"kept", Value::Kept}, {"cut", Value::Cut}, {"crossed", Value::Crossed}}};
};

} // namespace haylen::core
