#include "debug/WindowFrame.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/EventQueue.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "ui/components/overlays/Window.hpp"
#include "ui/layers/DebugLayer.hpp"

namespace haylen::debug {

void WindowFrame::show(ui::Ui& ui, double seconds) {
    if (!window->isShown()) {
        hide();
        return;
    }

    if (!gui) {
        gui = ui.createGui(buildTree(ui));
    } else if (!open) {
        gui->set(kWindowId, {{"open", true}});
        gui->replaceChildren(Window::kBodyId, window->buildBody());
    }

    open = true;
    if (!deliver()) {
        hide();
        return;
    }

    window->update(*gui, seconds);
    ui.getDebugLayer().add(gui);
}

// A hidden window keeps its place and lets go of its body, which it builds again once it shows, so its pictures leave the GPU with it.
void WindowFrame::hide() {
    if (std::exchange(open, false)) {
        gui->replaceChildren(Window::kBodyId, core::Json::array());
    }
}

// The window first shows along its edge of the safe area at the size it asks for, which the safe area bounds, and the place of the window node is in design units.
core::Json WindowFrame::buildTree(ui::Ui& ui) const {
    const math::Rect2D safe = ui.getBackend().getSafeRect();
    const math::Vec2 requested = window->getSize();
    const float width = std::max(0.0F, std::min(requested.x, safe.width - kMargin * 2.0F));
    const float height = std::max(0.0F, std::min(requested.y, safe.height - kMargin * 2.0F));
    const float left = window->getSide() == Window::Side::Start ? safe.x + kMargin : safe.getRight() - width - kMargin;
    const math::Vec2 place = ui.getContext().toDesign(math::Vec2{left, safe.y + kMargin});

    core::Json body{{"kind", "haylen.column"}, {"id", Window::kBodyId}, {"children", window->buildBody()}};
    core::Json area{{"kind", "haylen.scroll"}, {"scrollbar", true}, {"fill", true}, {"grow", 1}, {"children", core::Json::array({std::move(body)})}};
    core::Json frame{{"kind", "haylen.window"}, {"id", kWindowId}, {"theme", ui::Theme::kDebugName}, {"title", std::string(window->getTitle())}, {"closable", true}, {"x", place.x}, {"y", place.y}, {"width", width}, {"height", height}};
    frame["children"] = core::Json::array({std::move(area)});
    return {{"kind", "haylen.column"}, {"children", core::Json::array({std::move(frame)})}};
}

bool WindowFrame::deliver() {
    const ui::EventQueue& events = gui->takeEvents();
    for (std::size_t index = 0; index < events.size(); ++index) {
        const ui::NodeEvent& event = events[index];
        if (event.getId() != kWindowId) {
            window->hear(*gui, event);
            continue;
        }

        if (event.is<ui::Window::Closed>()) {
            window->close();
            return false;
        }
    }

    return true;
}

} // namespace haylen::debug
