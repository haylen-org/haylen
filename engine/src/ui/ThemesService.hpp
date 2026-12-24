#pragma once

#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/ui/ThemesClient.hpp"
#include "haylen/ui/ThemesProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {

class Ui;

// The provider of `haylen.ui.Themes`, which adds the themes of a plugin of any language to the themes of the UI, the same ones that C++ and scripts add, and picks the theme on screen by name.
class ThemesService final : public ThemesProvider {
  public:
    explicit ThemesService(Ui& owner) noexcept : ui(owner) {}

    // Takes the engine, which loads what the themes name and whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(std::string_view definition, std::string_view base, HaylenOwner owner) override;
    void remove(HaylenHandle theme) override;
    void setActive(std::string_view name, const ThemesClient::Change& options) override;
    [[nodiscard]] std::string_view getActive() noexcept override;
    [[nodiscard]] bool isMoving() noexcept override;

  private:
    // What the errors of a definition call it.
    static constexpr std::string_view kSubject = "definition of the theme";

    Ui& ui;
    core::Engine* engine = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::ui
