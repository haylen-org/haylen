#pragma once

#include "ui/Page.hpp"

namespace marble {

// The first screen: the logo and the ways into the game.
class TitlePage final : public Page {
  public:
    explicit TitlePage(haylen::core::Engine& owner) noexcept : Page(owner) {}

  protected:
    [[nodiscard]] haylen::core::Json makeTree() override;
};

} // namespace marble
