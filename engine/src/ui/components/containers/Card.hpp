#pragma once

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Theme.hpp"
#include "ui/components/containers/Surfaced.hpp"

namespace haylen::ui {

class Card final : public Surfaced {
  public:
    Card() : Surfaced(Theme::Surface::Card, Theme::Color::Raised, true) {}

    static void describe(KindBuilder<Card>& builder) {
        builder.name("Card");
        describeSurfaced(builder);
    }
};

} // namespace haylen::ui
