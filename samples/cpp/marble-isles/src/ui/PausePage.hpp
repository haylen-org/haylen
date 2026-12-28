#pragma once

#include "ui/Page.hpp"

namespace marble {

// The choices while a run waits.
class PausePage final : public Page {
  public:
    explicit PausePage(haylen::core::Engine& owner) noexcept : Page(owner) {}

  protected:
    [[nodiscard]] haylen::core::Json makeTree() override;
};

} // namespace marble
