#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::particles3d {

// A trail or ribbon that a moving point leaves behind, such as the streak of a sword, a comet or the wake of a car: the point drops a new point each time it moves past the minimum distance, each point fades over its lifetime, and the strip through the points narrows from its start width at the head to its end width at its tail and goes from its start color to its end color. The strip is a dynamic mesh that the trail surface shader of the engine turns toward the camera, or that lies across the alignment for a ribbon that keeps its plane, such as the marks of tires. The texture stretches once along the whole trail or tiles along its length. Its material is double sided, since its faces turn with the camera.
class Trail3D final {
  public:
    // Whether the strip faces the camera or lies across `alignment`.
    enum class Facing : std::uint8_t {
        Camera,
        Aligned,
    };

    // Whether the texture stretches once along the trail or repeats every `tileLength` meters.
    enum class TextureMode : std::uint8_t {
        Stretch,
        Tile,
    };

    struct Options {
        std::size_t maxPoints = 64;
        float lifetime = 1.0F;
        float minDistance = 0.1F;
        float startWidth = 0.2F;
        float endWidth = 0.0F;
        math::Color startColor{1.0F, 1.0F, 1.0F, 1.0F};
        math::Color endColor{1.0F, 1.0F, 1.0F, 0.0F};
        TextureMode textureMode = TextureMode::Stretch;
        float tileLength = 1.0F;
        Facing facing = Facing::Camera;
        math::Vec3 alignment{0.0F, 1.0F, 0.0F};
    };

    // The most points of one trail.
    static constexpr std::size_t kMaxPoints = 16384;

    // Makes the dynamic mesh of the strip on the device. Throws as `setOptions` does.
    Trail3D(graphics::Device& device, Options value);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Throws `std::invalid_argument` for fewer than 2 points or more than `kMaxPoints`, a count of points that differs from the one the trail was made with, numbers that are not finite, a lifetime or a tile length that is not above 0, a minimum distance or a width below 0 and an alignment without a direction.
    void setOptions(Options value);

    // Ages every point, removes the points whose life ended and moves the head of the trail to the point, which drops a new point once it moved past the minimum distance from the last one, as long as the trail emits. Throws `std::invalid_argument` for a time that is negative or not finite and a point that is not finite.
    void update(float deltaSeconds, math::Vec3 head);

    void clear() noexcept;

    // Writes the strip of the points into the mesh before the passes of the frame. Allocates nothing.
    void upload(graphics::Device& device);

    [[nodiscard]] const graphics3d::Mesh3D& getMesh() const noexcept {
        return mesh;
    }

    // The points from the head to the tail.
    [[nodiscard]] std::size_t getPointCount() const noexcept {
        return count;
    }

    // Whether the head drops new points, while the points it dropped keep fading.
    bool emitting = true;

  private:
    struct Point {
        math::Vec3 position{};
        float age = 0.0F;
    };

    static void validate(const Options& value);
    [[nodiscard]] static graphics3d::MeshData3D makeStrip(std::size_t points);
    [[nodiscard]] const Point& pointAt(std::size_t index) const noexcept;

    Options options;
    graphics3d::Mesh3D mesh;
    graphics3d::MeshData3D vertices;

    // The points in a ring from the newest, which the head moves, to the oldest.
    std::vector<Point> points;
    std::size_t newest = 0;
    std::size_t count = 0;
};

} // namespace haylen::particles3d

namespace haylen::core {

template <> struct EnumNames<haylen::particles3d::Trail3D::Facing> {
    using Value = haylen::particles3d::Trail3D::Facing;
    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"camera", Value::Camera}, {"aligned", Value::Aligned}}};
    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::particles3d::Trail3D::TextureMode> {
    using Value = haylen::particles3d::Trail3D::TextureMode;
    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"stretch", Value::Stretch}, {"tile", Value::Tile}}};
    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
