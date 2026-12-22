#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/animation/Humanoid3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"

namespace haylen::animation3d {

// The bones of a skeleton that play the bones of the humanoid profile, which `Clip3D::retargeted` reads to move a clip from one humanoid skeleton to another. A bone map never changes once made.
class BoneMap3D final {
  public:
    // One bone of the profile and the name of the bone of the skeleton that plays it.
    struct Entry {
        Humanoid3D::Bone humanoid = Humanoid3D::Bone::Hips;
        std::string bone{};
    };

    // Throws `std::invalid_argument` for no skeleton, a bone of the profile named twice, a bone that the skeleton lacks or that plays two bones of the profile, a required bone of the profile without a bone, and a bone that does not stand below the bone of the nearest bone of the profile above it.
    BoneMap3D(std::shared_ptr<const Skeleton3D> mappedSkeleton, std::span<const Entry> mapped);

    // Maps every bone of the profile to the bone of the skeleton named after it, such as `hips` and `leftUpperArm`. Throws as the constructor does.
    [[nodiscard]] static BoneMap3D byStandardNames(std::shared_ptr<const Skeleton3D> skeleton);

    [[nodiscard]] const Skeleton3D& getSkeleton() const noexcept {
        return *skeleton;
    }
    [[nodiscard]] const std::shared_ptr<const Skeleton3D>& getSkeletonPointer() const noexcept {
        return skeleton;
    }

    // The entries in the order of the profile.
    [[nodiscard]] std::span<const Entry> getEntries() const noexcept {
        return entries;
    }

    // The bone of the skeleton that plays a bone of the profile.
    [[nodiscard]] std::optional<std::size_t> findBone(Humanoid3D::Bone humanoid) const noexcept {
        return bones[static_cast<std::size_t>(humanoid)];
    }

    // The bone of the profile that a bone of the skeleton plays.
    [[nodiscard]] std::optional<Humanoid3D::Bone> findHumanoid(std::size_t bone) const noexcept;

    // Whether the map gives a bone to a bone of the profile below `humanoid`, which then carries its turn.
    [[nodiscard]] bool hasBoneBelow(Humanoid3D::Bone humanoid) const noexcept;

    // The nearest bone of the profile above `humanoid` that the map gives a bone.
    [[nodiscard]] std::optional<Humanoid3D::Bone> findMappedParent(Humanoid3D::Bone humanoid) const noexcept;

  private:
    void checkHierarchy() const;

    std::shared_ptr<const Skeleton3D> skeleton;
    std::vector<Entry> entries;
    std::array<std::optional<std::size_t>, Humanoid3D::kBoneCount> bones{};
    std::vector<std::optional<Humanoid3D::Bone>> humanoids;
};

} // namespace haylen::animation3d
