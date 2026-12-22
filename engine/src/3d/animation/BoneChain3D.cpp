#include "haylen/3d/animation/BoneChain3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::animation3d {

BoneChain3D::BoneChain3D(std::string rootBone, std::string tipBone) : root(std::move(rootBone)), tip(std::move(tipBone)) {}

void BoneChain3D::bind(const Skeleton3D& skeleton) {
    const std::optional<std::size_t> first = skeleton.findBone(root);
    const std::optional<std::size_t> last = skeleton.findBone(tip);
    if (!first || !last) {
        throw std::invalid_argument(std::format("The chain from \"{}\" to \"{}\" names the bone \"{}\", which the skeleton lacks.", root, tip, first ? tip : root));
    }

    std::vector<std::size_t> found{*last};
    while (found.back() != *first) {
        const std::optional<std::size_t> parent = skeleton.getBones()[found.back()].parent;
        if (!parent) {
            throw std::invalid_argument(std::format("The bone \"{}\" does not hang under the bone \"{}\", so the two make no chain.", tip, root));
        }

        found.push_back(*parent);
    }

    if (found.size() < 2) {
        throw std::invalid_argument(std::format("The chain of \"{}\" needs a tip below its root, not the root itself.", root));
    }

    std::ranges::reverse(found);
    bones = std::move(found);
}

BoneChain3D BoneChain3D::read(const core::JsonReader& description) {
    return {description.at("root").readText(), description.at("tip").readText()};
}

} // namespace haylen::animation3d
