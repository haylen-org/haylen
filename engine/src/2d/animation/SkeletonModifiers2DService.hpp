#pragma once

#include "2d/animation/ContractSkeletonModifier2D.hpp"
#include "animation/ModifierKindsService.hpp"
#include "haylen/2d/animation/SkeletonModifier2DClient.hpp"
#include "haylen/2d/animation/SkeletonModifiers2D.hpp"
#include "haylen/2d/animation/SkeletonModifiers2DProvider.hpp"

namespace haylen::animation2d {

// The types of the kinds of skeleton modifiers of 2D.
struct SkeletonModifierTypes2D {
    using Provider = SkeletonModifiers2DProvider;
    using Client = SkeletonModifier2DClient;
    using Registry = SkeletonModifiers2D;
    using Modifier = ContractSkeletonModifier2D;
};

// The provider of `haylen.animation2d.SkeletonModifiers2D`.
class SkeletonModifiers2DService final : public animation::ModifierKindsService<SkeletonModifierTypes2D> {
  public:
    using ModifierKindsService::ModifierKindsService;
};

} // namespace haylen::animation2d
