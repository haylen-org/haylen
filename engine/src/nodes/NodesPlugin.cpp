#include "haylen/nodes/NodesPlugin.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "2d/nodes/ListenerComponent2D.hpp"
#include "2d/nodes/NodeObjects2D.hpp"
#include "3d/nodes/ListenerComponent3D.hpp"
#include "3d/nodes/NodeObjects3D.hpp"
#include "3d/nodes/Origins3DService.hpp"
#include "3d/nodes/SoundComponent3D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/nodes/ComponentTypesClient.hpp"
#include "haylen/nodes/NodeSerializer.hpp"
#include "haylen/nodes/Origins3DClient.hpp"
#include "haylen/nodes/Prefab.hpp"
#include "nodes/ComponentTypesService.hpp"
#include "nodes/NodeObjects.hpp"
#include "nodes/PrefabBuild.hpp"
#include "nodes/PrefabLoader.hpp"
#include "nodes/PrefabResolver.hpp"

namespace haylen::nodes {

NodesPlugin::NodesPlugin() : componentTypesService(std::make_unique<ComponentTypesService>(*this)), originsService(std::make_unique<nodes3d::Origins3DService>(*this)) {}

NodesPlugin::~NodesPlugin() = default;

void NodesPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.nodes");
    definition.setName("Nodes");
    definition.provide(*this);
    definition.provide(ComponentTypesClient::kName, componentTypesService->getObject());
    definition.provide(Origins3DClient::kName, originsService->getObject());
    definition.require(core::TypesClient::kName, typesObject);
    definition.require(core::EventsClient::kName, eventsObject);
    definition.require(audio::MixerClient::kName, mixerObject, core::PluginDefinition::Need::Optional);
    definition.hook<&NodesPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&NodesPlugin::buildPrefabs>(core::Stages::kPreUpdate);
    definition.hook<&NodesPlugin::followOrigins>(core::Stages::kFixedUpdate, {.before = {"haylen.tweens", "haylen.scenes", "haylen.lua"}, .after = {}});
    definition.hook<&NodesPlugin::fixedUpdate>(core::Stages::kFixedUpdate, {.before = {}, .after = {"haylen.scenes"}});
    definition.hook<&NodesPlugin::update>(core::Stages::kUpdate);
    definition.hook<&NodesPlugin::moveNodes>(core::Stages::kLateUpdate);
    definition.hook<&NodesPlugin::placeFollowers>(core::Stages::kLateUpdate, {.before = {}, .after = {"haylen.scenes", "haylen.lua"}});
}

void NodesPlugin::start(core::Engine& engine) {
    clock = &engine.getClock();
    assets = &engine.getAssets();
    assetIds = &assets->getIds();
    objects2D = std::make_unique<nodes2d::NodeObjects2D>(engine.getTypes());
    objects3D = std::make_unique<nodes3d::NodeObjects3D>(engine.getTypes());
    componentTypesService->start(engine, *objects2D, *objects3D);
    originsService->start(core::TypesClient(typesObject), core::EventsClient(eventsObject));

    addPrefabs(engine.getAssets());
    engine.getEvents().on<core::Engine::PackageChanged>([this](const core::Engine::PackageChanged&, core::EventBus::Event&) { reloading = true; }, {.channel = {}, .priority = core::EventBus::kBeforeApp, .once = false, .owner = getLifetime(), .filter = {}});

    // The listeners of 2D and 3D nodes place the listener of whichever mixer the app runs and the sounds of 3D nodes play through it, and an app without audio has none.
    if (const audio::MixerClient mixer(mixerObject); mixer.isPresent()) {
        types.add(std::make_shared<nodes2d::ListenerComponent2D>(engine.getTypes(), mixer));
        types.add(std::make_shared<nodes3d::ListenerComponent3D>(engine.getTypes(), mixer));
        types.add(std::make_shared<nodes3d::SoundComponent3D>(engine.getTypes(), mixer, engine.getAssets()));
    }
}

// A file loads the prefabs and the models that it names before its nodes come together, and a file that changes gives its new nodes to the next instances of every file that names it.
void NodesPlugin::addPrefabs(assets::Manager& manager) {
    prefabKinds.setAssets(&manager);
    // clang-format off
    const auto parse = [](const assets::Manager::Request& request) {
        return Prefab::parse(core::Json::parse(request.bytes.begin(), request.bytes.end()), request.inMemory ? std::string() : request.path);
    };
    manager.addType<std::shared_ptr<Prefab>, std::shared_ptr<Prefab>, Prefab>({
        .name = "prefab",
        .extensions = {".prefab"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [parse](assets::Manager::Request& request) { return std::make_shared<Prefab>(parse(request)); },
        .finalize = [this](std::shared_ptr<Prefab> decoded, const assets::Manager::Request&) {
            static_cast<void>(decoded->getContent(prefabKinds));
            return decoded;
        },
        .reload = [parse](const std::shared_ptr<Prefab>& prefab, assets::Manager::Request& request) { prefab->reload(parse(request)); },
        .dependencies = [this](const std::shared_ptr<Prefab>& decoded, const assets::Manager::Request&) {
            std::vector<assets::Manager::Dependency> needed;
            for (const std::string& path : decoded->getPrefabs()) {
                needed.push_back(prefabKinds.getDependency(path));
            }

            return needed;
        },
    }, getLifetime());
    prefabKinds.add({
        .assetType = "prefab",
        .open = [this, &manager](std::string_view path, const core::Json&) {
            const auto prefab = manager.load<std::shared_ptr<Prefab>>("prefab", path);
            return PrefabContent::Use{.content = prefab->getContent(prefabKinds), .asset = prefab};
        },
    }, getLifetime());
    // clang-format on
}

// The types that apps and plugins added leave with the stop, since a type that a script describes holds functions of the Lua state, which closes before the plugin goes away.
void NodesPlugin::stop(core::Engine&) {
    builds.clear();
    worlds.clear();
    for (const std::shared_ptr<OwnedType>& waiting : waitingTypes) {
        waiting->plugin = nullptr;
        waiting->ownerEnd.disconnect();
    }

    waitingTypes.clear();
    reloading = false;
    for (const std::shared_ptr<OwnedType>& owned : ownedTypes) {
        owned->plugin = nullptr;
        owned->ownerEnd.disconnect();
        types.remove(owned->getType());
    }

    ownedTypes.clear();
    phaseTypes.clear();
    prefabKinds.setAssets(nullptr);
    assets = nullptr;
    clock = nullptr;
}

std::shared_ptr<World> NodesPlugin::createWorld() {
    auto world = std::make_shared<World>(*this, ++worldCount, World::Passkey{});
    worlds.add(world);
    return world;
}

std::shared_ptr<const PrefabContent> NodesPlugin::createContent(std::string path, core::Json options, Dimension dimension, PrefabContent::Build build) {
    const std::shared_ptr<World> sample = createWorld();
    PrefabNode root = PrefabResolver::read(NodeSerializer::save(build(*sample->getTree(dimension), {})));
    sample->destroy();
    return PrefabContent::create({.path = std::move(path), .options = std::move(options), .dimension = dimension, .root = std::move(root), .build = std::move(build)});
}

void NodesPlugin::instantiateAsync(std::shared_ptr<const Prefab> prefab, const std::shared_ptr<NodeTree>& tree, InstanceOptions options, InstanceCallback done) {
    if (assets == nullptr) {
        throw std::logic_error("The nodes plugin does not run, so no prefab can build over frames.");
    }

    NodeSerializer::validateOverrides(options.overrides);
    PrefabLoader::requireTarget(*tree, options.parent, prefab->getDimension());
    options.parent = options.parent.isValid() ? options.parent : Node{};
    builds.push_back(std::make_shared<PrefabBuild>(*this, *assets, std::move(prefab), tree, std::move(options), std::move(done)));
}

void NodesPlugin::setBuildBudget(double seconds) {
    if (!(seconds >= 0.0)) {
        throw std::invalid_argument("The build budget cannot be negative.");
    }

    buildBudget = seconds;
}

bool NodesPlugin::holdsTree(const NodeTree& tree) const {
    return worlds.any([&tree](const World& world) { return world.findTree(tree.getDimension()).get() == &tree; });
}

// A build that waits for its assets leaves the time to those after it. Code of the app that hears a build may start others, so the list is read by index and each build is held while it runs.
void NodesPlugin::buildPrefabs(core::Engine&, const core::Plugin::StageContext&) {
    if (builds.empty()) {
        return;
    }

    const auto start = std::chrono::steady_clock::now();
    const std::chrono::duration<double> budget(buildBudget);
    bool spent = false;
    for (std::size_t index = 0; index < builds.size() && !spent; ++index) {
        const std::shared_ptr<PrefabBuild> build = builds[index];
        PrefabBuild::Progress progress = PrefabBuild::Progress::Stepped;
        while (progress == PrefabBuild::Progress::Stepped && !spent) {
            progress = build->advance();
            spent = progress != PrefabBuild::Progress::Waiting && std::chrono::steady_clock::now() - start >= budget;
        }
    }

    std::erase_if(builds, [](const std::shared_ptr<PrefabBuild>& build) { return build->isEnded(); });
}

// The trees of an engine save the assets of their components by the ids of the package of the engine.
std::shared_ptr<NodeTree> NodesPlugin::createTree(Dimension dimension, std::uint32_t world) const {
    std::shared_ptr<NodeTree> tree;
    if (dimension == Dimension::TwoD) {
        tree = nodes2d::NodeTree2D::create();
    } else {
        const std::shared_ptr<nodes3d::NodeTree3D> tree3D = nodes3d::NodeTree3D::create();
        originsService->watch(*tree3D, world);
        tree = tree3D;
    }

    tree->getComponents().setAssetIds(assetIds);
    return tree;
}

core::Connection NodesPlugin::addComponentType(std::shared_ptr<ComponentType> type, core::Lifetime owner) {
    // clang-format off
    const auto named = [&type](const std::shared_ptr<OwnedType>& owned) {
        return type != nullptr && owned->type->getName() == type->getName();
    };
    // clang-format on
    const bool waits = reloading && std::ranges::any_of(ownedTypes, named) && std::ranges::none_of(waitingTypes, named);
    if (!waits) {
        types.add(type);
    }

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

    (waits ? waitingTypes : ownedTypes).push_back(owned);
    return core::Connection(owned);
}

void NodesPlugin::OwnedType::disconnect() {
    NodesPlugin* nodes = std::exchange(plugin, nullptr);
    if (nodes == nullptr) {
        return;
    }

    ownerEnd.disconnect();
    nodes->removeComponentType(*this);
}

// The link of the type goes last, since it holds the type that the trees and the registry let go of, and the caller of `OwnedType::disconnect` holds the link until it returns.
void NodesPlugin::removeComponentType(OwnedType& owned) {
    // clang-format off
    const auto isOwned = [&owned](const std::shared_ptr<OwnedType>& held) {
        return held.get() == &owned;
    };
    const auto named = [&owned](const std::shared_ptr<OwnedType>& held) {
        return held->type->getName() == owned.type->getName();
    };
    // clang-format on
    if (std::erase_if(waitingTypes, isOwned) != 0) {
        return;
    }

    std::shared_ptr<OwnedType> successor;
    if (const auto found = std::ranges::find_if(waitingTypes, named); found != waitingTypes.end()) {
        successor = *found;
        waitingTypes.erase(found);
        ownedTypes.push_back(successor);
    }

    // The type that goes on stays in the registry and in the trees, and the link of the added type holds it from here on.
    if (successor && owned.type->takeOver(*successor->type)) {
        successor->type = owned.type;
        std::erase_if(ownedTypes, isOwned);
        return;
    }

    const ComponentType& type = *owned.type;
    forEachTree(false, [&type](NodeTree& tree) { tree.getComponents().removeType(type); });
    types.remove(type);
    if (successor && successor->isConnected()) {
        types.add(successor->type);
    }

    std::erase_if(ownedTypes, isOwned);
}

void NodesPlugin::endReload(core::Engine& engine) {
    reloading = false;
    for (const std::shared_ptr<OwnedType>& waiting : std::exchange(waitingTypes, {})) {
        waiting->plugin = nullptr;
        waiting->ownerEnd.disconnect();
        engine.reportError(ComponentTypes::describeTaken(waiting->type->getName()));
    }
}

void NodesPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (reloading) {
        endReload(engine);
    }

    if (!builds.empty() || isMoving()) {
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

// The origins move before anything of the step runs, so the tweens, the scenes, the physics and the components of one step all see one origin, and a step that plays again moves them at the same place.
void NodesPlugin::followOrigins(core::Engine&, const core::Plugin::StageContext&) {
    // clang-format off
    forEachTree(true, [this](NodeTree& tree) {
        if (tree.getDimension() == Dimension::ThreeD && clock->canProcess(tree.getProcessMode())) {
            static_cast<nodes3d::NodeTree3D&>(tree).followNode();
        }
    });
    // clang-format on
}

void NodesPlugin::fixedUpdate(core::Engine&, const core::Plugin::StageContext& context) {
    const float stepSeconds = context.step;
    run(Phase::FixedUpdate, stepSeconds);
}

void NodesPlugin::update(core::Engine&, const core::Plugin::StageContext& context) {
    const float deltaSeconds = context.delta;
    run(Phase::Update, deltaSeconds);
}

// The components that move nodes run before the scenes update late, so a camera of a scene follows a body where it is in this frame.
void NodesPlugin::moveNodes(core::Engine& engine, const core::Plugin::StageContext& context) {
    const float deltaSeconds = context.delta;
    run(Phase::LateUpdate, deltaSeconds);
    updateTrees(engine);
}

// What follows a node runs once the scenes and the scripts moved their last nodes of the frame.
void NodesPlugin::placeFollowers(core::Engine& engine, const core::Plugin::StageContext& context) {
    updateTrees(engine);
    const float deltaSeconds = context.delta;
    run(Phase::AfterTransforms, deltaSeconds);
}

// The trees of paused worlds update too, since a paused scene still draws.
void NodesPlugin::updateTrees(core::Engine& engine) {
    core::JobSystem& jobs = engine.getJobs();
    forEachTree(false, [&jobs](NodeTree& tree) { tree.update(&jobs); });
}

// The types run one after the other in the order they registered, so what a type reads of an earlier one holds whatever order the nodes took their components in, and a script adds or removes types without changing the ones that this phase runs.
void NodesPlugin::run(Phase phase, float seconds) {
    phaseTypes.clear();
    for (const std::shared_ptr<const ComponentType>& type : types.getTypes()) {
        if (type->runsIn(phase)) {
            phaseTypes.push_back(type);
        }
    }

    for (const std::shared_ptr<const ComponentType>& type : phaseTypes) {
        // clang-format off
        forEachTree(true, [this, &type, phase, seconds](NodeTree& tree) {
            if (clock->canProcess(tree.getProcessMode())) {
                runType(tree, *type, phase, seconds);
            }
        });
        // clang-format on

        type->finishPhase(phase, seconds);
    }
}

void NodesPlugin::runType(NodeTree& tree, const ComponentType& type, Phase phase, float seconds) {
    if (tree.getDimension() != Dimension::ThreeD) {
        tree.getComponents().run(type, phase, seconds);
        return;
    }

    const nodes3d::NodeTree3D::HeldOrigin held(static_cast<nodes3d::NodeTree3D&>(tree), "its components run");
    tree.getComponents().run(type, phase, seconds);
}

} // namespace haylen::nodes
