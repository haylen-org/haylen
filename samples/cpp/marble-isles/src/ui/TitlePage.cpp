#include "ui/TitlePage.hpp"

#include <vector>

#include "haylen/platform/Window.hpp"
#include "ui/Nodes.hpp"

namespace marble {

using haylen::core::Json;

Json TitlePage::makeTree() {
    std::vector<Json> buttons{
        Nodes::with(Nodes::button("play", "title.play", "primary"), {{"autofocus", true}}),
        Nodes::button("settings", "title.settings"),
    };
    if (getEngine().getWindow().canQuit()) {
        buttons.push_back(Nodes::button("quit", "title.quit"));
    }

    const Json logo{{"kind", "image"}, {"image", "ui/logo.webp"}, {"fit", "contain"}, {"grow", 1}, {"maxHeight", 420}, {"align", "stretch"}};
    const Json menu = Nodes::with(Nodes::column(14, std::move(buttons)), {{"width", 380}, {"align", "center"}});
    return Nodes::with(Nodes::column(18, {logo, menu}), {{"padding", 28}, {"justify", "center"}, {"align", "stretch"}});
}

} // namespace marble
