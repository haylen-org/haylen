#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

// The kind `lookAt`: turns a chain of bones, such as the spine, the neck and the head, so an axis of a source bone points at the target, each bone of the chain taking an even share of what is left of the turn, so the turn spreads from the first bone to the last. The source is the last bone of the chain for eyes or a head that look, or another bone below it for a hand that aims what it holds, and the turn stops at the largest angle from where the clip points.
class LookAt3D final : public SkeletonModifier3D {
  public:
    struct Settings {
        // The bones that turn, from the highest, such as the spine, to the lowest, such as the head.
        std::vector<std::string> bones{};

        // The bone whose axis points at the target, which is the last bone of the chain when empty.
        std::string source{};

        // The direction in the space of the skeleton that the axis of the source points along in the rest pose, the front of a character by default.
        math::Vec3 forward{0.0F, 0.0F, 1.0F};

        // The largest turn in radians from the direction of the axis as the clips left it.
        float maxAngle = math::Math::kPi;
    };

    // Throws `std::invalid_argument` for no bones, a forward without a direction and a largest angle outside 0 to pi.
    explicit LookAt3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    // Throws `std::invalid_argument` for a bone that the skeleton lacks, a chain whose bones do not hang each under the one before it and a source that does not hang under the last bone of the chain.
    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    // Reads the keys `bones`, `source`, `forward` and `maxAngle` of a description.
    [[nodiscard]] static std::shared_ptr<LookAt3D> read(const core::JsonReader& description);

  private:
    // Whether the bone hangs under the bone above it, or is that bone.
    [[nodiscard]] static bool hangsUnder(const Skeleton3D& skeleton, std::size_t bone, std::size_t above);

    Settings settings;
    std::vector<std::size_t> chain;
    std::size_t source = 0;

    // The axis of the source in its own space.
    math::Vec3 axis{};
};

} // namespace haylen::animation3d
