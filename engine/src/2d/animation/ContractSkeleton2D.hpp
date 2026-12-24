#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/2d/animation/Skeleton2DClient.hpp"
#include "haylen/2d/animation/Skeleton2DProvider.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"

namespace haylen::animation2d {

// The skeleton of an animator lent to the modifiers of a plugin for one call through `haylen.animation2d.Skeleton2D`.
class ContractSkeleton2D final : public Skeleton2DProvider {
  public:
    explicit ContractSkeleton2D(const Skeleton2D& lent) noexcept : skeleton(lent) {}

    [[nodiscard]] static Skeleton2DClient::Transform toContract(const nodes2d::NodePlacement2D& transform) noexcept;
    [[nodiscard]] static nodes2d::NodePlacement2D fromContract(const Skeleton2DClient::Transform& transform) noexcept;
    [[nodiscard]] static Skeleton2DClient::Bone toContract(const Skeleton2D::Bone& bone) noexcept;

    // Returns the index of a bone, failing with `notFound` for one that the skeleton lacks.
    [[nodiscard]] static std::size_t find(const Skeleton2D& skeleton, std::uint64_t bone);

    [[nodiscard]] std::uint64_t getBoneCount() noexcept override;
    [[nodiscard]] Skeleton2DClient::Bone getBone(std::uint64_t bone) override;
    [[nodiscard]] std::uint64_t findBone(std::string_view name) override;

  private:
    const Skeleton2D& skeleton;
};

} // namespace haylen::animation2d
