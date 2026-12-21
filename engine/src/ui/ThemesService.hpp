#pragma once

#include <string_view>

#include "haylen/ui/ThemesClient.hpp"
#include "haylen/ui/ThemesProvider.hpp"

namespace haylen::ui {

class Ui;

// The provider of `haylen.ui.Themes`, which picks the theme on screen of the UI plugin by name.
class ThemesService final : public ThemesProvider {
  public:
    explicit ThemesService(Ui& owner) noexcept : ui(owner) {}

    void setActive(std::string_view name, const ThemesClient::Change& options) override;
    [[nodiscard]] std::string_view getActive() noexcept override;
    [[nodiscard]] bool isMoving() noexcept override;

  private:
    Ui& ui;
};

} // namespace haylen::ui
