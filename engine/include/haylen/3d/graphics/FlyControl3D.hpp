#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/3d/graphics/CameraControl3D.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::graphics3d {

// Flies a camera where it looks, as a free camera of an editor does, or walks it in the first person over the ground at its height, where only the look turns up and down.
class FlyControl3D final : public CameraControl3D {
  public:
    enum class Mode : std::uint8_t {
        Fly,
        FirstPerson,
    };

    // The speed in meters per second, how much faster the fast input goes, the radians that a point of rotation turns, the pitch limits in radians, the share of the speed that a step of zoom adds or takes away, and the seconds over which the speed and the look ease toward their goals.
    struct Options {
        Mode mode = Mode::Fly;
        float speed = 5.0F;
        float fastFactor = 3.0F;
        float rotateSpeed = 0.004F;
        float minPitch = -1.5F;
        float maxPitch = 1.5F;
        float zoomSpeed = 0.1F;
        float smoothing = 0.05F;
    };

    // Throws `std::invalid_argument` for pitch limits outside a right angle up or down or out of order, or speeds or smoothing that are not finite numbers of 0 or more.
    explicit FlyControl3D(const Options& options);

    void attach(const Camera3D& camera) override;
    void update(Camera3D& camera, const Input& input, float deltaTime) override;

    [[nodiscard]] float getSpeed() const noexcept {
        return options.speed;
    }
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

  private:
    Options options;
    math::Vec2 goalAngles{};
    math::Vec2 angles{};
    math::Vec3 velocity{};
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::FlyControl3D::Mode> {
    using Value = haylen::graphics3d::FlyControl3D::Mode;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"fly", Value::Fly}, {"firstPerson", Value::FirstPerson}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
