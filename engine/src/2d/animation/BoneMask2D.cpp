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

    for (const Skeleton2D::Slot& slot : skeleton->getSlots()) {
        slots.push_back(bones[slot.bone]);
    }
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
