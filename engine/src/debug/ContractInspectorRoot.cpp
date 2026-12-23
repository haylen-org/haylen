#include "debug/ContractInspectorRoot.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::debug {

template <typename Call> decltype(auto) ContractInspectorRoot::ask(Call call) const {
    try {
        return call();
    } catch (const core::ContractError& error) {
        if (error.getResult() == HAYLEN_RESULT_INVALID) {
            throw std::invalid_argument(error.what());
        }

        throw;
    }
}

void ContractInspectorRoot::summarize(std::string& value) {
    value.assign(ask([this] { return client.summarize(); }));
}

void ContractInspectorRoot::list(std::span<const std::string> path, Inspector::Listing& listing) {
    const std::string joined = Inspector::joinPath(path);
    const std::string_view text = ask([this, &joined] { return client.list(joined); });
    const std::string subject = "listing of the root \"" + name + "\" of the inspector";
    const core::Json document = core::JsonReader::parseSubject(text, subject);
    const core::JsonReader entries = core::JsonReader::fromSubject(document, subject);
    const std::size_t count = std::min(entries.size(), Inspector::kMaxEntries);
    listing.entries.resize(count);
    for (std::size_t index = 0; index < count; ++index) {
        readEntry(entries.item(index), listing.entries[index]);
    }
}

void ContractInspectorRoot::set(std::span<const std::string> path, std::string_view text) {
    const std::string joined = Inspector::joinPath(path);
    ask([this, &joined, text] { client.set(joined, text); });
}

void ContractInspectorRoot::highlight(std::span<const std::string> path) {
    client.highlight(Inspector::joinPath(path));
}

void ContractInspectorRoot::readEntry(const core::JsonReader& item, Inspector::Entry& entry) {
    item.requireObject({"key", "type", "value", "editable", "expandable", "group", "hint", "min", "max", "step", "unit", "options"});
    entry.key = item.at("key").readText();
    entry.type = item.readText("type", "");
    entry.value = item.readText("value", "");
    entry.editable = item.readBool("editable", false);
    entry.expandable = item.readBool("expandable", false);
    entry.metadata.clear();
    entry.metadata.group = item.readText("group", "");
    entry.metadata.hint = item.readText("hint", "");
    entry.metadata.unit = item.readText("unit", "");
    if (item.find("min") || item.find("max")) {
        entry.metadata.range = core::TypeDescriptor::Range{.min = item.at("min").readNumber(), .max = item.at("max").readNumber(), .step = item.readNumber("step", 0.0)};
    }

    if (const std::optional<core::JsonReader> options = item.find("options")) {
        for (std::size_t index = 0; index < options->size(); ++index) {
            entry.metadata.options.push_back(options->item(index).readText());
        }
    }
}

} // namespace haylen::debug
