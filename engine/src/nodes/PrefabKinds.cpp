#include "haylen/nodes/PrefabKinds.hpp"

#include <algorithm>
#include <ranges>
#include <stdexcept>
#include <utility>

namespace haylen::nodes {

core::Connection PrefabKinds::add(Kind kind, core::Lifetime owner) {
    if (kind.assetType.empty() || !kind.open) {
        throw std::invalid_argument("A kind of prefab needs the asset type of its files and the function that opens one.");
    }

    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) { return !entry->isConnected(); });
    entries.push_back(std::make_shared<Entry>(std::move(kind), std::move(owner)));
    return core::Connection(entries.back());
}

assets::Manager::Dependency PrefabKinds::getDependency(std::string_view path) const {
    return {.type = find(path)->kind.assetType, .path = std::string(path), .options = core::Json::object()};
}

PrefabContent::Use PrefabKinds::open(std::string_view path, const core::Json& options) const {
    const std::shared_ptr<const Entry> entry = find(path);
    if (entry->kind.check) {
        entry->kind.check(options);
    } else if (!options.empty()) {
        throw std::invalid_argument("The prefab \"" + std::string(path) + "\" takes no \"prefabOptions\", and the description gives it \"" + options.begin().key() + "\".");
    }

    return entry->kind.open(manager->locate(path), options);
}

std::shared_ptr<const PrefabKinds::Entry> PrefabKinds::find(std::string_view path) const {
    if (manager == nullptr) {
        throw std::logic_error("The nodes plugin does not run, so no description can name the prefab \"" + std::string(path) + "\".");
    }

    const std::string assetType = manager->findTypeForPath(manager->locate(path));
    for (const std::shared_ptr<Entry>& entry : entries | std::views::reverse) {
        if (entry->isConnected() && !entry->isBlocked() && entry->kind.assetType == assetType) {
            return entry;
        }
    }

    throw std::invalid_argument("The asset \"" + std::string(path) + "\" builds no nodes, so a description cannot name it in \"prefab\". Name a \".prefab\" file or a model.");
}

} // namespace haylen::nodes
