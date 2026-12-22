#pragma once

#include "haylen/ui/NavigationRegistry.hpp"
#include "haylen/ui/PresentationStyle.hpp"

namespace haylen::ui {

// The styles of the presentations by name, which the options of a presentation name: the built-in `sheet`, `fullScreen`, `dialog`, `drawer` and `popover` and the styles that the app and its plugins add. The style added last for a name answers, so a plugin covers a built-in style, and the one before it answers again once it ends. A presentation keeps the style it was presented with, and leaves at once if that style leaves before it.
class PresentationStyles final : public NavigationRegistry<PresentationStyle> {
  public:
    PresentationStyles();
};

} // namespace haylen::ui
