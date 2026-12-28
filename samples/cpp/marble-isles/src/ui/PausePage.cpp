#include "ui/PausePage.hpp"

#include "ui/Nodes.hpp"

namespace marble {

using haylen::core::Json;

Json PausePage::makeTree() {
    const Json title = Nodes::label(Nodes::text("pause.title"), "title");
    const Json resume = Nodes::with(Nodes::button("resume", "pause.resume", "primary"), {{"autofocus", true}});
    const Json restart = Nodes::button("restart", "pause.restart");
    const Json settings = Nodes::button("settings", "title.settings");
    const Json leave = Nodes::button("leave", "pause.leave", "destructive");
    return Nodes::card(420, 14, {title, resume, restart, settings, leave});
}

} // namespace marble
