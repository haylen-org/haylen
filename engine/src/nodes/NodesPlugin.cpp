#include "haylen/nodes/NodesPlugin.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "2d/nodes/ListenerComponent2D.hpp"
#include "2d/nodes/NodeObjects2D.hpp"
#include "3d/nodes/FollowComponent3D.hpp"
#include "3d/nodes/ListenerComponent3D.hpp"
#include "3d/nodes/MarkerComponent3D.hpp"
#include "3d/nodes/NodeObjects3D.hpp"
#include "3d/nodes/Origins3DService.hpp"
#include "3d/nodes/PathComponent3D.hpp"
#include "3d/nodes/PathFollowerComponent3D.hpp"
#include "3d/nodes/SoundComponent3D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/nodes/ComponentTypesClient.hpp"
#include "haylen/nodes/NodeSerializer.hpp"
#include "haylen/nodes/Origins3DClient.hpp"
#include "haylen/nodes/Prefab.hpp"
#include "haylen/nodes/PrefabKindsClient.hpp"
#include "haylen/nodes/PrefabsClient.hpp"
#include "haylen/nodes/TreesClient.hpp"
#include "haylen/nodes/WorldsClient.hpp"
#include "nodes/ComponentTypesService.hpp"
#include "nodes/NodeObjects.hpp"
#include "nodes/PrefabBuild.hpp"
#include "nodes/PrefabKindsService.hpp"
#include "nodes/PrefabLoader.hpp"
#include "nodes/PrefabResolver.hpp"
#include "nodes/PrefabsService.hpp"
#include "nodes/TreesService.hpp"
#include "nodes/WorldsService.hpp"

namespace haylen::nodes {

NodesPlugin::NodesPlugin() : componentTypesService(std::make_unique<ComponentTypesService>(*this)), treesService(std::make_unique<TreesService>(*this)), worldsService(std::make_unique<WorldsService>(*this)), prefabsService(std::make_unique<PrefabsService>(*this)), prefabKindsService(std::make_unique<PrefabKindsService>(*this)), originsService(std::make_unique<nodes3d::Origins3DService>(*this)) {}

NodesPlugin::~NodesPlugin() = default;

void NodesPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.nodes");
    definition.setName("Nodes");
    definition.provide(*this);
    definition.provide(ComponentTypesClient::kName, componentTypesService->getObject());
    definition.provide(TreesClient::kName, treesService->getObject());
    definition.provide(WorldsClient::kName, worldsService->getObject());
    definition.provide(PrefabsClient::kName, prefabsService->getObject());
    definition.provide(PrefabKindsClient::kName, prefabKindsService->getObject());
    definition.provide(Origins3DClient::kName, originsService->getObject());
    definition.require(core::TypesClient::kName, typesObject);
    definition.require(core::EventsClient::kName, eventsObject);
    definition.require(audio::MixerClient::kName, mixerObject, core::PluginDefinition::Need::Optional);
    definition.hook<&NodesPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&NodesPlugin::buildPrefabs>(core::Stages::kPreUpdate);
    definition.hook<&NodesPlugin::beginStep>(core::Stages::kFixedUpdate, {.before = {"haylen.tweens", "haylen.scenes", "haylen.lua"}, .after = {}});
    definition.hook<&NodesPlugin::fixedUpdate>(core::Stages::kFixedUpdate, {.before = {}, .after = {"haylen.scenes"}});
    definition.hook<&NodesPlugin::blendSteps>(core::Stages::kUpdate, {.before = {"haylen.timers", "haylen.tweens", "haylen.scenes", "haylen.lua", "haylen.animation2d", "haylen.animation3d", "haylen.ui"}, .after = {}});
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
    treesService->start(engine, *objects2D, *objects3D);
    worldsService->start(engine);
    prefabsService->start(engine);
    prefabKindsService->start(engine);
    originsService->start(core::TypesClient(typesObject), core::EventsClient(eventsObject));

    addPrefabs(engine.getAssets());

    const auto paths = std::make_shared<nodes3d::PathComponent3D>(engine.getTypes());
    follows = std::make_shared<nodes3d::FollowComponent3D>(engine.getTypes());
    types.add(paths);
    types.add(std::make_shared<nodes3d::PathFollowerComponent3D>(engine.getTypes(), paths));
    types.add(std::make_shared<nodes3d::MarkerComponent3D>(engine.getTypes()));
    types.add(follows);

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
// A world that the app still holds, such as one in a global of a script, ends here, while the mixer and every other service that its components use still run.
void NodesPlugin::stop(core::Engine&) {
    prefabsService->stop();
    builds.clear();
    core::FailureList failures;
    // clang-format off
    worlds.forEach([&failures](World& world) {
        failures.attempt([&world] { world.destroy(); });
    });
    // clang-format on
    worlds.clear();
    worldsService->stop();
    prefabKindsService->stop();
    addedTypes.clear();
    phaseTypes.clear();
    toldEvents.clear();
    prefabKinds.setAssets(nullptr);
    assets = nullptr;
    clock = nullptr;
    failures.raise();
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

std::shared_ptr<NodeTree> NodesPlugin::findTree(std::uint64_t key) const {
    std::shared_ptr<NodeTree> found;
    // clang-format off
    static_cast<void>(worlds.any([&found, key](const World& world) {
        for (const Dimension dimension : World::kDimensions) {
            if (const std::shared_ptr<NodeTree> tree = world.findTree(dimension); tree && tree->getKey() == key) {
                found = tree;
            }
        }

        return found != nullptr;
    }));
    // clang-format on
    return found;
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
    return addedTypes.add(std::move(type), owner);
}

void NodesPlugin::addEntry(const std::shared_ptr<ComponentType>& type) {
    types.addExtension(type);
}

void NodesPlugin::removeEntry(const ComponentType& type) {
    forEachTree(false, [&type](NodeTree& tree) { tree.getComponents().removeType(type); });
    types.remove(type);
}

bool NodesPlugin::takeOver(ComponentType& held, ComponentType& added) {
    return held.takeOver(added);
}

void NodesPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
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
        if (tree && clock->canProcess(tree->getProcessMode()) && (tree->isBlending() || tree->getComponents().isAnimating())) {
            return true;
        }
    }

    return false;
}

// The nodes that draw between the steps go back to where the last step left them before anything of the step reads them. The origins move before anything of the step runs, so the tweens, the scenes, the physics and the components of one step all see one origin, and a step that plays again moves them at the same place.
void NodesPlugin::beginStep(core::Engine&, const core::Plugin::StageContext&) {
    // clang-format off
    forEachTree(true, [this](NodeTree& tree) {
        if (!clock->canProcess(tree.getProcessMode())) {
            return;
        }

        tree.beginStep();
        if (tree.getDimension() == Dimension::ThreeD) {
            static_cast<nodes3d::NodeTree3D&>(tree).followNode();
        }
    });
    // clang-format on
}

// The nodes take their places between the steps before anything of the update reads or moves them, also in the frames without a step.
void NodesPlugin::blendSteps(core::Engine&, const core::Plugin::StageContext&) {
    const auto share = static_cast<float>(clock->getInterpolation());
    // clang-format off
    forEachTree(true, [this, share](NodeTree& tree) {
        if (clock->canProcess(tree.getProcessMode())) {
            tree.blendSteps(share);
        }
    });
    // clang-format on
}

void NodesPlugin::fixedUpdate(core::Engine& engine, const core::Plugin::StageContext& context) {
    const float stepSeconds = context.step;
    run(engine, Phase::FixedUpdate, stepSeconds);
}

void NodesPlugin::update(core::Engine& engine, const core::Plugin::StageContext& context) {
    const float deltaSeconds = context.delta;
    run(engine, Phase::Update, deltaSeconds);
}

// The components that move nodes run before the scenes update late, so a camera of a scene follows a body where it is in this frame. The nodes that follow others run after every one of them, whichever plugin or script added it.
void NodesPlugin::moveNodes(core::Engine& engine, const core::Plugin::StageContext& context) {
    const float deltaSeconds = context.delta;
    run(engine, Phase::LateUpdate, deltaSeconds);
    run(*follows, Phase::LateUpdate, deltaSeconds);
    updateTrees(engine);
}

// What follows a node runs once the scenes and the scripts moved their last nodes of the frame.
void NodesPlugin::placeFollowers(core::Engine& engine, const core::Plugin::StageContext& context) {
    updateTrees(engine);
    const float deltaSeconds = context.delta;
    run(engine, Phase::AfterTransforms, deltaSeconds);
}

// The trees of paused worlds update too, since a paused scene still draws.
void NodesPlugin::updateTrees(core::Engine& engine) {
    core::JobSystem& jobs = engine.getJobs();
    forEachTree(false, [&jobs](NodeTree& tree) { tree.update(&jobs); });
}

// The types run one after the other in the order they registered, so what a type reads of an earlier one holds whatever order the nodes took their components in, and a script adds or removes types without changing the ones that this phase runs.
void NodesPlugin::run(core::Engine& engine, Phase phase, float seconds) {
    // A component asks for a change of the scenes in every frame in which its condition holds, as the hooks of a scene do.
    std::optional<core::SceneManager::FrameScope> scope;
    if (core::SceneManager* scenes = engine.findService<core::SceneManager>()) {
        scope.emplace(*scenes);
    }

    phaseTypes.clear();
    for (const std::shared_ptr<const ComponentType>& type : types.getTypes()) {
        if (type->runsIn(phase)) {
            phaseTypes.push_back(type);
        }
    }

    for (const std::shared_ptr<const ComponentType>& type : phaseTypes) {
        gatherQuestions(*type, phase, seconds);
        type->startPhase(phase, seconds);
        run(*type, phase, seconds);
        type->finishPhase(phase, seconds);
    }
}

void NodesPlugin::run(const ComponentType& type, Phase phase, float seconds) {
    runningPhase = true;
    core::FailureList failures;
    // clang-format off
    failures.attempt([&] {
        forEachTree(true, [this, &type, phase, seconds](NodeTree& tree) {
            if (clock->canProcess(tree.getProcessMode())) {
                runType(tree, type, phase, seconds);
            }
        });
    });
    // clang-format on
    runningPhase = false;
    failures.attempt([this] { deliverEvents(); });
    failures.raise();
}

void NodesPlugin::emit(const Component& component, std::string_view event, core::Variant value) {
    if (!value.canCross()) {
        throw std::invalid_argument(std::format("The event \"{}\" of a component tells an object. Tell a node by its key and any other object by its values.", event));
    }

    const Node& node = component.getNode();
    ComponentStore& components = node.getTree().getComponents();
    const ComponentType& type = *component.getType();
    if (!runningPhase) {
        components.emit(node, type, event, value);
        return;
    }

    static_cast<void>(components.locate(node, type));
    ComponentEvents::require(type, event);
    toldEvents.push_back({.component = component, .name = core::Names::intern(event), .value = std::move(value)});
}

// A listener may destroy the node of a later event, which nothing hears then.
void NodesPlugin::deliverEvents() {
    core::FailureList failures;
    std::swap(toldEvents, deliveredEvents);
    for (const ToldEvent& told : deliveredEvents) {
        if (told.component.isValid()) {
            failures.attempt([&] { told.component.getNode().getTree().getComponents().emit(told.component.getNode(), *told.component.getType(), core::Names::getText(told.name), told.value); });
        }
    }

    deliveredEvents.clear();
    failures.raise();
}

void NodesPlugin::gatherQuestions(const ComponentType& type, Phase phase, float seconds) {
    // clang-format off
    forEachTree(true, [this, &type, phase, seconds](NodeTree& tree) {
        if (clock->canProcess(tree.getProcessMode())) {
            tree.getComponents().gatherQuestions(type, phase, seconds);
        }
    });
    // clang-format on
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
