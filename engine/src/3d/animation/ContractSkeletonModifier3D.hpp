#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3DClient.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::animation3d {

// A skeleton modifier of a kind that a plugin adds to `haylen.animation3d.SkeletonModifiers3D`, which moves nothing once its kind left.
class ContractSkeletonModifier3D final : public SkeletonModifier3D {
  public:
    // Asks the kind for a modifier. Throws `core::ContractError` as the kind fails.
    ContractSkeletonModifier3D(SkeletonModifier3DClient client, core::Lifetime added, const core::JsonReader& description);
    ~ContractSkeletonModifier3D() override;

    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;
    [[nodiscard]] bool isMoving() const override;
    void reset() override;
    void save(std::vector<float>& values) const override;
    void restore(std::span<const float> values) override;
    void shiftOrigin(const math::DVec3& offset) override;

  private:
    static void collect(void* user, const void* item);

    SkeletonModifier3DClient kind;
    core::Lifetime lifetime;
    std::uint64_t modifier = 0;
    std::vector<std::string> categories;
};

} // namespace haylen::animation3d
