#pragma once

#include "haylen/ui/NavigationEffect.hpp"
#include "haylen/ui/NavigationRegistry.hpp"

namespace haylen::ui {

// The effects of the transitions of the navigation by name, which a `NavigationTransition` names: the built-in `slide`, `fade`, `rise` and `none` and the effects that the app and its plugins add. The effect added last for a name answers, so a plugin covers a built-in effect, and the one before it answers again once it ends. A transition that started keeps its effect, and ends at once if that effect leaves before it ends.
class NavigationEffects final : public NavigationRegistry<NavigationEffect> {
  public:
    NavigationEffects();
};

} // namespace haylen::ui
