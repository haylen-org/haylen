#include "nodes/PrefabBuild.hpp"

#include <algorithm>
#include <exception>
#include <iterator>
#include <optional>
#include <unordered_set>
#include <utility>

#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/LoadState.hpp"
#include "haylen/core/Result.hpp"
#include "nodes/PrefabResolver.hpp"

namespace haylen::nodes {

PrefabBuild::PrefabBuild(NodesPlugin& plugin, assets::Manager& manager, std::shared_ptr<const Prefab> source, std::weak_ptr<NodeTree> target, NodesPlugin::InstanceOptions values, NodesPlugin::InstanceCallback callback) : nodes(plugin), assets(manager), prefab(std::move(source)), tree(std::move(target)), options(std::move(values)), done(std::move(callback)) {
    origin = tree.lock()->getSpaceOrigin();
}

PrefabBuild::Progress PrefabBuild::advance() {
    if (ended) {
        return Progress::Ended;
    }

    if (!isWanted()) {
        if (loader) {
            loader->cancel();
        }

        finish(makeLostFailure());
        return Progress::Ended;
    }

    Progress progress = Progress::Ended;
    std::optional<core::Failure> failure;
    try {
        progress = step();
    } catch (const std::exception& error) {
        failure = core::Failure::from(error);
    }

    // The callbacks run code of the app, whose failure is no failure of the build.
    tellMissing();
    if (progress == Progress::Ended) {
        const Node root = failure ? Node{} : loader->getRoot();
        if (!failure && !root.isValid()) {
            failure = makeLostFailure();
        }

        finish(failure ? core::Result<Node>(std::move(*failure)) : core::Result<Node>(root));
    }

    return progress;
}

PrefabBuild::Progress PrefabBuild::step() {
    if (!started) {
        started = true;
        loadPrefabs();
        return Progress::Stepped;
    }

    if (isLoading()) {
        return Progress::Waiting;
    }

    if (!loader) {
        resolve();
        return Progress::Stepped;
    }

    const bool checking = !loader->isChecked();
    const bool complete = loader->advance();
    if (checking && loader->isChecked()) {
        loadAssets(loader->getAssets());
    }

    return complete ? Progress::Ended : Progress::Stepped;
}

bool PrefabBuild::isWanted() const {
    const std::shared_ptr<NodeTree> held = tree.lock();
    if (options.owner.isEnded() || !held || !nodes.holdsTree(*held)) {
        return false;
    }

    const bool rooted = !(options.parent == Node{});
    return (!rooted || options.parent.isValid()) && (!loader || !loader->hasLostRoot());
}

bool PrefabBuild::isLoading() const {
    bool waiting = false;
    for (const Load& load : loads) {
        if (const assets::LoadError* error = load.getError()) {
            throw *error;
        }

        waiting = waiting || load.getState() == assets::LoadState::Loading;
    }

    return waiting;
}

void PrefabBuild::loadPrefabs() {
    std::vector<std::string> paths = prefab->getPrefabs();
    std::ranges::copy(Prefab::findPrefabs(options.overrides), std::back_inserter(paths));
    for (const std::string& path : paths) {
        const assets::Manager::Dependency needed = nodes.getPrefabKinds().getDependency(path);
        load(needed.type, needed.path, needed.options);
    }
}

void PrefabBuild::resolve() {
    const PrefabKinds& kinds = nodes.getPrefabKinds();
    std::vector<MissingNode> found;
    std::vector<MissingNode>* const lost = options.onMissing ? &found : nullptr;
    std::shared_ptr<const PrefabNode> plan = PrefabResolver::instantiate(prefab->getContent(kinds, lost), options.overrides, kinds, lost);
    loader = std::make_unique<PrefabLoader>(tree.lock(), options.parent, std::move(plan), nodes.getComponentTypes(), PrefabLoader::Root::OffUntilComplete, origin);
    missing = std::move(found);
}

void PrefabBuild::tellMissing() {
    const std::vector<MissingNode> told = std::exchange(missing, {});
    for (const MissingNode& node : told) {
        if (!options.owner.isEnded()) {
            options.onMissing(node);
        }
    }
}

// Many nodes share an asset, such as the texture of every crate of a level, so each asset loads once.
void PrefabBuild::loadAssets(const std::vector<ComponentType::Asset>& needed) {
    std::unordered_set<std::string> seen;
    for (const ComponentType::Asset& asset : needed) {
        const std::string type = asset.type.empty() ? assets.getTypeForPath(assets.locate(asset.path)) : asset.type;
        if (seen.insert(type + '\n' + asset.path + '\n' + asset.options.dump()).second) {
            load(type, asset.path, asset.options);
        }
    }
}

void PrefabBuild::load(const std::string& type, const std::string& path, const core::Json& optionValues) {
    loads.push_back(assets.holdAsync(type, path, {.options = optionValues, .cancellation = loading.getLifetime()}));
}

core::Failure PrefabBuild::makeLostFailure() {
    return {.code = std::string(core::Failure::kCancelled), .message = "The world, the parent or the root of the prefab went before all of its nodes stood."};
}

void PrefabBuild::finish(core::Result<Node> result) {
    ended = true;
    loading.end();
    loads.clear();

    loader.reset();
    const NodesPlugin::InstanceCallback callback = std::move(done);
    done = nullptr;
    if (callback && !options.owner.isEnded()) {
        callback(std::move(result));
    }
}

} // namespace haylen::nodes
