#include "haylen/core/Engine.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "core/EngineState.hpp"
#include "core/kernel/FrameRunner.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "core/kernel/PluginScope.hpp"
#include "core/kernel/StageHooksService.hpp"
#include "haylen/assets/AssetsClient.hpp"
#include "haylen/assets/TypesClient.hpp"
#include "haylen/content/PackSourcesClient.hpp"
#include "haylen/core/AppClient.hpp"
#include "haylen/core/AppConfigClient.hpp"
#include "haylen/core/ErrorScreensClient.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/ExecutorClient.hpp"
#include "haylen/core/FrameThread.hpp"
#include "haylen/core/FramesClient.hpp"
#include "haylen/core/JobsClient.hpp"
#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/PluginsClient.hpp"
#include "haylen/core/ProfilerClient.hpp"
#include "haylen/core/SnapshotStoresClient.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/core/SnapshotsClient.hpp"
#include "haylen/core/StageHooksClient.hpp"
#include "haylen/core/StartHoldsClient.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/debug/ProfileScope.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/PresenterClient.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/AppTextField.hpp"
#include "haylen/input/GamepadMotion.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/PlayerInput.hpp"
#include "haylen/input/PointerEmulation.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/io/FileSystemsClient.hpp"
#include "haylen/io/FilesClient.hpp"
#include "haylen/io/MountsClient.hpp"
#include "haylen/platform/BackgroundHoldsClient.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/Displays.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Outputs.hpp"
#include "haylen/platform/SafeAreaClient.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemClient.hpp"
#include "haylen/platform/UserDataClient.hpp"
#include "platform/EmbeddedScope.hpp"
#include "platform/EnginePlatform.hpp"
#include "platform/RuntimeServices.hpp"
#include "plugins/BuiltInPlugins.hpp"

namespace haylen::core {

PluginSet Engine::createPlugins(const Setup& setup, Application& application, std::span<const AppPlugins::BuiltIn> builtIns, const AppConfig::EnginePlugins& engine, std::span<const AppPlugins::Entry> appPlugins, std::shared_ptr<const io::Package> package) {
    PluginSet set(setup.kernel);
    set.setPackage(std::move(package));
    if (setup.embedded) {
        platform::EmbeddedScope::withhold(set);
    }

    plugins::BuiltInPlugins::addAll(set, setup, builtIns, engine.add);
    for (const AppPlugins::Entry& plugin : appPlugins) {
        set.add(plugin.id, plugin.entry);
    }

    application.configurePlugins(set);
    plugins::BuiltInPlugins::checkAdded(set, engine.add);

    // A plugin that the app removes takes the optional plugins that build on it along, and an optional plugin that the program does not link is not in the set to remove.
    for (const std::string& id : plugins::BuiltInPlugins::withDependents(engine.remove)) {
        if (!set.contains(id) && plugins::BuiltInPlugins::isOptional(id)) {
            continue;
        }

        if (!set.contains(id)) {
            throw std::invalid_argument(std::format("The \"engine.remove\" list of \"haylen.json\" names the plugin \"{}\", which the app does not have. Name a plugin of the engine or of the app, such as \"haylen.video\".", id));
        }

        set.remove(id);
    }

    // A choice of a plugin of the process reached the plugins of the process with the entry of that plugin, before any package opened.
    const PluginScope* process = setup.kernel.getScope();
    for (const auto& [service, id] : engine.choose) {
        if (process != nullptr && std::ranges::any_of(process->getMembers(), [&id](const PluginScope::Member& member) { return member.getId() == id; })) {
            continue;
        }

        set.choose(service, id);
    }

    return set;
}

std::string Engine::findPluginRemoval(std::span<const std::string> removed, std::string_view plugin) {
    return plugins::BuiltInPlugins::findRemoval(removed, plugin);
}

bool Engine::provides(std::string_view service) noexcept {
    static constexpr std::array<std::string_view, 23> kServices{kService, AppClient::kName, PluginsClient::kName, AppConfigClient::kName, TypesClient::kName, EventsClient::kName, JobsClient::kName, FramesClient::kName, ProfilerClient::kName, StartHoldsClient::kName, SnapshotsClient::kName, SnapshotStoresClient::kName, StageHooksClient::kName, ErrorScreensClient::kName, io::FileSystemsClient::kName, io::FilesClient::kName, io::MountsClient::kName, assets::TypesClient::kName, assets::AssetsClient::kName, content::PackSourcesClient::kName, platform::DisplaysClient::kName, platform::SafeAreaClient::kName, graphics::PresenterClient::kName};
    return std::ranges::find(kServices, service) != kServices.end();
}

Engine::Engine(const Setup& setup, std::unique_ptr<gpu::Device> device, std::shared_ptr<io::Package> package, AppConfig config, std::unique_ptr<Application> application, PluginSet plugins) {
    if (!package || !application) {
        throw std::invalid_argument("The engine needs a package and an application.");
    }

    plugins.check(PluginDefinition::Scope::Engine);
    state = std::make_unique<EngineState>(setup, std::move(package), std::move(config), std::move(application), std::move(plugins));
    EngineState& current = *state;
    for (const std::string& service : current.pluginSet.getWithheld()) {
        current.services.withhold(service);
    }

    if (setup.embedded) {
        platform::EmbeddedScope::provide(current.services, setup);
    }

    FrameThread::set(std::this_thread::get_id());
    addEvents(current.types);
    current.frameRunner = std::make_unique<FrameRunner>(*this, current);

    // The job system comes first because asset loading, the services and the runtimes of scripts all run on its scheduler, on the threads of the executor that a plugin of the process provides, if any. A job runs once, so the app restarts after its failure instead of resuming without what the job would have done.
    const ExecutorClient executor = platform::RuntimeServices::find<ExecutorClient>(current.services);
    // clang-format off
    current.jobs = std::make_unique<JobSystem>([this](const std::string& message) {
        const PhaseScope scope(*this, Phase::Lifecycle);
        reportError(message);
    }, JobSystem::Workers::Processors, executor);
    // clang-format on
    current.graphics = std::make_unique<graphics::Device>(std::move(device), *current.jobs);

    // An app without an identifier, such as the screen of an app that did not load, keeps no files, so it never reaches the storage of another app.
    if (current.config.identifier.empty()) {
        current.storage = std::make_unique<storage::UserStorage>(*current.jobs, std::filesystem::path{}, std::function<void()>{}, std::string(kNoIdentityRefusal));
    } else {
        const platform::UserDataClient userData = platform::RuntimeServices::require<platform::UserDataClient>(current.services);
        const std::string_view directory = userData.getFolder(current.config.identifier);
        const std::filesystem::path folder(std::u8string(directory.begin(), directory.end()));
        current.storage = std::make_unique<storage::UserStorage>(*current.jobs, folder, [userData] { userData.persist(); }, std::string(userData.getRefusal()));
    }

    current.platform = std::make_unique<platform::EnginePlatform>(*this, current);
    current.composer = std::make_unique<graphics::FrameComposer>(*current.graphics, *current.jobs, current.unseen);
    if (current.outer) {
        current.composer->joinFrames(current.outer->composer, [this] { renderInOuter(); });
    }

    current.assets = std::make_unique<assets::Manager>(current.package, *current.jobs, current.events);
    current.content = std::make_unique<content::ContentManager>(*this, current.package, current.config);

    current.platform->readWindow();

    // The engine, its plugin set and the services of the contract that belong to one engine are services of the engine, and the plugins of the process start their parts of the engine with its own plugins.
    LifetimesService& lifetimes = current.kernel.getLifetimes();
    current.appService = std::make_unique<AppService>(*this);
    current.appConfigService = std::make_unique<AppConfigService>(current.config);
    current.typesService = std::make_unique<TypesService>(current.types);
    current.eventsService = std::make_unique<EventsService>(current.events, current.types, lifetimes);
    current.jobsService = std::make_unique<JobsService>(*current.jobs, lifetimes);
    current.framesService = std::make_unique<FramesService>(current.frames, lifetimes);
    current.profilerService = std::make_unique<ProfilerService>(current.profiler, lifetimes, *current.jobs);
    current.startHoldsService = std::make_unique<StartHoldsService>(current.startHolds, lifetimes);
    current.snapshotsService = std::make_unique<SnapshotsService>(current.snapshots, lifetimes);
    current.snapshotStoresService = std::make_unique<SnapshotStoresService>(current.events, lifetimes);
    current.filesService = std::make_unique<io::FilesService>(current.package);
    current.mountsService = std::make_unique<io::MountsService>(current.package, Owners(current.kernel));
    current.fileSystemsService = std::make_unique<io::FileSystemsService>(current.package, Owners(current.kernel));
    current.assetTypesService = std::make_unique<assets::TypesService>(*current.assets, Owners(current.kernel));
    current.assetsService = std::make_unique<assets::AssetsService>(*current.assets, Owners(current.kernel));
    current.packSourcesService = std::make_unique<content::PackSourcesService>(*current.content, *current.jobs, Owners(current.kernel));
    current.services.set(kService, {nullptr, this});
    current.services.set(PluginsClient::kName, current.pluginsService.getObject());
    current.services.set(AppClient::kName, current.appService->getObject());
    current.services.set(AppConfigClient::kName, current.appConfigService->getObject());
    current.services.set(TypesClient::kName, current.typesService->getObject());
    current.services.set(EventsClient::kName, current.eventsService->getObject());
    current.services.set(JobsClient::kName, current.jobsService->getObject());
    current.services.set(FramesClient::kName, current.framesService->getObject());
    current.services.set(ProfilerClient::kName, current.profilerService->getObject());
    current.services.set(StartHoldsClient::kName, current.startHoldsService->getObject());
    current.services.set(SnapshotsClient::kName, current.snapshotsService->getObject());
    current.services.set(SnapshotStoresClient::kName, current.snapshotStoresService->getObject());
    current.services.set(io::FilesClient::kName, current.filesService->getObject());
    current.services.set(io::FileSystemsClient::kName, current.fileSystemsService->getObject());
    current.services.set(io::MountsClient::kName, current.mountsService->getObject());
    current.services.set(assets::TypesClient::kName, current.assetTypesService->getObject());
    current.services.set(assets::AssetsClient::kName, current.assetsService->getObject());
    current.services.set(content::PackSourcesClient::kName, current.packSourcesService->getObject());
    current.services.set(platform::DisplaysClient::kName, current.displaysService.getObject());
    current.services.set(graphics::PresenterClient::kName, current.composer->getPresenterObject());
    current.platform->getSafeArea().start(TypesClient(current.typesService->getObject()), EventsClient(current.eventsService->getObject()));
    current.services.set(platform::SafeAreaClient::kName, current.platform->getSafeArea().getObject());
    current.stageHooksService = std::make_unique<StageHooksService>(lifetimes.getClient());
    current.services.set(StageHooksClient::kName, current.stageHooksService->getObject());
    current.errorScreensService = std::make_unique<ErrorScreensService>(*this, lifetimes.getClient());
    current.services.set(ErrorScreensClient::kName, current.errorScreensService->getObject());

    // Every service of the engine is in place before the scope, since the scope stacks the wrappers of the plugins over the services that it finds.
    // The parts that the plugins of the process start in each engine belong to the app of the window, so an embedded app starts none of them.
    current.plugins = std::make_unique<PluginScope>(current.pluginSet, current.services, current.embedded ? nullptr : current.kernel.getScope());
    current.plugins->setMarkers(&current.frames);
    // The plugins of the app wrap the presenter of the engine as their scope starts, so the frames go through the presenter that the scope resolved.
    current.composer->setPresenter(platform::RuntimeServices::require<graphics::PresenterClient>(current.services));
    current.pluginsService.setScope(current.plugins.get());
    current.stageHooksService->setScope(current.plugins.get());
}

Engine::EntryScope::EntryScope(const Engine& owner, std::string_view stage) noexcept : engine(owner), entered(owner.state->entryObservers.size()) {
    for (std::size_t index = 0; index < entered; ++index) {
        engine.state->entryObservers[index]->enter(stage);
    }
}

Engine::EntryScope::~EntryScope() {
    for (std::size_t index = entered; index > 0; --index) {
        engine.state->entryObservers[index - 1]->leave();
    }
}

void Engine::addEntryObserver(std::shared_ptr<EntryObserver> observer) {
    state->entryObservers.push_back(std::move(observer));
}

// The end of the engine counts as the stop of the app, so the code of the app that runs while the plugins let go of it, such as its finalizers, is timed like the rest of the stop.
Engine::~Engine() {
    const EntryScope entry(*this, "stop");
    stop();

    // Everything that holds values of the scripts of the app lets go before the plugin that runs them closes their runtime, including work still queued on the pools, the operations of the user storage finish, and the worker pools stop before the plugins, assets and GPU resources that their work still references. The job system drops what is posted from then on, so what the closing runtime and the services after it post is dropped at once, and it outlives every service that holds it.
    EngineState& current = *state;
    current.frameQueue.clear();
    current.events.clear();
    current.assets->cancelAll();
    current.packSourcesService.reset();
    current.content.reset();
    current.platform->shutdown();
    if (const std::exception_ptr failure = current.storage->drain()) {
        Log::error("{}", Failure::from(failure).message);
    }

    current.jobs->stop();

    // The plugins first let go of the objects of one another, so a plugin that runs scripts closes their runtime while every plugin still exists, and then they go in reverse order. The motion of gamepads, the audio and the assets outlive it, since its owners still end their requests while it closes.
    current.errorScreensService->hide();
    current.pluginsService.setScope(nullptr);
    current.plugins.reset();
    current.errorScreensService.reset();
    current.stageHooksService.reset();
    current.assetsService.reset();
    current.assetTypesService.reset();
    current.fileSystemsService.reset();
    current.mountsService.reset();
    current.filesService.reset();
    current.jobsService.reset();
    current.assets.reset();
    current.composer.reset();
    current.graphics->collectGarbage();
    current.graphics.reset();
}

// The plugins start before the call of the host is timed, so a plugin that observes the calls of the host, such as the execution budget of a Lua app in development, times the start of the app from its beginning.
void Engine::start() {
    EngineState& current = *state;
    if (current.started) {
        return;
    }

    current.started = true;
    current.starting = true;

    current.platform->applyWindowOptions();

    // A plugin or an application that fails to start shows the error screen instead of taking the process down.
    const PhaseScope scope(*this, Phase::Lifecycle);

    try {
        for (PluginScope::Member& member : current.plugins->getMembers()) {
            current.plugins->start(member);
            current.events.emit(PluginStarted{.id = member.getId()});
        }

        const EntryScope entry(*this, "start");
        if (current.startHolds.isHeld()) {
            current.applicationPending = true;
            current.starting = false;
            return;
        }

        startApplication();
    } catch (const std::exception& exception) {
        reportError(exception);
    }
}

void Engine::startApplication() {
    EngineState& current = *state;
    current.applicationPending = false;
    current.starting = true;
    current.application->start(*this);
    current.events.emit(AppStarted{});
    current.starting = false;
}

StartHolds& Engine::getStartHolds() noexcept {
    return state->startHolds;
}

Snapshots& Engine::getSnapshots() noexcept {
    return state->snapshots;
}

void Engine::stop() {
    const EntryScope entry(*this, "stop");
    EngineState& current = *state;
    if (!current.started) {
        return;
    }

    current.started = false;
    const PhaseScope scope(*this, Phase::Lifecycle);

    // Stopping runs app code that may fail like any other, and every part still stops so nothing holds values of the scripts of the app once their runtime closes.
    // clang-format off
    const auto attempt = [this](const auto& step) {
        try {
            step();
        } catch (const std::exception& exception) {
            reportError(exception);
        }
    };
    // clang-format on

    attempt([&current] { current.events.emit(AppStopping{}); });
    attempt([this, &current] { current.application->stop(*this); });

    current.composer->dropFrame();
    current.waitingFrame.reset();
    current.composer->cancelScreenReads();
    current.graphics->cancelReads();
    current.graphics->cancelCapture();

    std::vector<PluginScope::Member>& members = current.plugins->getMembers();
    for (auto member = members.rbegin(); member != members.rend(); ++member) {
        if (!member->isStarted()) {
            continue;
        }

        attempt([&current, member] { current.plugins->stop(*member); });
        attempt([&current, member] { current.events.emit(PluginStopped{.id = member->getId()}); });
    }
}

// The frame runs its stages in order, and the frame runner of the kernel holds the parts of each stage.
void Engine::frame(double frameSeconds) {
    const EntryScope entry(*this, "frame");
    EngineState& current = *state;
    if (!current.running) {
        return;
    }

    FrameRunner& runner = *current.frameRunner;
    platform::EnginePlatform& platform = *current.platform;
    handWaitingInput();
    handPostedInput();

    // The failures of realtime entries, such as the callbacks of the audio device, reach the log from the frame, since their threads cannot allocate.
    platform::BoundaryGuard::reportRealtime();

    // Native UI that covered or uncovered the app since the last frame changes its state before the frame decides whether it is halted, and the screen that the app asked for reaches the platform once the cover holds.
    try {
        platform.beginFrame();
    } catch (const std::exception& exception) {
        reportError(exception);
    }

    // A halted app lets no time pass, and an app in the background draws nothing. A covered app draws one frame once the cover began, which shows it covered and stays on screen, and no more while the cover lasts, and an opaque screen of a plugin hides the app, which draws nothing under it. A window without area, such as a canvas that its page hides, shows nothing, so the app draws nothing and lays nothing out until it has an area again.
    finishRestoring();
    const bool restoring = current.restoringGraphics;
    const bool halted = platform.isHalted() || restoring;
    const bool hidden = platform.isHidden();
    const bool taking = platform.isTakingFrames();

    // A system that suspends apps in the background runs no work on the GPU there. The app around an embedded app takes the work of both.
    current.composer->holdWork(hidden && !current.embedded && findClient<platform::BackgroundHoldsClient>().isPresent());
    runner.beginFrame(platform.canDraw() && !restoring);
    current.clock.advance(halted ? 0.0 : frameSeconds, getWindow().getFrameRate());
    const double delta = current.clock.getDelta();

    debug::Profiler& profiler = current.profiler;
    profiler.beginFrame(frameSeconds);
    current.frames.beginFrame(current.clock.getUnscaledDelta(), platform.canDraw());
    current.lifecycleFailed = false;

    // The presenter hears the moments of the frame, such as the latency reduction of a GPU vendor that measures the time from the input to the screen.
    const graphics::PresenterClient presenter = current.composer->getPresenter();
    const std::uint64_t number = current.frames.getMarker().frame;
    presenter.mark(graphics::PresenterClient::FrameMarker::SimulationStart, number);

    try {
        runner.runPlatformStage(delta);
    } catch (const std::exception& exception) {
        reportError(exception);
    }

    presenter.mark(graphics::PresenterClient::FrameMarker::InputSample, number);
    runner.runInputStage(delta);

    try {
        if (current.errorScreensService->isShowing()) {
            current.errorScreensService->update();
        } else if (current.errorScreen) {
            current.errorScreen->update();
        }

        // Decoded assets create their GPU resources within the upload budget of the frame, so a burst of loads never stalls it, and before the event loop runs, so the promises they settle resume their coroutines in this frame. An app in the background finishes them only while it plays there.
        if (platform.isFinishingLoads() && current.assets->finalizePending()) {
            requestRedraw();
        }

        runner.runEventLoop(frameSeconds);
        const bool updating = runner.takeUpdate(taking);

        if (!hidden) {
            runner.runPreUpdateStage(delta);
        }

        if (!current.errorScreen && !halted && updating) {
            runner.updateApp(delta);
        } else if (!current.errorScreen && !halted) {
            current.clock.skipFixedSteps();
        }

    } catch (const std::exception& exception) {
        reportError(exception);
    }

    presenter.mark(graphics::PresenterClient::FrameMarker::SimulationEnd, number);
    if (runner.isDrawing()) {
        runner.drawFrame();
    } else if (!restoring) {
        runner.submitWork();
    }

    // The deferred code of an embedded app may change what its frame draws, so it runs once the app around it rendered the frame.
    if (current.composer->isWaiting()) {
        current.waitingFrame = frameSeconds;
        profiler.pauseFrame();
        return;
    }

    endFrame(frameSeconds);
}

void Engine::loseGraphics(std::unique_ptr<gpu::Device> standIn) {
    EngineState& current = *state;
    current.composer->dropFrame();
    current.composer->dropWork();
    current.waitingFrame.reset();
    current.graphicsLost = std::chrono::steady_clock::now();
    reportFailures(current.graphics->releaseGpu(std::move(standIn)));
}

void Engine::loseGraphicsObjects(gpu::Device& standIn) {
    EngineState& current = *state;
    current.composer->dropFrame();
    current.composer->dropWork();
    current.waitingFrame.reset();
    current.graphicsLost = std::chrono::steady_clock::now();
    reportFailures(current.graphics->releaseObjects(standIn));
}

void Engine::restoreGraphics(std::unique_ptr<gpu::Device> device) {
    state->graphics->restore(std::move(device));
    refillGraphics();
}

void Engine::reportGraphicsChanged(gpu::Api api) {
    const EntryScope entry(*this, "event");
    EngineState& current = *state;
    runReporting([&current, api] { current.events.emit(graphics::Device::GraphicsChanged{.api = api}); });
}

void Engine::refillGraphics() {
    EngineState& current = *state;
    current.restoringGraphics = true;
    reportFailures(current.graphics->refill());
    current.assets->restore();
    current.restoringTold = std::chrono::steady_clock::now();
    Log::info("The app has a new GPU device {:.1f} seconds after it lost the one before, and loads its assets again before it goes on, {} of them.", getSecondsSinceLoss(), current.assets->getRestoring().size());
}

double Engine::getSecondsSinceLoss() const noexcept {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - state->graphicsLost).count();
}

// An app that stands still for long says what it stands still for, since nothing on the screen tells.
void Engine::reportRestoring() {
    EngineState& current = *state;
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    if (now - current.restoringTold < kRestoringReport) {
        return;
    }

    current.restoringTold = now;
    const std::vector<std::string>& paths = current.assets->getRestoring();
    if (paths.empty()) {
        Log::warning("The app stands still since it lost its GPU device {:.0f} seconds ago, and waits for the levels of its textures and models.", getSecondsSinceLoss());
        return;
    }

    Log::warning("The app stands still since it lost its GPU device {:.0f} seconds ago, and waits for its assets, {} of them, first for \"{}\".", getSecondsSinceLoss(), paths.size(), paths.front());
}

void Engine::reportFailures(const std::vector<std::exception_ptr>& failures) {
    for (const std::exception_ptr& failure : failures) {
        runReporting([&failure] { std::rethrow_exception(failure); });
    }
}

// The app hears that its graphics came back in the frame that plays on, before anything of it updates or draws.
void Engine::finishRestoring() {
    EngineState& current = *state;
    if (!current.restoringGraphics) {
        return;
    }

    if (current.assets->isRestoring() || current.graphics->isRestoringLevels()) {
        reportRestoring();
        return;
    }

    current.restoringGraphics = false;
    requestRedraw();
    const graphics::Device::GraphicsRestored restored = current.graphics->describeRestored();
    Log::info("The app goes on {:.1f} seconds after it lost its GPU device. What came back empty is for the app to draw again: textures {}, render targets {}, buffers {}.", getSecondsSinceLoss(), restored.textures.size(), restored.renderTargets.size(), restored.buffers.size());
    runReporting([&current, &restored] { current.events.emit(restored); });
}

bool Engine::isFrameWaiting() const noexcept {
    return state->waitingFrame.has_value();
}

// The frame renders inside the frame of the app around it, which goes on whatever fails here.
void Engine::renderInOuter() {
    // clang-format off
    state->outer->run([this] {
        const EntryScope entry(*this, "frame");
        EngineState& current = *state;
        current.profiler.resumeFrame();
        try {
            const debug::ProfileScope scope(current.profiler, "submit");
            current.composer->renderFrame();
        } catch (const std::exception& exception) {
            reportError(exception);
        }

        current.profiler.pauseFrame();
    });
    // clang-format on
}

void Engine::completeFrame() {
    EngineState& current = *state;
    if (!current.waitingFrame) {
        return;
    }

    const EntryScope entry(*this, "frame");
    const double frameSeconds = *std::exchange(current.waitingFrame, std::nullopt);
    current.composer->dropFrame();
    current.profiler.resumeFrame();
    if (current.frameRunner->isDrawing()) {
        current.frameRunner->finishDrawing();
    } else {
        current.frameRunner->finishWork();
    }

    endFrame(frameSeconds);
}

void Engine::endFrame(double frameSeconds) {
    EngineState& current = *state;
    if (!current.frameRunner->isDrawing()) {
        current.frameRunner->runEndFrameStage();
    }

    // Deferred signal slots and queued events run last, after everything the frame did, so what they change shows in the next frame.
    try {
        if (current.frameQueue.size() > 0) {
            requestRedraw();
        }

        current.frameQueue.flush();
    } catch (const std::exception& exception) {
        reportError(exception);
    }

    current.graphics->streamLevels(current.frameRunner->isDrawing());
    current.graphics->collectGarbage();
    current.graphics->followSpareMemory(frameSeconds);
    current.graphics->followShaderCode(frameSeconds);
    current.graphics->followPipelines(frameSeconds);

    if (input::PlayerInput* input = findService<input::PlayerInput>()) {
        input->endFrame();
    }

    current.frames.endFrame(current.frameRunner->isDrawing());
    current.profiler.endFrame();
}

// The input of the player turns the mouse and the fingers into the device the app asked for, which may turn one event into several. An engine without a provider of `input::PlayerInput` takes no input of the player.
void Engine::handleEvent(const platform::Event& event) {
    const EntryScope entry(*this, "event");
    takeEvent(event);
}

void Engine::postInput(const platform::Event& event) {
    if (!event.isInput()) {
        throw std::invalid_argument(std::format("The event \"{}\" is no input of the player, so the app cannot post it.", EnumNames<platform::Event::Type>::name(event.type)));
    }

    state->postedInput.push_back(event);
    state->postedInput.back().posted = true;
}

// The moves of the fingers go on where the fingers are at the refresh that the frame belongs to. The app around an embedded app placed them already.
void Engine::handWaitingInput() {
    EngineState& current = *state;
    input::PlayerInput* input = findService<input::PlayerInput>();
    if (input == nullptr) {
        return;
    }

    for (const platform::Event& event : input->takeWaiting(current.embedded ? 0 : current.clock.getRefreshTime())) {
        dispatchEvent(event);
    }
}

// The input posted since the last frame reaches the player as the input of the platform does before a frame, also input that its handling posts for the next one.
void Engine::handPostedInput() {
    EngineState& current = *state;
    std::swap(current.postedInput, current.handedInput);
    for (const platform::Event& event : current.handedInput) {
        takeEvent(event);
    }

    current.handedInput.clear();
}

// An input that the system gave no time, such as one that an app posts, was taken now.
void Engine::takeEvent(const platform::Event& event) {
    std::optional<platform::Event> timed;
    if (event.isInput() && event.time == 0) {
        timed = event;
        timed->time = getInputTime();
    }

    const platform::Event& taken = timed ? *timed : event;
    input::PlayerInput* input = findService<input::PlayerInput>();
    if (input == nullptr) {
        dispatchEvent(taken);
        return;
    }

    for (const platform::Event& converted : input->convert(taken)) {
        dispatchEvent(converted);
    }
}

// Every event of the platform may change what the app shows, so it asks an app that redraws on change for the next frame. The reports and the pointers of outputs on other displays belong to the outputs, apart from the input of the window.
void Engine::dispatchEvent(const platform::Event& event) {
    EngineState& current = *state;
    requestRedraw();

    if (event.output != 0) {
        runReporting([&current, &event] { current.platform->receive(event); });
        return;
    }

    if (input::PlayerInput* input = findService<input::PlayerInput>()) {
        input->receive(event);
    }

    // The error screen of the engine takes the input of the stopped app, so its actions work even when a plugin fails on the same event, while the screen of a plugin hears it through the filters of the input.
    if (current.errorScreen && !current.errorScreensService->isShowing()) {
        current.errorScreen->handleEvent(event);
    }

    runReporting([&current, &event] { current.platform->receive(event); });
}

void Engine::setPaused(bool value) {
    EngineState& current = *state;
    if (current.clock.isPaused() == value) {
        return;
    }

    current.clock.setPaused(value);
    if (value) {
        current.events.emit(Paused{});
        return;
    }

    current.events.emit(Unpaused{});
}

bool Engine::isPaused() const noexcept {
    return state->clock.isPaused();
}

Engine::AppState Engine::getAppState() const noexcept {
    return state->platform->getAppState();
}

Engine::NetworkState Engine::getNetworkState() const noexcept {
    return state->platform->getNetworkState();
}

bool Engine::isAppCovered() const noexcept {
    return state->platform->isAppCovered();
}

bool Engine::isHalted() const noexcept {
    return state->platform->isHalted();
}

const AppConfig::Lifecycle& Engine::getLifecycle() const noexcept {
    return state->platform->getOptions();
}

void Engine::setLifecycle(const AppConfig::Lifecycle& value) {
    state->platform->setOptions(value);
}

void Engine::setBackgroundAudio(bool value) {
    state->platform->setBackgroundAudio(value);
}

bool Engine::isBackgroundAudio() const noexcept {
    return state->platform->isBackgroundAudio();
}

bool Engine::isWindowAttached() const noexcept {
    return state->platform->isWindowAttached();
}

std::string_view Engine::getLaunchReason() const noexcept {
    return state->platform->getLaunchReason();
}

Engine::AppVariant Engine::getAppVariant() const noexcept {
    return state->appVariant;
}

bool Engine::isEmbedded() const noexcept {
    return state->embedded;
}

const std::optional<Engine::Budget>& Engine::getBudget() const noexcept {
    return state->budget;
}

void Engine::setSafeAreaSimulation(std::optional<platform::SafeAreaSimulation> value) {
    state->platform->setSafeAreaSimulation(std::move(value));
}

const std::optional<platform::SafeAreaSimulation>& Engine::getSafeAreaSimulation() const noexcept {
    return state->platform->getSafeAreaSimulation();
}

std::optional<platform::Fold> Engine::getFold() const {
    return state->platform->getFold();
}

std::span<const math::Rect2D> Engine::getCutouts() const noexcept {
    return state->platform->getCutouts();
}

bool Engine::isScreenRound() const noexcept {
    return state->platform->isRound();
}

platform::Ambient Engine::getAmbient() const noexcept {
    return state->platform->getAmbient();
}

void Engine::setFoldSimulation(std::optional<platform::FoldSimulation> value) {
    state->platform->setFoldSimulation(std::move(value));
}

const std::optional<platform::FoldSimulation>& Engine::getFoldSimulation() const noexcept {
    return state->platform->getFoldSimulation();
}

const math::Insets& Engine::getReservedInsets() const noexcept {
    return state->platform->getReservedInsets();
}

std::vector<platform::NativePlugin> Engine::getNativePlugins() const {
    return state->platform->getNativePlugins();
}

std::vector<std::string> Engine::getNativeParts() const {
    return state->platform->getNativeParts();
}

void Engine::setStatusBarColor(std::optional<math::Color> value) noexcept {
    state->platform->setStatusBarColor(value);
}

std::optional<math::Color> Engine::getStatusBarColor() const noexcept {
    return state->platform->getStatusBarColor();
}

void Engine::setBackLeavesApp(bool value) noexcept {
    state->platform->setBackLeavesApp(value);
}

bool Engine::canBackLeaveApp() const noexcept {
    return state->platform->canBackLeaveApp();
}

// The listeners of the question are code of the app that may fail, and a failure shows the error screen, which takes the press.
bool Engine::isBackCaptured() {
    const EntryScope entry(*this, "back");
    EngineState& current = *state;
    if (!current.platform->canBackLeaveApp() || (current.errorScreen && current.recoverable)) {
        return true;
    }

    try {
        return current.events.ask(BackRequested{});
    } catch (const std::exception& exception) {
        reportError(exception);
        return true;
    }
}

void Engine::setRedraw(platform::Window::Redraw value) noexcept {
    state->frameRunner->setRedraw(value);
}

platform::Window::Redraw Engine::getRedraw() const noexcept {
    return state->frameRunner->getRedraw();
}

void Engine::requestRedraw() noexcept {
    state->frameRunner->requestRedraw();
}

bool Engine::isFrameComplete() const noexcept {
    return state->frameRunner->isFrameComplete();
}

bool Engine::isUnseen() const noexcept {
    return state->unseen;
}

std::uint64_t Engine::getInputTime() const {
    return state->inputClock();
}

bool Engine::isDrawing() const noexcept {
    return state->frameRunner->isDrawing();
}

Engine::PhaseScope::PhaseScope(Engine& owner, Phase value) noexcept : engine(owner), previous(owner.state->phase), exceptions(std::uncaught_exceptions()) {
    owner.state->phase = value;
}

Engine::PhaseScope::~PhaseScope() {
    EngineState& current = *engine.state;
    if (current.phase == Phase::Lifecycle && std::uncaught_exceptions() > exceptions) {
        current.lifecycleFailed = true;
    }

    current.phase = previous;
}

Engine::Phase Engine::getPhase() const noexcept {
    return state->phase;
}

void Engine::reportError(const std::exception& exception) {
    EngineState& current = *state;
    const bool lifecycle = current.phase == Phase::Lifecycle || std::exchange(current.lifecycleFailed, false);

    // The error screen keeps the first error, and every later one still reaches the log.
    if (current.errorScreen) {
        if (current.laterError != exception.what()) {
            current.laterError = exception.what();
            Log::error("{}", current.laterError);
        }
        return;
    }

    const auto* scriptError = dynamic_cast<const core::AppError*>(&exception);
    showError(scriptError != nullptr ? *scriptError : core::AppError(exception.what()), !lifecycle);
}

void Engine::cancel(const core::AppError& error) {
    EngineState& current = *state;
    current.cancelled = true;
    current.recovering = false;
    current.errorScreensService->hide();
    current.errorScreen.reset();
    showError(error, false);
}

bool Engine::isCancelled() const noexcept {
    return state->cancelled;
}

void Engine::showError(const core::AppError& error, bool resumable) {
    EngineState& current = *state;
    current.errorScreen = std::make_unique<ErrorScreen>(*this, error, resumable);
    current.laterError.clear();

    Log::error("{}", current.errorScreen->getReport());
    current.errorPhase = current.starting ? std::string_view("startup") : EnumNames<Phase>::name(current.phase);

    // An error ends the start of the app, so the errors after a recovery name the phase they happen in.
    current.starting = false;

    current.platform->reportError(getErrorRecord());
    current.errorScreensService->show(current.errorScreen->getError(), current.errorScreen->getReport(), current.errorPhase, resumable);
    current.events.post(AppErrorRaised{.error = current.errorScreen->getError(), .phase = current.errorPhase});
}

void Engine::reportError(const std::string& message) {
    reportError(core::AppError(message));
}

const core::AppError* Engine::getError() const noexcept {
    return state->errorScreen ? &state->errorScreen->getError() : nullptr;
}

Json Engine::getErrorRecord() const {
    if (!state->errorScreen) {
        return nullptr;
    }
    Json record = state->errorScreen->getError().toJson();
    record["phase"] = state->errorPhase;
    return record;
}

bool Engine::isErrorResumable() const noexcept {
    return state->errorScreen && state->errorScreen->isResumable();
}

bool Engine::clearError() noexcept {
    EngineState& current = *state;
    if (!current.errorScreen || !current.errorScreen->isResumable()) {
        return false;
    }

    current.errorScreensService->hide();
    current.errorScreen.reset();
    current.recovering = false;
    current.platform->leaveError();
    return true;
}

void Engine::setRecoverable(bool value) noexcept {
    state->recoverable = value;
}

bool Engine::isRecoverable() const noexcept {
    return state->recoverable && !state->cancelled;
}

void Engine::recover() noexcept {
    state->recovering = state->errorScreen != nullptr && !state->cancelled;
}

// The listeners of appRecovered run before the app updates again, so a scene that failed in every frame is gone before it would fail again.
void Engine::leaveErrorScreen() {
    EngineState& current = *state;
    current.recovering = false;
    const AppRecovered recovered{.error = current.errorScreen->getError(), .phase = current.errorPhase};
    current.errorScreensService->hide();
    current.errorScreen.reset();
    current.events.emit(recovered);
}

void Engine::requestRestart() noexcept {
    state->restartRequested = true;
}

bool Engine::isRestartRequested() const noexcept {
    return state->restartRequested;
}

void Engine::requestLaunch(Launch launch) {
    std::error_code error;
    if (!std::filesystem::exists(launch.package, error)) {
        throw std::invalid_argument("No app package is at \"" + launch.package.string() + "\". Launch a folder or a zip file that holds \"haylen.json\".");
    }

    if (launch.address && launch.address->find("://") == std::string::npos) {
        throw std::invalid_argument("The address \"" + *launch.address + "\" of the launch holds no \"://\". Name the address that the package came from, such as \"https://example.com/apps/garden.zip\".");
    }

    if (!launch.developmentServer.empty()) {
        platform::DevelopmentSession::checkServer(launch.developmentServer);
    }

    state->launchRequest = std::move(launch);
}

const std::optional<Engine::Launch>& Engine::getLaunchRequest() const noexcept {
    return state->launchRequest;
}

const Engine::ShaderHost* Engine::getShaderHost() const noexcept {
    return state->launches.getShaders().getHost();
}

std::shared_ptr<const Engine::ShaderHost> Engine::getOfferedShaders() const {
    return state->launches.getShaders().offer(state->package.getAppPackage(), state->config);
}

bool Engine::isLaunched() const noexcept {
    return state->launches.isLaunched();
}

bool Engine::hasNativeAccess() const noexcept {
    return state->launches.hasNativeAccess();
}

platform::DevelopmentSession* Engine::getDevelopmentSession() const noexcept {
    return state->launches.getDevelopmentSession();
}

std::span<const std::string> Engine::getLaunchArguments() const noexcept {
    return state->launches.getArguments();
}

void Engine::quit(std::uint8_t status) {
    state->running = false;
    state->exitStatus = status;
    state->window.requestQuit();
}

bool Engine::isRunning() const noexcept {
    return state->running;
}

std::uint8_t Engine::getExitStatus() const noexcept {
    return state->exitStatus;
}

const AppConfig& Engine::getConfig() const noexcept {
    return state->config;
}

platform::Window& Engine::getWindow() noexcept {
    return state->window;
}

std::string_view Engine::getPlatformName() const noexcept {
    return platform::RuntimeServices::find<platform::SystemClient>(state->services).getName();
}

io::Package& Engine::getPackage() noexcept {
    return state->package;
}

storage::UserStorage& Engine::getStorage() noexcept {
    return *state->storage;
}

void Engine::captureScreen(graphics::Device::ReadCallback done, core::Lifetime owner) {
    state->composer->readScreen(std::move(done), std::move(owner));
}

JobSystem& Engine::getJobs() noexcept {
    return *state->jobs;
}

debug::Profiler& Engine::getProfiler() noexcept {
    return state->profiler;
}

FrameClock& Engine::getClock() noexcept {
    return state->clock;
}

EventBus& Engine::getEvents() noexcept {
    return state->events;
}

TypeRegistry& Engine::getTypes() noexcept {
    return state->types;
}

Frames& Engine::getFrames() noexcept {
    return state->frames;
}

FrameQueue& Engine::getFrameQueue() noexcept {
    return state->frameQueue;
}

graphics::Device& Engine::getGraphics() noexcept {
    return *state->graphics;
}

graphics::FrameComposer& Engine::getFrameComposer() noexcept {
    return *state->composer;
}

graphics::ScreenCanvas& Engine::getScreenCanvas() {
    return state->composer->getScreenCanvas();
}

content::ContentManager& Engine::getContent() noexcept {
    return *state->content;
}

assets::Manager& Engine::getAssets() noexcept {
    return *state->assets;
}

platform::Bridge& Engine::getPlatform() noexcept {
    return state->platform->getBridge();
}

platform::System& Engine::getSystem() noexcept {
    return state->platform->getSystem();
}

platform::Displays& Engine::getDisplays() noexcept {
    return state->platform->getDisplays();
}

platform::Outputs& Engine::getOutputs() noexcept {
    return state->platform->getOutputs();
}

platform::Accessibility& Engine::getAccessibility() noexcept {
    return state->platform->getAccessibility();
}

platform::Screens& Engine::getScreens() noexcept {
    return state->platform->getScreens();
}

Kernel& Engine::getKernel() noexcept {
    return state->kernel;
}

const HaylenKernel& Engine::getInterface() const noexcept {
    return state->services.getInterface();
}

HaylenObject Engine::findObject(HaylenName service) const noexcept {
    return state->services.find(service).value_or(HaylenObject{});
}

void Engine::throwMissingService(std::string_view service) {
    throw std::logic_error(std::format("No plugin of the engine provides the service \"{}\". Add the plugin that provides it to the plugin set of the app.", service));
}

const Engine::EventLoopPoll& Engine::getEventLoopPoll() const noexcept {
    return state->frameRunner->getEventLoopPoll();
}

// The events of the engine and of the services it owns register before any service or plugin publishes one.
void Engine::addEvents(TypeRegistry& types) {
    types.add<AppStarted>();
    types.add<AppActive>();
    types.add<AppInactive>();
    types.add<AppBackground>();
    types.add<MemoryReclaim>();
    types.add<AppLowMemory>();
    types.add<AppQuitRequested>();
    types.add<AppStopping>();
    types.add<AppError::Frame>();
    types.add<AppErrorRaised>();
    types.add<AppRecovered>();
    types.add<BackgroundTaskStarted>();
    types.add<BackgroundTaskEnded>();
    types.add<FileOpened>();
    types.add<FilesDragged>();
    types.add<FilesDropped>();
    types.add<LinkOpened>();
    types.add<Paused>();
    types.add<Unpaused>();
    types.add<PluginStarted>();
    types.add<PluginStopped>();
    types.add<WindowResized>();
    types.add<WindowAttached>();
    types.add<WindowDetached>();
    types.add<WindowFocusGained>();
    types.add<WindowFocusLost>();
    types.add<WindowFullscreenChanged>();
    types.add<WindowOrientationChanged>();
    types.add<WindowSafeAreaChanged>();
    types.add<WindowFoldChanged>();
    types.add<WindowCutoutsChanged>();
    types.add<AmbientChanged>();
    types.add<WindowMoved>();
    types.add<KeyboardShown>();
    types.add<KeyboardHidden>();
    types.add<GamepadConnected>();
    types.add<GamepadDisconnected>();
    types.add<NetworkOnline>();
    types.add<NetworkOffline>();
    types.add<AudioFocusChanged>();
    types.add<AudioServicesReset>();
    types.add<BackRequested>();
    types.add<PackageChanged>();
    types.add<graphics::Device::GraphicsRestored>();
    types.add<graphics::Device::GraphicsChanged>();
    platform::Displays::addEvents(types);
    platform::Outputs::addEvents(types);
    platform::System::addEvents(types);
    platform::Accessibility::addEvents(types);
    assets::Manager::addEvents(types);
    content::ContentManager::addEvents(types);
    types.add<Snapshots::ResimulationChanged>();
}

} // namespace haylen::core
