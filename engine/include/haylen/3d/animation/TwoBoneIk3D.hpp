#pragma once

#include <cstddef>
#include <memory>
#include <string>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

// The kind `twoBone`: inverse kinematics of a limb of two bones, such as a leg from the thigh to the foot or an arm from the upper arm to the hand, solved exactly in one step. The end bone reaches the position of the target, or as far toward it as the limb stretches, the middle joint bends toward the pole, and the end bone takes the rotation of the target when the settings ask for it.
class TwoBoneIk3D final : public SkeletonModifier3D {
  public:
    struct Settings {
        std::string upper{};
        std::string middle{};
        std::string end{};

        // The direction in the space of the skeleton that the middle joint bends toward, such as forward for a knee, or zero to keep the bend of the pose.
        math::Vec3 pole{};

        // Whether the end bone takes the rotation of the target, as a hand that grips a handle.
        bool matchRotation = false;
    };

    explicit TwoBoneIk3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    // Throws `std::invalid_argument` for a bone that the skeleton lacks, and for bones of which each is not the parent of the next.
    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    // Reads the keys `upper`, `middle`, `end`, `pole` and `matchRotation` of a description.
    [[nodiscard]] static std::shared_ptr<TwoBoneIk3D> read(const core::JsonReader& description);

    // Reads the settings of the keys of `read` from a description that may hold other keys, such as a leg of `footPlacement`.
    [[nodiscard]] static Settings readSettings(const core::JsonReader& description);

  private:
    // Turns the limb around the line from its root to the target, so its middle joint lies toward the pole.
    void turnToPole(ModifierPose3D& pose, math::Vec3 line) const;

    Settings settings;
    std::size_t upper = 0;
    std::size_t middle = 0;
    std::size_t end = 0;
};

} // namespace haylen::animation3d
