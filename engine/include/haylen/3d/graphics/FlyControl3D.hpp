#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/3d/graphics/CameraControl3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/DVec3.hpp"

namespace haylen::graphics3d {

// Flies a camera where it looks, as a free camera of an editor does, or walks it in the first person over the ground at its height, where only the look turns up and down, or flies it freely as a spacecraft does, turning and climbing along its own axes with a roll and no up.
class FlyControl3D final : public CameraControl3D {
  public:
    enum class Mode : std::uint8_t {
        Fly,
        FirstPerson,
        Free,
    };

    // The seconds over which the bob of a walk grows and fades with its pace.
    static constexpr float kBobSmoothing = 0.12F;

    // The speed in meters per second, how much faster the fast input goes, the radians that a point of rotation turns, the radians per second that `Free` rolls by, the pitch limits in radians, which `Free` has none of, the share of the speed that a step of zoom adds or takes away, the seconds over which the speed and the look ease toward their goals, and the bob of the head of a first person that walks, how far it rises and falls with every step and sways to the side of each foot in meters, 0 for a head that glides, and the length of a step in meters, which also follows a camera that the app moves, such as onto the character of its physics.
    struct Options {
        Mode mode = Mode::Fly;
        float speed = 5.0F;
        float fastFactor = 3.0F;
        float rotateSpeed = 0.004F;
        float rollSpeed = 1.5F;
        float minPitch = -1.5F;
        float maxPitch = 1.5F;
        float zoomSpeed = 0.1F;
        float smoothing = 0.05F;
        float bobHeight = 0.0F;
        float bobSway = 0.0F;
        float stepLength = 0.75F;
    };

    // Throws `std::invalid_argument` for pitch limits outside a right angle up or down or out of order, speeds, smoothing or a bob that are not finite numbers of 0 or more, or a step without a length.
    explicit FlyControl3D(const Options& options);

    void attach(const Camera3D& camera) override;
    void update(Camera3D& camera, const Input& input, float deltaTime) override;
    void shiftOrigin(const math::DVec3& offset) override;

    [[nodiscard]] float getSpeed() const noexcept {
        return options.speed;
    }
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // The position that the control moves the camera from, without its bob, so what else moves the camera in the frame, such as a shake or a transition, never moves the control. An app sets it to put the control where its physics moved a character, whose steps then bob too. Throws `std::invalid_argument` for a position that is not finite.
    [[nodiscard]] math::Vec3 getPosition() const noexcept {
        return position;
    }
    void setPosition(math::Vec3 value);

  private:
    // Turns the goal around the axes of the camera itself and eases the camera to it, or turns by the yaw around the vertical and the pitch within its limits.
    [[nodiscard]] math::Quat turnFreely(const Input& input, float blend, float deltaTime);
    [[nodiscard]] math::Quat turnUpright(const Input& input, float blend);

    // The bob of a walk over the distance that the position moved along the ground since the last update.
    [[nodiscard]] math::Vec3 makeBob(math::Vec3 right, bool still, float deltaTime);

    Options options;
    math::Vec2 goalAngles{};
    math::Vec2 angles{};
    math::Quat goalTurn = math::Quat::identity();
    math::Quat turn = math::Quat::identity();
    math::Vec3 velocity{};

    // The position without the bob, the position that the last bob walked to, the steps walked and how much of the bob shows.
    math::Vec3 position{};
    math::Vec3 walkedTo{};
    float steps = 0.0F;
    float strength = 0.0F;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::FlyControl3D::Mode> : EnumTable<haylen::graphics3d::FlyControl3D::Mode> {
    static constexpr std::array<Entry, 3> kNames{{{"fly", Value::Fly}, {"firstPerson", Value::FirstPerson}, {"free", Value::Free}}};
};

} // namespace haylen::core
