#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/3d/animation/TwoBoneIk3D.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

// The kind `footPlacement`: stands the feet of a character on the ground under them, which a ray down from above each foot finds through `Ground3D`, such as steps, slopes and rocks that the clips know nothing of. Each leg is a limb of two bones that reaches the place of its foot raised or lowered by the height of the ground under it, with the foot turned to lie on the ground, and the hips drop as far as the lowest foot needs, so a leg that steps down still reaches. The feet and the hips ease toward their places, which the snapshots of the animator keep, and a foot without ground under it keeps the place the clips gave it.
class FootPlacement3D final : public SkeletonModifier3D {
  public:
    // How far in meters a foot or the hips still move toward their place while the modifier settles.
    static constexpr float kRest = 1e-4F;

    struct Settings {
        // The legs, each with its `upper`, `middle` and `end` bones and its `pole`, whose end is the foot.
        std::vector<TwoBoneIk3D::Settings> legs{};

        // The bone that drops with the lowest foot, such as the pelvis, or none to keep the hips where the clips put them.
        std::string hips{};

        // How far in meters the ground may rise above and fall below a foot as the clips put it.
        float height = 0.5F;
        float depth = 0.5F;

        // The seconds that the feet and the hips take to cover about two thirds of the way to their places, or zero to move at once.
        float smoothing = 0.1F;

        // Whether each foot turns to lie on the ground.
        bool alignToGround = true;

        // The categories of collision of the ground, every category for none.
        std::vector<std::string> ground{};
    };

    // Throws `std::invalid_argument` for no legs, a height, depth or smoothing that is not a finite number of at least zero, and a pole of a leg that is not finite.
    explicit FootPlacement3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    // Throws `std::invalid_argument` for a bone that the skeleton lacks and the bones of a leg that do not hang each under the one before.
    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    [[nodiscard]] bool isMoving() const override {
        return moving;
    }
    void reset() override;
    void save(std::vector<float>& values) const override;
    void restore(std::span<const float> values) override;

    // Reads the keys `legs`, a list of `{upper, middle, end, pole}`, `hips`, `height`, `depth`, `smoothing`, `alignToGround` and `ground`, a list of names of categories, of a description.
    [[nodiscard]] static std::shared_ptr<FootPlacement3D> read(const core::JsonReader& description);

  private:
    // A leg with its foot, how far the foot rises above where the clips put it and the normal of the ground under it, in the space of the skeleton.
    struct Foot {
        std::unique_ptr<TwoBoneIk3D> leg;
        std::size_t bone = 0;
        float offset = 0.0F;
        math::Vec3 normal = math::Vec3::up();
    };

    // Where the ground lies under a foot: how far it rises above the plane of the skeleton and its normal, or the plane itself without a hit.
    struct Under {
        float offset = 0.0F;
        math::Vec3 normal = math::Vec3::up();
    };

    [[nodiscard]] Under findGround(ModifierPose3D& pose, math::Vec3 ankle) const;

    Settings settings;
    std::vector<Foot> feet;

    // The transforms that the feet reach in an update, in the space of the skeleton.
    std::vector<math::Transform3D> placed;
    std::optional<std::size_t> hips;
    bool started = false;
    bool moving = false;
};

} // namespace haylen::animation3d
