#include "haylen/3d/animation/BoneMap3D.hpp"

#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace haylen::animation3d {

using Names = core::EnumNames<Humanoid3D::Bone>;

BoneMap3D::BoneMap3D(std::shared_ptr<const Skeleton3D> mappedSkeleton, std::span<const Entry> mapped) : skeleton(std::move(mappedSkeleton)) {
    if (!skeleton) {
        throw std::invalid_argument("A bone map needs a skeleton.");
    }

    humanoids.resize(skeleton->getBoneCount());
    for (const Entry& entry : mapped) {
        const std::string_view humanoid = Names::name(entry.humanoid);
        std::optional<std::size_t>& slot = bones[static_cast<std::size_t>(entry.humanoid)];
        if (slot) {
            throw std::invalid_argument(std::format("The bone map names \"{}\" twice. Give each bone of the profile one bone.", humanoid));
        }

        const std::optional<std::size_t> bone = skeleton->findBone(entry.bone);
        if (!bone) {
            throw std::invalid_argument(std::format("The bone map gives \"{}\" the bone \"{}\", which the skeleton lacks.", humanoid, entry.bone));
        }
        if (humanoids[*bone]) {
            throw std::invalid_argument(std::format("The bone map gives the bone \"{}\" to both \"{}\" and \"{}\". Give each bone of the profile a bone of its own.", entry.bone, Names::name(*humanoids[*bone]), humanoid));
        }

        slot = bone;
        humanoids[*bone] = entry.humanoid;
    }

    for (const Humanoid3D::Bone humanoid : Names::values()) {
        const std::optional<std::size_t> bone = bones[static_cast<std::size_t>(humanoid)];
        if (bone) {
            entries.push_back({.humanoid = humanoid, .bone = skeleton->getBones()[*bone].name});
        } else if (Humanoid3D::isRequired(humanoid)) {
            throw std::invalid_argument(std::format("The bone map lacks \"{}\", which every humanoid skeleton needs.", Names::name(humanoid)));
        }
    }

    checkHierarchy();
}

BoneMap3D BoneMap3D::byStandardNames(std::shared_ptr<const Skeleton3D> skeleton) {
    if (!skeleton) {
        throw std::invalid_argument("A bone map needs a skeleton.");
    }

    std::vector<Entry> found;
    for (const Humanoid3D::Bone humanoid : Names::values()) {
        const std::string_view name = Names::name(humanoid);
        if (skeleton->findBone(name)) {
            found.push_back({.humanoid = humanoid, .bone = std::string(name)});
        }
    }

    return BoneMap3D(std::move(skeleton), found);
}

std::optional<Humanoid3D::Bone> BoneMap3D::findHumanoid(std::size_t bone) const noexcept {
    if (bone >= humanoids.size()) {
        return std::nullopt;
    }

    return humanoids[bone];
}

bool BoneMap3D::hasBoneBelow(Humanoid3D::Bone humanoid) const noexcept {
    for (const Entry& entry : entries) {
        if (Humanoid3D::isAbove(humanoid, entry.humanoid)) {
            return true;
        }
    }

    return false;
}

std::optional<Humanoid3D::Bone> BoneMap3D::findMappedParent(Humanoid3D::Bone humanoid) const noexcept {
    std::optional<Humanoid3D::Bone> parent = Humanoid3D::getParent(humanoid);
    while (parent && !findBone(*parent)) {
        parent = Humanoid3D::getParent(*parent);
    }

    return parent;
}

// Each bone stands below the bone of the nearest bone of the profile above it, so the turns of a clip reach the bones in the order of the body.
void BoneMap3D::checkHierarchy() const {
    const std::span<const Skeleton3D::Bone> skeletonBones = skeleton->getBones();
    for (const Entry& entry : entries) {
        const std::optional<Humanoid3D::Bone> parent = findMappedParent(entry.humanoid);
        if (!parent) {
            continue;
        }

        const std::size_t above = *findBone(*parent);
        std::optional<std::size_t> walk = skeletonBones[*findBone(entry.humanoid)].parent;
        while (walk && *walk != above) {
            walk = skeletonBones[*walk].parent;
        }

        if (!walk) {
            throw std::invalid_argument(std::format("The bone map gives \"{}\" the bone \"{}\", which does not stand below the bone \"{}\" of \"{}\" in the skeleton.", Names::name(entry.humanoid), entry.bone, skeletonBones[above].name, Names::name(*parent)));
        }
    }
}

} // namespace haylen::animation3d
