#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "haylen/2d/animation/SkeletonModifier2D.hpp"
#include "haylen/2d/animation/SkeletonModifier2DClient.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::animation2d {

// A skeleton modifier of a kind that a plugin adds to `haylen.animation2d.SkeletonModifiers2D`, which moves nothing once its kind left.
class ContractSkeletonModifier2D final : public SkeletonModifier2D {
  public:
    // Asks the kind for a modifier. Throws `core::ContractError` as the kind fails.
    ContractSkeletonModifier2D(SkeletonModifier2DClient client, core::Lifetime added, const core::JsonReader& description);
    ~ContractSkeletonModifier2D() override;

    void bind(const Skeleton2D& skeleton) override;
    void apply(ModifierPose2D& pose) override;
    [[nodiscard]] bool isMoving() const override;
    void reset() override;
    void save(std::vector<float>& values) const override;
    void restore(std::span<const float> values) override;

  private:
    static void collect(void* user, const void* item);

    SkeletonModifier2DClient kind;
    core::Lifetime lifetime;
    std::uint64_t modifier = 0;
};

} // namespace haylen::animation2d
