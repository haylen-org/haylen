#include "3d/animation/ContractSkeletonModifier3D.hpp"

#include <utility>

#include "3d/animation/ContractModifierPose3D.hpp"
#include "3d/animation/ContractSkeleton3D.hpp"
#include "core/VariantJson.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::animation3d {

ContractSkeletonModifier3D::ContractSkeletonModifier3D(SkeletonModifier3DClient client, core::Lifetime added, const core::JsonReader& description) : kind(client), lifetime(std::move(added)), modifier(kind.create({.description = core::VariantJson::fromJson(description.getValue())})) {}

ContractSkeletonModifier3D::~ContractSkeletonModifier3D() {
    if (!lifetime.isEnded()) {
        kind.destroy(modifier);
    }
}

void ContractSkeletonModifier3D::bind(const Skeleton3D& skeleton) {
    if (!lifetime.isEnded()) {
        ContractSkeleton3D lent(skeleton);
        kind.bind(modifier, lent.getClient());
    }
}

void ContractSkeletonModifier3D::apply(ModifierPose3D& pose) {
    if (!lifetime.isEnded()) {
        ContractModifierPose3D lent(pose, getTarget(), categories);
        kind.apply(modifier, lent.getClient());
    }
}

bool ContractSkeletonModifier3D::isMoving() const {
    return !lifetime.isEnded() && kind.isMoving(modifier);
}

void ContractSkeletonModifier3D::reset() {
    if (!lifetime.isEnded()) {
        kind.reset(modifier);
    }
}

void ContractSkeletonModifier3D::save(std::vector<float>& values) const {
    values.clear();
    if (!lifetime.isEnded()) {
        kind.save(modifier, HaylenSink{.write = &ContractSkeletonModifier3D::collect, .user = &values});
    }
}

void ContractSkeletonModifier3D::restore(std::span<const float> values) {
    if (!lifetime.isEnded()) {
        kind.restore(modifier, values);
    }
}

void ContractSkeletonModifier3D::shiftOrigin(const math::DVec3& offset) {
    SkeletonModifier3D::shiftOrigin(offset);
    if (!lifetime.isEnded()) {
        kind.shiftOrigin(modifier, offset);
    }
}

void ContractSkeletonModifier3D::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const auto run = SkeletonModifier3DClient::Values::fromC(*static_cast<const HaylenAnimation3DSkeletonModifier3DValues*>(item));
        auto& values = *static_cast<std::vector<float>*>(user);
        values.insert(values.end(), run.values.begin(), run.values.end());
    });
    // clang-format on
}

} // namespace haylen::animation3d
