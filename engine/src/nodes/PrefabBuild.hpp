#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "haylen/assets/Handle.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/MissingNode.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/Prefab.hpp"
#include "nodes/PrefabLoader.hpp"

namespace haylen::nodes {

// One instance of a prefab that the nodes plugin builds over frames: the prefabs and the models that it names load in the background, then its nodes are checked, then the assets of their components load in the background, and then its nodes join the tree one by one under a root that stays off until the last of them stands. A build that ends early takes its nodes away, so its tree never keeps a part of them.
class PrefabBuild final {
  public:
    enum class Progress : std::uint8_t {
        Stepped,
        Waiting,
        Ended,
    };

    // The plugin and the assets outlive the build.
    PrefabBuild(NodesPlugin& plugin, assets::Manager& manager, std::shared_ptr<const Prefab> source, std::weak_ptr<NodeTree> target, NodesPlugin::InstanceOptions values, NodesPlugin::InstanceCallback callback);

    // Takes one step on the frame thread, or tells that the build waits for assets. The step that ends the build calls back unless the owner ended.
    Progress advance();

    [[nodiscard]] bool isEnded() const noexcept {
        return ended;
    }

  private:
    using Load = assets::Handle<std::shared_ptr<void>>;

    // Whether the tree, the parent and the root that the build made still stand.
    [[nodiscard]] bool isWanted() const;

    // Whether an asset is still on its way. Throws the error of a load that failed.
    [[nodiscard]] bool isLoading() const;

    [[nodiscard]] Progress step();
    void loadPrefabs();
    void resolve();
    void loadAssets(const std::vector<ComponentType::Asset>& needed);
    void load(const std::string& type, const std::string& path, const core::Json& optionValues);

    // Tells the listener of the changes whose nodes the prefabs lack, before the first node joins the tree.
    void tellMissing();

    // The failure of a build whose world, parent or root went.
    [[nodiscard]] static core::Failure makeLostFailure();

    // Ends the build and calls back with the root or the failure.
    void finish(core::Result<Node> result);

    NodesPlugin& nodes;
    assets::Manager& assets;
    std::shared_ptr<const Prefab> prefab;
    std::weak_ptr<NodeTree> tree;
    NodesPlugin::InstanceOptions options;
    NodesPlugin::InstanceCallback done;

    // The loads end with the build, and keep their assets until the components of the nodes hold them.
    core::LifetimeSource loading;
    std::vector<Load> loads;
    std::vector<MissingNode> missing;
    std::unique_ptr<PrefabLoader> loader;
    math::DVec3 origin;
    bool started = false;
    bool ended = false;
};

} // namespace haylen::nodes
