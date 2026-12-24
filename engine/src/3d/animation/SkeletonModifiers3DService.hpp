#pragma once

#include "3d/animation/ContractSkeletonModifier3D.hpp"
#include "animation/ModifierKindsService.hpp"
#include "haylen/3d/animation/SkeletonModifier3DClient.hpp"
#include "haylen/3d/animation/SkeletonModifiers3D.hpp"
#include "haylen/3d/animation/SkeletonModifiers3DProvider.hpp"

namespace haylen::animation3d {

// The types of the kinds of skeleton modifiers of 3D.
struct SkeletonModifierTypes3D {
    using Provider = SkeletonModifiers3DProvider;
    using Client = SkeletonModifier3DClient;
    using Registry = SkeletonModifiers3D;
    using Modifier = ContractSkeletonModifier3D;
};

// The provider of `haylen.animation3d.SkeletonModifiers3D`.
class SkeletonModifiers3DService final : public animation::ModifierKindsService<SkeletonModifierTypes3D> {
  public:
    using ModifierKindsService::ModifierKindsService;
};

} // namespace haylen::animation3d
