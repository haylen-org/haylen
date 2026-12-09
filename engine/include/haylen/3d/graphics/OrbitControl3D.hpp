#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/3d/graphics/CameraControl3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Box.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

// Turns a camera around a target at a distance, as a viewer of models and editors do. The orbit keeps the camera upright between its pitch limits, the arcball turns it freely around the target, the trackball does too and keeps turning after a flick until its inertia runs out, and the map drags the target over the ground with the first input and turns with the pan, as a map or a strategy view does.
class OrbitControl3D final : public CameraControl3D {
  public:
    enum class Mode : std::uint8_t {
        Orbit,
        Arcball,
        Trackball,
        Map,
    };

    // The target in meters, the box that the target never leaves, such as the stage of a scene that a pan must not lose, or none for a target that goes anywhere, the distance from it and its limits, the pitch limits of the orbit and the map in radians, the radians that a point of rotation turns, the share of the distance that a point of pan and a second of a move key take, the share of the distance that a step of zoom takes, how much faster the fast input goes, the seconds over which the camera eases toward its goal, and the seconds of the inertia of the trackball.
    struct Options {
        Mode mode = Mode::Orbit;
        math::Vec3 target{};
        std::optional<math::Box> targetBounds{};
        float distance = 5.0F;
        float minDistance = 0.1F;
        float maxDistance = 1000.0F;
        float minPitch = -1.5F;
        float maxPitch = 1.5F;
        float rotateSpeed = 0.005F;
        float panSpeed = 0.002F;
        float moveSpeed = 1.0F;
        float zoomSpeed = 0.1F;
        float fastFactor = 3.0F;
        float smoothing = 0.08F;
        float inertia = 0.6F;
    };

    // Throws `std::invalid_argument` for a target that is not finite, target bounds that are not a box of finite corners in order, distances that are not finite numbers above 0 in order, pitch limits outside a right angle up or down or out of order, or speeds, smoothing or inertia that are not finite numbers of 0 or more.
    explicit OrbitControl3D(const Options& options);

    void attach(const Camera3D& camera) override;
    void update(Camera3D& camera, const Input& input, float deltaTime) override;

    // The goal of the target and of the distance, which the camera eases toward, and setting them moves the goal.
    [[nodiscard]] math::Vec3 getTarget() const noexcept {
        return goalTarget;
    }
    void setTarget(math::Vec3 value);
    [[nodiscard]] float getDistance() const noexcept {
        return goalDistance;
    }
    void setDistance(float value);

    // The box that the target never leaves. A target set, panned, moved or followed outside the box stays at its nearest point inside it, as a distance stays within its limits, and new bounds take the target inside at once. Throws `std::invalid_argument` for a box whose corners are not finite or out of order.
    [[nodiscard]] const std::optional<math::Box>& getTargetBounds() const noexcept {
        return options.targetBounds;
    }
    void setTargetBounds(const std::optional<math::Box>& value);
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Eases the camera to the side of the target that a direction points to, looking back at the target, such as along an axis that the view gizmo shows, within the pitch limits of the orbit and the map. A direction straight up or down keeps the turn around the vertical. Throws `std::invalid_argument` for a direction that is not finite or has a length of 0.
    void lookFrom(math::Vec3 side);

  private:
    [[nodiscard]] bool isFree() const noexcept {
        return options.mode == Mode::Arcball || options.mode == Mode::Trackball;
    }

    static void checkTargetBounds(const std::optional<math::Box>& value);

    // Returns the point inside the target bounds nearest to the point.
    [[nodiscard]] math::Vec3 keepInBounds(math::Vec3 point) const noexcept;

    void turnFreely(math::Vec2 rotate);
    void place(Camera3D& camera) const;

    Options options;
    math::Vec3 goalTarget{};
    math::Vec3 target{};
    float goalDistance = 5.0F;
    float distance = 5.0F;
    math::Vec2 goalAngles{};
    math::Vec2 angles{};
    math::Quat goalTurn = math::Quat::identity();
    math::Quat turn = math::Quat::identity();
    math::Vec2 spin{};
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::OrbitControl3D::Mode> {
    using Value = haylen::graphics3d::OrbitControl3D::Mode;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"orbit", Value::Orbit}, {"arcball", Value::Arcball}, {"trackball", Value::Trackball}, {"map", Value::Map}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
