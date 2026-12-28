#include "ui/Page.hpp"

#include "app/Sounds.hpp"
#include "haylen/ui/Ui.hpp"

namespace marble {

using haylen::ui::Gui;
using haylen::ui::NodeEvent;
using haylen::ui::Ui;

std::shared_ptr<Gui> Page::build(haylen::core::Engine& owner, haylen::ui::Placement placement) {
    Ui& ui = owner.getService<Ui>();
    std::shared_ptr<Gui> made = ui.createGui(makeTree(), placement);

    // clang-format off
    listening = haylen::core::ScopedConnection(ui.events.connect([this, own = made.get()](Gui& gui, const NodeEvent& event) {
        if (&gui == own) {
            hear(event);
        }
    }));
    // clang-format on
    return made;
}

void Page::hear(const NodeEvent& event) {
    if (event.getName() == "change") {
        change(event.getId());
        return;
    }
    if (event.getName() != "click") {
        return;
    }

    engine.getService<Sounds>().play(Sounds::Cue::Press);
    if (!press(event.getId())) {
        chosen.emit(event.getId());
    }
}

bool Page::press(std::string_view) {
    return false;
}

void Page::change(std::string_view) {}

} // namespace marble
