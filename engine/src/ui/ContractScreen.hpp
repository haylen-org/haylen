#pragma once

#include <memory>

#include "haylen/ui/Screen.hpp"
#include "haylen/ui/ScreenClient.hpp"

namespace haylen::ui {

class Ui;

// A screen of a plugin that reaches the navigation through `haylen.ui.Navigation`, which builds its GUI from the tree that the plugin returns and hands the plugin each step of its life.
class ContractScreen final : public Screen {
  public:
    ContractScreen(Ui& owner, ScreenClient client) noexcept : ui(owner), screen(client) {}

    [[nodiscard]] std::shared_ptr<Gui> build(core::Engine& engine, Placement placement) override;
    void appear(core::Engine& engine) override;
    void appeared(core::Engine& engine) override;
    void disappear(core::Engine& engine) override;
    void disappeared(core::Engine& engine) override;
    void update(core::Engine& engine, float deltaSeconds) override;
    [[nodiscard]] bool back(core::Engine& engine) override;
    void remove(core::Engine& engine) override;

    // Whether the screen runs the object of the plugin.
    [[nodiscard]] bool shows(ScreenClient client) const noexcept {
        return screen.getObject().self == client.getObject().self;
    }

  private:
    Ui& ui;
    ScreenClient screen;
};

} // namespace haylen::ui
