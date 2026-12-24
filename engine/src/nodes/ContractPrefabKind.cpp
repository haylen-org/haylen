#include "nodes/ContractPrefabKind.hpp"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <format>
#include <stdexcept>
#include <utility>

#include "core/VariantJson.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::nodes {

ContractPrefabKind::ContractPrefabKind(core::Engine& engine, NodesPlugin& plugin, std::string assetType, PrefabKindClient builder) : nodes(plugin), manager(engine.getAssets()), type(std::move(assetType)), client(builder) {
    // clang-format off
    const auto hear = [this](const auto& changed, core::EventBus::Event&) {
        if (changed.type == type) {
            retire(changed.path);
        }
    };
    // clang-format on
    engine.getEvents().on<assets::Manager::AssetReloaded>(hear, {.owner = listening.getLifetime()});
    engine.getEvents().on<assets::Manager::AssetChanged>(hear, {.owner = listening.getLifetime()});
}

PrefabKinds::Kind ContractPrefabKind::makeKind(const std::shared_ptr<ContractPrefabKind>& kind) {
    // clang-format off
    return {
        .assetType = kind->type,
        .check = [kind](const core::Json& options) { kind->client.check(core::VariantJson::fromJson(options)); },
        .open = [kind](std::string_view path, const core::Json& options) { return open(kind, path, options); },
    };
    // clang-format on
}

void ContractPrefabKind::end() noexcept {
    ended = true;
    listening.end();
    for (const Entry& entry : std::exchange(entries, {})) {
        if (const std::shared_ptr<const PrefabContent> content = entry.content.lock()) {
            content->retire();
        }
    }
}

PrefabContent::Use ContractPrefabKind::open(const std::shared_ptr<ContractPrefabKind>& kind, std::string_view path, const core::Json& options) {
    const auto source = std::make_shared<const Source>(kind->load(path, options));
    std::erase_if(kind->entries, [](const Entry& entry) { return entry.content.expired(); });
    // clang-format off
    const auto held = std::ranges::find_if(kind->entries, [&source](const Entry& entry) {
        return entry.source->path == source->path && entry.source->options == source->options && entry.source->asset == source->asset;
    });
    // clang-format on
    if (held != kind->entries.end()) {
        return {.content = held->content.lock(), .asset = source->asset};
    }

    const Dimension dimension = kind->readDimension(*source);
    const std::shared_ptr<const PrefabContent> content = kind->nodes.createContent(source->path, options, dimension, [kind, source](NodeTree& tree, const Node& parent) { return kind->build(*source, tree, parent); });
    kind->entries.push_back({.source = source, .content = content});
    return {.content = content, .asset = source->asset};
}

ContractPrefabKind::Source ContractPrefabKind::load(std::string_view path, const core::Json& options) const {
    Source source{.path = std::string(path), .options = options, .values = core::VariantJson::fromJson(options), .asset = {}, .value = {}};
    if (manager.handsOut<std::shared_ptr<assets::ContractAsset>>(type)) {
        source.value = manager.load<std::shared_ptr<assets::ContractAsset>>(type, path);
        source.asset = source.value;
    } else {
        source.asset = manager.hold(type, path);
    }

    return source;
}

Dimension ContractPrefabKind::readDimension(const Source& source) const {
    requireRunning(source);
    const std::uint32_t dimension = client.getDimension(describe(source));
    if (dimension != 2 && dimension != 3) {
        throw std::invalid_argument(std::format("The kind of prefab of the asset type \"{}\" answers the dimension {} for the asset \"{}\". A kind answers 2 or 3.", type, dimension, source.path));
    }

    return static_cast<Dimension>(dimension);
}

// The nodes that a failed call left under the parent go, and the loader keeps the listeners from the nodes until the whole asset stands.
Node ContractPrefabKind::build(const Source& source, NodeTree& tree, const Node& parent) const {
    const Node last = tree.getLastChild(parent);
    std::exception_ptr failure;
    try {
        requireRunning(source);
        const Node root = tree.findByKey(client.build(describe(source), {.tree = tree.getKey(), .parent = parent == Node{} ? 0 : parent.getKey(), .next = nullptr}));
        if (!root.isValid() || tree.getChildrenAfter(parent, last) != std::vector<Node>{root}) {
            throw std::invalid_argument(std::format("The kind of prefab of the asset type \"{}\" did not build the asset \"{}\" as one node under the parent that it was given. A kind adds one root there, with every other node below it, and answers with its key.", type, source.path));
        }

        return root;
    } catch (...) {
        failure = std::current_exception();
    }

    if (parent == Node{} || parent.isValid()) {
        for (Node& left : tree.getChildrenAfter(parent, last)) {
            left.destroy();
        }
    }

    std::rethrow_exception(failure);
}

void ContractPrefabKind::requireRunning(const Source& source) const {
    if (ended) {
        throw std::invalid_argument(std::format("The kind of prefab of the asset type \"{}\" was removed, so nothing builds the nodes of the asset \"{}\".", type, source.path));
    }
}

PrefabKindClient::Source ContractPrefabKind::describe(const Source& source) {
    return {.path = source.path, .options = source.values, .asset = source.value ? source.value->getValue() : HaylenInstance{}, .next = nullptr};
}

void ContractPrefabKind::retire(std::string_view path) noexcept {
    // clang-format off
    std::erase_if(entries, [path](const Entry& entry) {
        const std::shared_ptr<const PrefabContent> content = entry.content.lock();
        const bool changed = entry.source->path == path;
        if (changed && content) {
            content->retire();
        }

        return changed;
    });
    // clang-format on
}

} // namespace haylen::nodes
