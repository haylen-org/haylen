#include "debug/InspectorService.hpp"

#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/TypeInspector.hpp"

namespace haylen::debug {

void InspectorService::setVisible(bool visible) {
    if (visible) {
        requireEnabled();
    }

    plugin.setInspectorVisible(visible);
}

bool InspectorService::isVisible() noexcept {
    return plugin.isInspectorVisible();
}

std::string_view InspectorService::list(std::string_view path) {
    requireEnabled();
    const std::vector<std::string> keys = Inspector::splitPath(path);
    try {
        plugin.getInspector().list(keys, listing);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    core::Json entries = core::Json::array();
    for (const Inspector::Entry& entry : listing.entries) {
        entries.push_back({{"key", entry.key}, {"type", entry.type}, {"value", entry.value}, {"editable", entry.editable}, {"expandable", entry.expandable}});
    }

    listed = entries.dump();
    return listed;
}

void InspectorService::set(std::string_view path, std::string_view value) {
    requireEnabled();
    const std::vector<std::string> keys = Inspector::splitPath(path);
    try {
        plugin.getInspector().set(keys, value);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void InspectorService::requireEnabled() const {
    if (!plugin.isConsoleEnabled()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The inspector is off outside development runs. Set \"debug.console\" to true in \"haylen.json\" to turn it on.");
    }
}

} // namespace haylen::debug
