#pragma once

#include "haylen/ui/NavigationEffect.hpp"
#include "haylen/ui/NavigationEffectClient.hpp"

namespace haylen::ui {

// An effect of the transitions of the navigation that a plugin of any language gives through `haylen.ui.NavigationEffect`, which the navigation asks as it asks an effect of C++.
class ContractNavigationEffect final : public NavigationEffect {
  public:
    explicit ContractNavigationEffect(NavigationEffectClient client) noexcept : effect(client) {}

    [[nodiscard]] Transform pose(const Frame& frame) const override;

  private:
    NavigationEffectClient effect;
};

} // namespace haylen::ui
