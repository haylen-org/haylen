#include "haylen/assets/GroupManifest.hpp"

#include <cstddef>
#include <optional>

namespace haylen::assets {

std::map<std::string, std::vector<GroupManifest::Entry>> GroupManifest::read(const core::JsonReader& manifest) {
    manifest.requireObject({"groups"});
    const core::JsonReader groups = manifest.at("groups");
    groups.requireObject();

    std::map<std::string, std::vector<Entry>> byName;
    for (const auto& [name, items] : groups.getValue().items()) {
        byName[name] = readEntries(groups.at(name));
    }

    return byName;
}

std::vector<GroupManifest::Entry> GroupManifest::readEntries(const core::JsonReader& entries) {
    // An empty table of a script arrives as an empty object, so it counts as an empty list.
    if (entries.isObject() && entries.size() == 0) {
        return {};
    }

    entries.requireList();
    std::vector<Entry> list;
    list.reserve(entries.size());
    for (std::size_t index = 0; index < entries.size(); ++index) {
        list.push_back(readEntry(entries.item(index)));
    }

    return list;
}

GroupManifest::Entry GroupManifest::readEntry(const core::JsonReader& item) {
    if (item.getValue().is_string()) {
        return {.path = item.readText()};
    }

    item.requireObject({"path", "type", "options"});
    Entry entry{.path = item.at("path").readText(), .type = item.readText("type", "")};
    if (const std::optional<core::JsonReader> options = item.find("options")) {
        entry.options = options->requireObject().getValue();
    }

    return entry;
}

} // namespace haylen::assets
