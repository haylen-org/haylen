#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "haylen/2d/animation/BoneMask2D.hpp"
#include "haylen/animation/Event.hpp"
#include "haylen/animation/Interpolation.hpp"
#include "haylen/math/Easing.hpp"

namespace haylen::animation2d {

class Pose2D;

// One clip of a 2D skeleton: tracks of keys that turn, move and scale bones, color slots and swap their attachments, deform meshes, change the mix of inverse kinematics, key the targets of the tracks of plugins, reorder the slots, and named events. Rotations, moves and scales are relative to the rest pose.
class Clip2D final {
  public:
    // How a key moves toward the next one: holding its value until the next key, in a straight line eased by its easing, linear by default, or along a cubic Bézier curve.
    struct Curve {
        animation::Interpolation interpolation = animation::Interpolation::Linear;
        math::Easing::Type easing = math::Easing::Type::Linear;
        std::array<float, 4> bezier{};

        [[nodiscard]] float apply(float t) const noexcept;
    };

    struct Key {
        float time = 0.0F;
        std::array<float, 4> values{};
        Curve curve;
    };

    enum class Property : std::uint8_t {
        Rotate,
        Translate,
        Scale,
        Color,
        Attachment,
        Deform,
        IkMix,
        Channel,
    };

    // The keys of one property of one bone, slot, constraint or channel of the skeleton. Attachment keys keep their names, and deform keys their vertex offsets for one attachment.
    struct Track {
        Property property = Property::Rotate;
        std::size_t target = 0;
        std::vector<Key> keys;
        std::vector<std::string> names{};
        std::vector<std::vector<float>> offsets{};
        std::string attachment{};
    };

    struct DrawOrderKey {
        float time = 0.0F;
        std::vector<std::size_t> order{};
    };

    std::string name;
    float duration = 0.0F;
    std::vector<Track> tracks{};
    std::vector<DrawOrderKey> drawOrder{};

    // The events of the clip in order of time.
    std::vector<animation::Event> events{};

    // Poses a pose at a time of the clip, from 0 to its duration, mixed over its current state by the share `weight`, which each part takes times its share of the mask. Attachments and the draw order change only from a share of one half on. Throws `std::invalid_argument` for a mask of another skeleton than the pose.
    void sample(Pose2D& pose, float time, float weight, const BoneMask2D& mask = {}) const;

    // Adds the clip at a time over a pose as its difference from the rest pose of the skeleton, by the share `weight` and the shares of the mask, as an additive layer adds a wave over a walk: each bone turns by the turn of the clip and moves by its move times the share, and its scale grows by the scale of the clip raised to the share, where a mirrored axis flips from half the share on, while the deforms add their offsets and the mixes of inverse kinematics and the values of channels their differences from the rest. Colors, attachments, the bends of inverse kinematics and the draw order have no difference to add, so they stay with the clips under it. Throws `std::invalid_argument` for a mask of another skeleton than the pose.
    void sampleAdditive(Pose2D& pose, float time, float weight, const BoneMask2D& mask = {}) const;

  private:
    // Returns the key before the time and the eased share of the way to the next one, which is 0 before the first key and after the last.
    [[nodiscard]] static std::pair<std::size_t, float> locate(const std::vector<Key>& keys, float time) noexcept;
    [[nodiscard]] static float mixAngle(float from, float to, float alpha) noexcept;
    [[nodiscard]] static float getShare(const Track& track, const BoneMask2D& mask) noexcept;
    [[nodiscard]] static float growScale(float ratio, float share) noexcept;

    // Throws `std::invalid_argument` for a mask of another skeleton than the pose.
    void requireMask(const Pose2D& pose, const BoneMask2D& mask) const;
};

} // namespace haylen::animation2d
