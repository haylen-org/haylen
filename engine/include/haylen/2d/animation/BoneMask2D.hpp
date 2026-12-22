#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::animation2d {

class Skeleton2D;

// The share of a clip that each bone of one skeleton takes when the clip mixes into a pose, so a layer of an aim moves the arm and leaves the legs to the layers under it. A slot takes the share of its bone and an inverse kinematics constraint the share of the first bone of its chain, while the draw order and the targets of the tracks of plugins belong to no bone and take the share of the channels, which is none for a mask of bones, so they stay with the layers under it. A mask without a skeleton is empty and gives every part the whole share.
class BoneMask2D final {
  public:
    BoneMask2D() = default;

    // Gives the bones that `weights` names their weights and every other bone of the skeleton none. Throws `std::invalid_argument` without a skeleton, for a name of no bone of the skeleton and for a weight outside 0 to 1.
    BoneMask2D(std::shared_ptr<const Skeleton2D> maskSkeleton, const std::map<std::string, float, std::less<>>& weights);

    [[nodiscard]] bool isEmpty() const noexcept {
        return skeleton == nullptr;
    }

    // The skeleton whose bones the mask weighs, or null for an empty mask.
    [[nodiscard]] const std::shared_ptr<const Skeleton2D>& getSkeleton() const noexcept {
        return skeleton;
    }

    // Gives every bone of the skeleton its share in `boneShares`, in the order of its bones, and the parts of no bone the share `channelShare`, reusing the memory of the mask, which a blend tree does for each of its clips in every update. Throws `std::invalid_argument` without a skeleton and for shares of another count than its bones.
    void setShares(std::shared_ptr<const Skeleton2D> maskSkeleton, std::span<const float> boneShares, float channelShare);

    // The weight of the bone of the name. Throws `std::invalid_argument` for an empty mask and a name of no bone of its skeleton.
    [[nodiscard]] float getWeight(std::string_view bone) const;

    // The share of a bone, a slot and an inverse kinematics constraint by their places in the skeleton, which is 1 for every part of an empty mask.
    [[nodiscard]] float getBoneShare(std::size_t bone) const noexcept {
        return isEmpty() ? 1.0F : bones[bone];
    }
    [[nodiscard]] float getSlotShare(std::size_t slot) const noexcept {
        return isEmpty() ? 1.0F : slots[slot];
    }
    [[nodiscard]] float getIkShare(std::size_t constraint) const noexcept {
        return isEmpty() ? 1.0F : ikConstraints[constraint];
    }

    // The share of the draw order and of the targets of the tracks of plugins, which belong to no bone.
    [[nodiscard]] float getChannelShare() const noexcept {
        return isEmpty() ? 1.0F : channels;
    }

  private:
    void shareParts();

    std::shared_ptr<const Skeleton2D> skeleton;
    std::vector<float> bones;
    std::vector<float> slots;
    std::vector<float> ikConstraints;
    float channels = 0.0F;
};

} // namespace haylen::animation2d
