#include "2d/animation/ContractSkeletonModifier2D.hpp"

#include <utility>

#include "2d/animation/ContractModifierPose2D.hpp"
#include "2d/animation/ContractSkeleton2D.hpp"
#include "core/VariantJson.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::animation2d {

ContractSkeletonModifier2D::ContractSkeletonModifier2D(SkeletonModifier2DClient client, core::Lifetime added, const core::JsonReader& description) : kind(client), lifetime(std::move(added)), modifier(kind.create({.description = core::VariantJson::fromJson(description.getValue())})) {}

ContractSkeletonModifier2D::~ContractSkeletonModifier2D() {
    if (!lifetime.isEnded()) {
        kind.destroy(modifier);
    }
}

void ContractSkeletonModifier2D::bind(const Skeleton2D& skeleton) {
    if (!lifetime.isEnded()) {
        ContractSkeleton2D lent(skeleton);
        kind.bind(modifier, lent.getClient());
    }
}

void ContractSkeletonModifier2D::apply(ModifierPose2D& pose) {
    if (!lifetime.isEnded()) {
        ContractModifierPose2D lent(pose, getTarget());
        kind.apply(modifier, lent.getClient());
    }
}

bool ContractSkeletonModifier2D::isMoving() const {
    return !lifetime.isEnded() && kind.isMoving(modifier);
}

void ContractSkeletonModifier2D::reset() {
    if (!lifetime.isEnded()) {
        kind.reset(modifier);
    }
}

void ContractSkeletonModifier2D::save(std::vector<float>& values) const {
    values.clear();
    if (!lifetime.isEnded()) {
        kind.save(modifier, HaylenSink{.write = &ContractSkeletonModifier2D::collect, .user = &values});
    }
}

void ContractSkeletonModifier2D::restore(std::span<const float> values) {
    if (!lifetime.isEnded()) {
        kind.restore(modifier, values);
    }
}

void ContractSkeletonModifier2D::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const auto run = SkeletonModifier2DClient::Values::fromC(*static_cast<const HaylenAnimation2DSkeletonModifier2DValues*>(item));
        auto& values = *static_cast<std::vector<float>*>(user);
        values.insert(values.end(), run.values.begin(), run.values.end());
    });
    // clang-format on
}

} // namespace haylen::animation2d
