#pragma once

#include <memory>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/Placement.hpp"
#include "haylen/ui/Screen.hpp"

namespace marble {

// A screen of the menus. It builds its nodes from a tree and tells the scene which button the player chose.
class Page : public haylen::ui::Screen {
  public:
    // Tells the id of a button that the page does not answer itself.
    haylen::core::Signal<std::string_view> chosen;

    [[nodiscard]] std::shared_ptr<haylen::ui::Gui> build(haylen::core::Engine& owner, haylen::ui::Placement placement) final;

  protected:
    explicit Page(haylen::core::Engine& owner) noexcept : engine(owner) {}

    [[nodiscard]] virtual haylen::core::Json makeTree() = 0;

    // Answers a button of the page, and returns false to leave it to the scene.
    virtual bool press(std::string_view id);

    // Hears that a node of the page has a new value.
    virtual void change(std::string_view id);

    [[nodiscard]] haylen::core::Engine& getEngine() const noexcept {
        return engine;
    }

  private:
    void hear(const haylen::ui::NodeEvent& event);

    haylen::core::Engine& engine;
    haylen::core::ScopedConnection listening;
};

} // namespace marble
