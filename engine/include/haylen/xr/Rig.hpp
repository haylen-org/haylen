#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/Session.hpp"

namespace haylen::xr {

// Carries the space of an XR session through the world of the app, so the person moves through a world larger than the room: the place in the world of the floor of that space, its turn about the vertical axis and a lift that raises the eyes to the height the app wants, such as a seated person who plays standing. A camera that takes `getOrigin` and `getRotation` as its position and rotation draws the session from where the rig stands, and every view, source of input and layer follows it. The rig turns in steps or smoothly around the head of the person, moves the person along the floor where the head looks, teleports the feet of the person to a point, recenters and calibrates the height, and darkens the edges of the views while the person moves without moving their body, which `getVignette` gives a camera through its vignette. Under reduced motion it turns only in steps and its vignette takes its whole strength at once. Every method runs on the frame thread, those that take a session throw `std::logic_error` for a session that drew no frame yet, whose head the rig does not know, and those that take the seconds of a frame throw `std::invalid_argument` for seconds below 0.
class Rig final {
  public:
    // How the rig turns while the app steers it: in steps of `snapAngle`, which spares the person the sight of the world turning, or smoothly at `turnSpeed`.
    enum class Turning : std::uint8_t {
        Snap,
        Smooth,
    };

    // How the person plays: standing, whose eyes stay where the floor of a session with a floor puts them, or seated, whose eyes rise to the height of the eyes of the app.
    enum class Posture : std::uint8_t {
        Standing,
        Seated,
    };

    // How the rig moves: the turning, the angle of a step in radians, the speed of a smooth turn in radians per second, the speed of a smooth move in meters per second, the height of the eyes in meters above the floor of the rig that a calibration and a seated posture give the head, and the strength of the vignette while the person moves smoothly at full speed, from 0 for none to 1 for black edges.
    struct Options {
        Turning turning = Turning::Snap;
        float snapAngle = math::Math::kPi / 6.0F;
        float turnSpeed = math::Math::kHalfPi;
        float moveSpeed = 2.0F;
        float eyeHeight = 1.6F;
        float vignetteStrength = 0.6F;

        // Throws `std::invalid_argument` with a sentence that names the option for a step angle or a speed that is not above 0, a height of the eyes below 0 and a strength of the vignette outside 0 to 1.
        void check() const;
    };

    // How far a stick goes before a turn in steps turns once, and how far back it comes before the next step.
    static constexpr float kSnapPress = 0.7F;
    static constexpr float kSnapRelease = 0.3F;

    // The share of its strength that the vignette gains or loses in a second as the motion starts and stops.
    static constexpr float kVignetteSpeed = 4.0F;

    Rig() = default;

    // Throws what `Options::check` throws.
    explicit Rig(const Options& value);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Throws what `Options::check` throws.
    void setOptions(const Options& value);

    // The place in the world of the floor of the space of the session.
    [[nodiscard]] math::Vec3 getPosition() const noexcept {
        return position;
    }

    // Every place, angle and stick that the rig takes is a finite number, and the setters and the methods that steer throw `std::invalid_argument` for any other before the rig changes.
    void setPosition(math::Vec3 value);

    // The turn of the space of the session about the vertical axis of the world, in radians.
    [[nodiscard]] float getYaw() const noexcept {
        return yaw;
    }

    void setYaw(float value);

    // The lift of the space of the session above the floor of the rig in meters, which a calibration and a seated posture set.
    [[nodiscard]] float getHeightOffset() const noexcept {
        return heightOffset;
    }

    void setHeightOffset(float value);

    // Whether the person asked the system for reduced motion, which the app hands the rig from the accessibility settings.
    [[nodiscard]] bool isReducedMotion() const noexcept {
        return reducedMotion;
    }

    void setReducedMotion(bool value) noexcept {
        reducedMotion = value;
    }

    // Where the origin of the space of the session lies in the world and how it turns, which a camera that draws the session takes.
    [[nodiscard]] math::Vec3 getOrigin() const noexcept;
    [[nodiscard]] math::Quat getRotation() const noexcept;

    // Places a pose of the space of the session in the world.
    [[nodiscard]] Session::Pose toWorld(const Session::Pose& pose) const noexcept;

    // Where the head of the person is in the world, empty before the session drew its first frame.
    [[nodiscard]] std::optional<Session::Pose> getViewerPose(const Session& session) const noexcept;

    // Turns the rig about the vertical axis through the head of the person by the angle in radians, positive to the left, so the head stays where it is.
    void turn(const Session& session, float angle);

    // Turns the rig as the person steers it with a stick, from -1 to the left to 1 to the right, over the seconds of the frame: a step once the stick goes past `kSnapPress` and again only after it came back within `kSnapRelease`, or smoothly in proportion to the stick.
    void updateTurn(const Session& session, float axis, float seconds);

    // Moves the rig along the floor as the person steers it with a stick over the seconds of the frame, `y` toward where the head looks and `x` to its right, at `moveSpeed` for a stick pushed all the way.
    void move(const Session& session, math::Vec2 axis, float seconds);

    // Moves the rig so the feet of the person stand on the point, and turns it about the head first so the head looks along the yaw when the app names one.
    void teleport(const Session& session, math::Vec3 point, std::optional<float> facing = std::nullopt);

    // Puts the feet of the person on the point and the head looking along the yaw, with the eyes of a standing person where the floor of the session puts them, or at the height of the eyes for a seated person and for a session without a floor.
    void recenter(const Session& session, math::Vec3 point, float facing, Posture posture);

    // Lifts the space of the session so the head of the person is at the height of the eyes above the floor of the rig.
    void calibrateHeight(const Session& session);

    // Eases the vignette toward the motion that the turns and moves of the frame made, and starts the motion of the next frame, once in every frame after the app steered the rig.
    void update(float seconds);

    // How strongly the views darken toward their edges now, from 0 to 1.
    [[nodiscard]] float getVignette() const noexcept {
        return vignette;
    }

  private:
    [[nodiscard]] Session::Pose requireViewer(const Session& session) const;
    [[nodiscard]] static float getHeadYaw(const math::Quat& orientation) noexcept;
    [[nodiscard]] static bool hasFloor(Session::Space space) noexcept;
    static void checkSeconds(float seconds);
    static void checkFinite(std::string_view name, math::Vec3 value);

    // How much of the look of a head points up or down once its heading comes from the top of the head, about 78 degrees off the horizon.
    static constexpr float kSteepLook = 0.98F;

    Options options;
    math::Vec3 position;
    float yaw = 0.0F;
    float heightOffset = 0.0F;
    bool reducedMotion = false;
    bool snapArmed = true;
    float motion = 0.0F;
    float vignette = 0.0F;
};

} // namespace haylen::xr

namespace haylen::core {

template <> struct EnumNames<haylen::xr::Rig::Turning> : EnumTable<haylen::xr::Rig::Turning> {
    static constexpr std::array<Entry, 2> kNames{{{"snap", Value::Snap}, {"smooth", Value::Smooth}}};
};

template <> struct EnumNames<haylen::xr::Rig::Posture> : EnumTable<haylen::xr::Rig::Posture> {
    static constexpr std::array<Entry, 2> kNames{{{"standing", Value::Standing}, {"seated", Value::Seated}}};
};

} // namespace haylen::core
