#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/Skeleton3DClient.hpp"
#include "haylen/3d/animation/Skeleton3DProvider.hpp"
#include "haylen/math/Transform3D.hpp"

namespace haylen::animation3d {

// The skeleton of an animator lent to the modifiers of a plugin for one call through `haylen.animation3d.Skeleton3D`.
class ContractSkeleton3D final : public Skeleton3DProvider {
  public:
    explicit ContractSkeleton3D(const Skeleton3D& lent) noexcept : skeleton(lent) {}

    [[nodiscard]] static Skeleton3DClient::Transform toContract(const math::Transform3D& transform) noexcept;
    [[nodiscard]] static Skeleton3DClient::Bone toContract(const Skeleton3D::Bone& bone) noexcept;
    [[nodiscard]] static math::Transform3D fromContract(const Skeleton3DClient::Transform& transform) noexcept;

    // Returns the index of a bone, failing with `notFound` for one that the skeleton lacks.
    [[nodiscard]] static std::size_t find(const Skeleton3D& skeleton, std::uint64_t bone);

    [[nodiscard]] std::uint64_t getBoneCount() noexcept override;
    [[nodiscard]] Skeleton3DClient::Bone getBone(std::uint64_t bone) override;
    [[nodiscard]] std::uint64_t findBone(std::string_view name) override;

  private:
    const Skeleton3D& skeleton;
};

} // namespace haylen::animation3d
