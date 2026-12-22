#include "haylen/2d/animation/BoneMask2D.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/2d/animation/Skeleton2D.hpp"

namespace haylen::animation2d {

BoneMask2D::BoneMask2D(std::shared_ptr<const Skeleton2D> maskSkeleton, const std::map<std::string, float, std::less<>>& weights) : skeleton(std::move(maskSkeleton)) {
    if (!skeleton) {
        throw std::invalid_argument("A bone mask weighs the bones of a skeleton, so it needs one.");
    }

    bones.assign(skeleton->getBones().size(), 0.0F);
    for (const auto& [name, weight] : weights) {
        const std::optional<std::size_t> bone = skeleton->findBone(name);
        if (!bone) {
            throw std::invalid_argument(std::format("The skeleton has no bone \"{}\", which the bone mask names.", name));
        }
        if (!(weight >= 0.0F && weight <= 1.0F)) {
            throw std::invalid_argument(std::format("The weight of the bone \"{}\" in the bone mask must be from 0 to 1, while it was given {}.", name, weight));
        }

        bones[*bone] = weight;
    }

    shareParts();
}

void BoneMask2D::setShares(std::shared_ptr<const Skeleton2D> maskSkeleton, std::span<const float> boneShares, float channelShare) {
    if (!maskSkeleton) {
        throw std::invalid_argument("A bone mask weighs the bones of a skeleton, so it needs one.");
    }
    if (boneShares.size() != maskSkeleton->getBones().size()) {
        throw std::invalid_argument(std::format("The bone mask needs a share for each of the {} bones of its skeleton, while it was given {}.", maskSkeleton->getBones().size(), boneShares.size()));
    }

    skeleton = std::move(maskSkeleton);
    bones.assign(boneShares.begin(), boneShares.end());
    channels = channelShare;
    shareParts();
}

// A slot follows its bone and a constraint the first bone of its chain.
void BoneMask2D::shareParts() {
    slots.clear();
    for (const Skeleton2D::Slot& slot : skeleton->getSlots()) {
        slots.push_back(bones[slot.bone]);
    }

    ikConstraints.clear();
    for (const Skeleton2D::IkConstraint& constraint : skeleton->getIkConstraints()) {
        ikConstraints.push_back(bones[constraint.bones.front()]);
    }
}

float BoneMask2D::getWeight(std::string_view bone) const {
    if (isEmpty()) {
        throw std::invalid_argument(std::format("The bone mask is empty, so it weighs no bone \"{}\". Make the mask for a skeleton.", bone));
    }

    const std::optional<std::size_t> found = skeleton->findBone(bone);
    if (!found) {
        throw std::invalid_argument(std::format("The skeleton of the bone mask has no bone \"{}\".", bone));
    }

    return bones[*found];
}

} // namespace haylen::animation2d
