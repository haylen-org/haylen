#include "debug/ContractDebugWindow.hpp"

#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/core/JsonValidator.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NodeEvent.hpp"

namespace haylen::debug {

core::Json ContractDebugWindow::buildBody() {
    revision = client.getRevision();
    return readBody();
}

void ContractDebugWindow::update(ui::Gui& gui, double) {
    const std::uint64_t current = client.getRevision();
    if (current == revision) {
        return;
    }

    revision = current;
    gui.replaceChildren(DebugWindow::kBodyId, readBody());
}

void ContractDebugWindow::hear(ui::Gui&, const ui::NodeEvent& event) {
    client.hear(event.getId(), event.getName());
}

core::Json ContractDebugWindow::readBody() const {
    const std::string subject = "The body of the debug window \"" + std::string(client.getTitle()) + "\"";
    const std::string_view text = client.getBody();
    core::Json body;
    try {
        body = core::Json::parse(text);
    } catch (const core::Json::exception& failure) {
        throw std::invalid_argument(core::JsonValidator::describe(failure, text, subject));
    }

    if (!body.is_array()) {
        throw std::invalid_argument(subject + " must be a JSON array of node trees.");
    }

    return body;
}

} // namespace haylen::debug
