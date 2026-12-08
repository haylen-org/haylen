#pragma once

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Theme.hpp"
#include "ui/components/containers/Surfaced.hpp"

namespace haylen::ui {

class Panel final : public Surfaced {
  public:
    Panel() : Surfaced(Theme::Surface::Panel, Theme::Color::Panel, false) {}

    static void describe(KindBuilder<Panel>& builder) {
        builder.name("Panel");
        describeSurfaced(builder);
    }
};

} // namespace haylen::ui
