#pragma once

#include "haylen/core/Variant.hpp"
#include "haylen/ui/NavigationProvider.hpp"

namespace haylen::ui {

class UiPlugin;

// The provider of `haylen.ui.Navigation`, which goes back and shows messages through the navigation of the UI plugin.
class NavigationService final : public NavigationProvider {
  public:
    explicit NavigationService(UiPlugin& owner) noexcept : ui(owner) {}

    [[nodiscard]] bool canGoBack() override;
    [[nodiscard]] bool goBack() override;
    void showMessage(const core::Variant& properties) override;

  private:
    UiPlugin& ui;
};

} // namespace haylen::ui
