#include "haylen/nodes/NodesPlugin.hpp"

#include <memory>
#include <utility>
#include <vector>

#include "2d/nodes/ListenerComponent2D.hpp"
#include "2d/nodes/NodeObjects2D.hpp"
#include "3d/nodes/ListenerComponent3D.hpp"
#include "3d/nodes/NodeObjects3D.hpp"
#include "3d/nodes/SoundComponent3D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/nodes/ComponentTypesClient.hpp"
#include "haylen/nodes/Prefab.hpp"
#include "nodes/ComponentTypesService.hpp"
#include "nodes/NodeObjects.hpp"

namespace haylen::nodes {

NodesPlugin::NodesPlugin() : componentTypesService(std::make_unique<ComponentTypesService>(*this)) {}

NodesPlugin::~NodesPlugin() = default;

void NodesPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.nodes");
    definition.setName("Nodes");
    definition.provide(*this);
    definition.provide(ComponentTypesClient::kName, componentTypesService->getObject());
    definition.require(audio::MixerClient::kName, mixerObject, core::PluginDefinition::Need::Optional);
    definition.hook<&NodesPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&NodesPlugin::fixedUpdate>(core::Stages::kFixedUpdate);
    definition.hook<&NodesPlugin::update>(core::Stages::kUpdate);
    definition.hook<&NodesPlugin::lateUpdate>(core::Stages::kLateUpdate);
}

void NodesPlugin::start(core::Engine& engine) {
    clock = &engine.getClock();
    assetIds = &engine.getAssets().getIds();
    objects2D = std::make_unique<nodes2d::NodeObjects2D>(engine.getTypes());
    objects3D = std::make_unique<nodes3d::NodeObjects3D>(engine.getTypes());
    componentTypesService->start(engine, *objects2D, *objects3D);

    // clang-format off
    engine.getAssets().addType<std::shared_ptr<Prefab>, std::shared_ptr<Prefab>, Prefab>({
        .name = "prefab",
        .extensions = {".prefab"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) {
            return std::make_shared<Prefab>(Prefab::parse(core::Json::parse(request.bytes.begin(), request.bytes.end())));
        },
        .finalize = [](std::shared_ptr<Prefab> decoded, const assets::Manager::Request&) { return decoded; },
    }, getLifetime());
    // clang-format on

    // The listeners of 2D and 3D nodes place the listener of whichever mixer the app runs and the sounds of 3D nodes play through it, and an app without audio has none.
    if (const audio::MixerClient mixer(mixerObject); mixer.isPresent()) {
        types.add(std::make_shared<nodes2d::ListenerComponent2D>(engine.getTypes(), mixer));
        types.add(std::make_shared<nodes3d::ListenerComponent3D>(engine.getTypes(), mixer));
        types.add(std::make_shared<nodes3d::SoundComponent3D>(engine.getTypes(), mixer, engine.getAssets()));
    }
}

// The types that apps and plugins added leave with the stop, since a type that a script describes holds functions of the Lua state, which closes before the plugin goes away.
void NodesPlugin::stop(core::Engine&) {
    worlds.clear();
    for (const std::shared_ptr<OwnedType>& owned : ownedTypes) {
        owned->plugin = nullptr;
        owned->ownerEnd.disconnect();
        types.remove(owned->getType());
    }

    ownedTypes.clear();
    phaseTypes.clear();
    clock = nullptr;
}

std::shared_ptr<World> NodesPlugin::createWorld() {
    auto world = std::make_shared<World>(*this, ++worldCount, World::Passkey{});
    worlds.add(world);
    return world;
}

// The trees of an engine save the assets of their components by the ids of the package of the engine.
std::shared_ptr<NodeTree> NodesPlugin::createTree(Dimension dimension) const {
    std::shared_ptr<NodeTree> tree;
    if (dimension == Dimension::TwoD) {
        tree = nodes2d::NodeTree2D::create();
    } else {
        tree = nodes3d::NodeTree3D::create();
    }

    tree->getComponents().setAssetIds(assetIds);
    return tree;
}

core::Connection NodesPlugin::addComponentType(std::shared_ptr<const ComponentType> type, core::Lifetime owner) {
    types.add(type);
    auto owned = std::make_shared<OwnedType>(*this, std::move(type));
    if (owner.hasOwner()) {
        // clang-format off
        owned->ownerEnd = owner.onEnd([weak = std::weak_ptr<OwnedType>(owned)] {
            if (const std::shared_ptr<OwnedType> held = weak.lock()) {
                held->disconnect();
            }
        });
        // clang-format on
    }

    ownedTypes.push_back(owned);
    return core::Connection(owned);
}

void NodesPlugin::OwnedType::disconnect() {
    NodesPlugin* nodes = std::exchange(plugin, nullptr);
    if (nodes == nullptr) {
        return;
    }

    ownerEnd.disconnect();
    nodes->removeComponentType(*type);
}

// The link of the type goes last, since it holds the type that the trees and the registry let go of, and the caller of `OwnedType::disconnect` holds the link until it returns.
void NodesPlugin::removeComponentType(const ComponentType& type) {
    forEachTree(false, [&type](NodeTree& tree) { tree.getComponents().removeType(type); });
    types.remove(type);
    std::erase_if(ownedTypes, [&type](const std::shared_ptr<OwnedType>& owned) { return &owned->getType() == &type; });
}

void NodesPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool NodesPlugin::isMoving() const {
    return clock != nullptr && worlds.any([this](const World& world) { return isAnimating(world); });
}

bool NodesPlugin::isAnimating(const World& world) const {
    if (world.isPaused()) {
        return false;
    }

    for (const Dimension dimension : World::kDimensions) {
        const std::shared_ptr<NodeTree> tree = world.findTree(dimension);
        if (tree && clock->canProcess(tree->getProcessMode()) && tree->getComponents().isAnimating()) {
            return true;
        }
    }

    return false;
}

void NodesPlugin::fixedUpdate(core::Engine&, const core::Plugin::StageContext& context) {
    const float stepSeconds = context.step;
    run(Phase::FixedUpdate, stepSeconds);
}

void NodesPlugin::update(core::Engine&, const core::Plugin::StageContext& context) {
    const float deltaSeconds = context.delta;
    run(Phase::Update, deltaSeconds);
}

// The trees update after their late components, which are the last to move nodes in the frame.
void NodesPlugin::lateUpdate(core::Engine& engine, const core::Plugin::StageContext& context) {
    const float deltaSeconds = context.delta;
    run(Phase::LateUpdate, deltaSeconds);
    core::JobSystem& jobs = engine.getJobs();
    forEachTree(false, [&jobs](NodeTree& tree) { tree.update(&jobs); });
}

void NodesPlugin::run(Phase phase, float seconds) {
    // clang-format off
    forEachTree(true, [this, phase, seconds](NodeTree& tree) {
        if (clock->canProcess(tree.getProcessMode())) {
            tree.getComponents().run(phase, seconds);
        }
    });
    // clang-format on

    phaseTypes.clear();
    for (const std::shared_ptr<const ComponentType>& type : types.getTypes()) {
        if (type->runsIn(phase)) {
            phaseTypes.push_back(type);
        }
    }

    for (const std::shared_ptr<const ComponentType>& type : phaseTypes) {
        type->finishPhase(phase, seconds);
    }
}

} // namespace haylen::nodes
