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

#include "core/EmbeddedFiles.hpp"
#include "core/EngineState.hpp"
#include "core/kernel/FrameRunner.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "core/kernel/PluginScope.hpp"
#include "graphics/ViewportMapping.hpp"
#include "haylen/audio/Limiter.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/FramesClient.hpp"
#include "haylen/core/JobsClient.hpp"
#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/PluginsClient.hpp"
#include "haylen/core/ProfilerClient.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/StartHoldsClient.hpp"
#include "haylen/core/TimerScheduler.hpp"
#include "haylen/core/TweenManager.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/platform/Displays.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Outputs.hpp"
#include "haylen/platform/SafeAreaClient.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemClient.hpp"
#include "haylen/platform/UserDataClient.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/EnginePlatform.hpp"
#include "platform/RuntimeServices.hpp"
#include "plugins/BuiltInPlugins.hpp"

namespace haylen::core {

Engine::Claim::Claim() {
    if (getClaimed().exchange(true)) {
        throw std::logic_error("Only one engine can run at a time. Destroy the engine that runs before creating another.");
    }
}

Engine::Claim::~Claim() {
    getClaimed().store(false);
}

std::atomic<bool>& Engine::Claim::getClaimed() noexcept {
    static std::atomic<bool>& claimed = *new std::atomic<bool>(false);
    return claimed;
}

PluginSet Engine::createPlugins(platform::Host& host, Application& application, const AppConfig::EnginePlugins& engine) {
    PluginSet set(host.getKernel());
    plugins::BuiltInPlugins::addAll(set, host);
    application.configurePlugins(set);

    for (const std::string& id : engine.remove) {
        if (!set.contains(id)) {
            throw std::invalid_argument(std::format("The \"engine.remove\" list of \"haylen.json\" names the plugin \"{}\", which the app does not have. Name a plugin of the engine or of the app, such as \"haylen.video\".", id));
        }

        set.remove(id);
    }

    for (const auto& [service, id] : engine.choose) {
        set.choose(service, id);
    }

    return set;
}

bool Engine::provides(std::string_view service) noexcept {
    static constexpr std::array<std::string_view, 10> kServices{kService, PluginsClient::kName, TypesClient::kName, EventsClient::kName, JobsClient::kName, FramesClient::kName, ProfilerClient::kName, StartHoldsClient::kName, platform::DisplaysClient::kName, platform::SafeAreaClient::kName};
    return std::ranges::find(kServices, service) != kServices.end();
}

Engine::Engine(platform::Host& host, std::shared_ptr<io::Package> package, AppConfig config, std::unique_ptr<Application> application, PluginSet plugins) {
    if (!package || !application) {
        throw std::invalid_argument("The engine needs a package and an application.");
    }

    plugins.check(PluginDefinition::Scope::Engine);
    state = std::make_unique<EngineState>(host, std::move(package), std::move(config), std::move(application));
    EngineState& current = *state;
    ContractChecks::setFrameThread(std::this_thread::get_id());
    registerEvents(current.types);
    current.frameRunner = std::make_unique<FrameRunner>(*this, current);

    // The job system comes first because asset loading, the services and the runtimes of scripts all run on its scheduler. A job runs once, so the app restarts after its failure instead of resuming without what the job would have done.
    // clang-format off
    current.jobs = std::make_unique<JobSystem>([this](const std::string& message) {
        const PhaseScope scope(*this, Phase::Lifecycle);
        reportError(message);
    });
    // clang-format on
    current.graphics = std::make_unique<graphics::Device>(host.createGpuDevice(), *current.jobs);
    audio::Mixer::Setup audioSetup = host.getAudioSetup();
    audioSetup.session = current.config.audioSession;
    audioSetup.latency = current.config.audioOutput.latency;
    current.audio = std::make_unique<audio::Mixer>(audioSetup, *current.jobs);

    if (current.config.audioOutput.limiter) {
        current.audio->addBusEffect("master", std::make_shared<audio::Limiter>(audio::Limiter::Settings{}));
    }

    // An app without an identifier, such as the screen of an app that did not load, keeps no files, so it never reaches the storage of another app.
    if (current.config.identifier.empty()) {
        current.storage = std::make_unique<storage::UserStorage>(std::filesystem::path{}, std::function<void()>{}, std::string(kNoIdentityRefusal));
    } else {
        const platform::UserDataClient userData = platform::RuntimeServices::require<platform::UserDataClient>(host.getKernel());
        const std::string_view directory = userData.getDirectory(current.config.identifier);
        const std::filesystem::path folder(std::u8string(directory.begin(), directory.end()));
        current.storage = std::make_unique<storage::UserStorage>(folder, [userData] { userData.persist(); }, std::string(userData.getRefusal()));
    }

    current.platform = std::make_unique<platform::EnginePlatform>(*this, current);
    current.composer = std::make_unique<graphics::FrameComposer>(*current.graphics, *current.jobs);
    current.assets = std::make_unique<assets::Manager>(*current.package, *current.jobs, *current.graphics, current.events);
    current.content = std::make_unique<content::ContentManager>(*this, current.package, current.config);

    // Assets whose bytes are not on the device come down through the content manager before the asset manager reads them.
    content::ContentManager& contentManager = *current.content;
    // clang-format off
    current.assets->setAvailability({
        .isLocal = [&contentManager](std::string_view path) { return contentManager.isLocal(path); },
        .acquire = [&contentManager](std::vector<std::string> paths, assets::Manager::GroupProgress onProgress, std::function<void(std::string)> done) {
            contentManager.acquire(paths, [onProgress = std::move(onProgress)](const content::ContentManager::Progress& progress) {
                if (onProgress) {
                    onProgress(progress.totalBytes == 0 ? 1.0F : static_cast<float>(progress.receivedBytes) / static_cast<float>(progress.totalBytes));
                }
            }, [done = std::move(done)](std::optional<content::Error> error) { done(error ? error->what() : std::string()); });
        },
    });
    // clang-format on

    const std::span<const std::uint8_t> font = EmbeddedFiles::getDefaultFont();
    current.defaultFont = std::make_shared<text::TrueTypeFont>(*current.graphics, std::vector<std::uint8_t>(font.begin(), font.end()));

    current.pointerEmulation.setMouseAsTouch(current.config.input.mouseAsTouch);
    current.pointerEmulation.setTouchAsMouse(current.config.input.touchAsMouse);
    current.input.setScrollSpeed(current.config.input.scrollSpeed);

    current.viewportMapping = std::make_unique<graphics::ViewportMapping>(*this, current);
    current.platform->readWindow();

    // The engine, its plugin set and the services of the contract that belong to one engine are services of the engine, and the plugins of the process start their parts of the engine first.
    LifetimesService& lifetimes = current.kernel.getLifetimes();
    current.typesService = std::make_unique<TypesService>(current.types);
    current.eventsService = std::make_unique<EventsService>(current.events, current.types, lifetimes);
    current.jobsService = std::make_unique<JobsService>(*current.jobs, lifetimes);
    current.framesService = std::make_unique<FramesService>(current.frames, lifetimes);
    current.profilerService = std::make_unique<ProfilerService>(current.profiler, lifetimes, *current.jobs);
    current.startHoldsService = std::make_unique<StartHoldsService>(current.startHolds, lifetimes);
    current.services.set(kService, {nullptr, this});
    current.services.set(PluginsClient::kName, current.pluginsService.getObject());
    current.services.set(TypesClient::kName, current.typesService->getObject());
    current.services.set(EventsClient::kName, current.eventsService->getObject());
    current.services.set(JobsClient::kName, current.jobsService->getObject());
    current.services.set(FramesClient::kName, current.framesService->getObject());
    current.services.set(ProfilerClient::kName, current.profilerService->getObject());
    current.services.set(StartHoldsClient::kName, current.startHoldsService->getObject());
    current.services.set(platform::DisplaysClient::kName, current.displaysService.getObject());
    current.platform->getSafeArea().start(TypesClient(current.typesService->getObject()), EventsClient(current.eventsService->getObject()));
    current.services.set(platform::SafeAreaClient::kName, current.platform->getSafeArea().getObject());
    current.plugins = std::make_unique<PluginScope>(std::move(plugins), current.services, current.kernel.getScope());
    current.plugins->setMarkers(&current.frames);
    current.pluginsService.setScope(current.plugins.get());
}

Engine::EntryScope::EntryScope(const Engine& owner, std::string_view stage) noexcept : observer(owner.state->entryObserver) {
    if (observer != nullptr) {
        observer->enter(stage);
    }
}

Engine::EntryScope::~EntryScope() {
    if (observer != nullptr) {
        observer->leave();
    }
}

void Engine::setEntryObserver(EntryObserver* value) noexcept {
    state->entryObserver = value;
}

// The end of the engine counts as the stop of the app, so the code of the app that runs while the plugins let go of it, such as its finalizers, is timed like the rest of the stop.
Engine::~Engine() {
    const EntryScope entry(*this, "stop");
    stop();

    // Everything that holds values of the scripts of the app lets go before the plugin that runs them closes their runtime, including work still queued on the pools, and the worker pools stop before the plugins, assets and GPU resources that their work still references. The job system drops what is posted from then on, so what the closing runtime and the services after it post is dropped at once, and it outlives every service that holds it.
    EngineState& current = *state;
    current.frameQueue.clear();
    current.events.clear();
    current.assets->cancelAll();
    current.content.reset();
    current.platform->shutdown();
    current.jobs->stop();

    // The plugins go in reverse order, so a plugin that runs scripts closes their runtime before the plugins it builds on go, and the motion of gamepads, audio and assets outlive it, since its owners still end their requests while it closes.
    current.pluginsService.setScope(nullptr);
    current.plugins.reset();
    current.jobsService.reset();
    current.audio.reset();
    current.assets.reset();
    current.defaultFont.reset();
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

    current.platform->showTurnScreen(false);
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

    // The failures of realtime entries, such as the callbacks of the audio device, reach the log from the frame, since their threads cannot allocate.
    platform::BoundaryGuard::reportRealtime();

    // Native UI that covered or uncovered the app since the last frame changes its state before the frame decides whether it is halted, and the screen that the app asked for reaches the platform once the cover holds.
    try {
        platform.beginFrame();
    } catch (const std::exception& exception) {
        reportError(exception);
    }

    // A halted app lets no time pass, and an app in the background draws nothing, so it does no GPU work. A covered app draws one frame once the cover began, which shows it covered and stays on screen, and no more while the cover lasts, and an opaque screen of a plugin hides the app, which draws nothing under it. A window without area, such as a canvas that its page hides, shows nothing, so the app draws nothing and lays nothing out until it has an area again.
    const bool halted = platform.isHalted();
    const bool hidden = platform.isHidden();
    const bool taking = platform.isTakingFrames();
    runner.beginFrame(platform.canDraw(current.viewportMapping->hasWindowArea()));
    current.viewportMapping->remap();
    current.clock.advance(halted ? 0.0 : frameSeconds);
    const auto delta = static_cast<float>(current.clock.getDelta());

    debug::Profiler& profiler = current.profiler;
    profiler.beginFrame(frameSeconds);
    current.frames.beginFrame();
    current.lifecycleFailed = false;

    try {
        runner.runPlatformStage(delta);
    } catch (const std::exception& exception) {
        reportError(exception);
    }

    runner.runInputStage(delta, halted, hidden);

    try {
        if (current.errorScreen) {
            current.errorScreen->update();
        }

        // Decoded assets create their GPU resources within the upload budget of the frame, so a burst of loads never stalls it, and before the event loop runs, so the promises they settle resume their coroutines in this frame. An app in the background creates none.
        if (!hidden && current.assets->finalizePending()) {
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

        current.audio->update(static_cast<float>(current.clock.getUnscaledDelta()));
        platform.followBackgroundPlayback();
    } catch (const std::exception& exception) {
        reportError(exception);
    }

    if (runner.isDrawing()) {
        runner.drawFrame();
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

    current.graphics->collectGarbage();
    current.graphics->followSpareMemory(frameSeconds);
    current.input.endFrame();
    current.frames.endFrame(runner.isDrawing());
    profiler.endFrame();
}

// The mouse and the fingers reach the app as the device the app asked for, which may turn one event into several, and the scroll speed of the app scales every scroll.
void Engine::handleEvent(const platform::Event& event) {
    const EntryScope entry(*this, "event");
    platform::Event scaled = event;
    scaled.scroll *= state->input.getScrollSpeed();
    for (const platform::Event& converted : state->pointerEmulation.convert(scaled, state->input, state->viewport)) {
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

    current.input.handleEvent(event, current.viewport);

    // The error screen takes the input of the stopped app, so its actions work even when a plugin fails on the same event.
    if (current.errorScreen) {
        current.errorScreen->handleEvent(event);
    }

    runReporting([&current, &event] { current.platform->receive(event); });

    // The listeners of the input and the top scene hear the input of the player in the input stage of the next frame, and every other fact reaches them as an event of the bus.
    if (event.isInput()) {
        current.frameRunner->queueInput(event);
    }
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

void Engine::setScaling(graphics::Viewport::ScalingPolicy value) {
    state->viewportMapping->setScaling(value);
}

void Engine::setDesignSize(math::Vec2 value) {
    state->viewportMapping->setDesignSize(value);
}

bool Engine::isWindowAttached() const noexcept {
    return state->platform->isWindowAttached();
}

std::string_view Engine::getLaunchReason() const noexcept {
    return state->platform->getLaunchReason();
}

void Engine::setSafeAreaSimulation(std::optional<platform::SafeAreaSimulation> value) {
    state->platform->setSafeAreaSimulation(std::move(value));
    state->viewportMapping->remap();
}

const std::optional<platform::SafeAreaSimulation>& Engine::getSafeAreaSimulation() const noexcept {
    return state->platform->getSafeAreaSimulation();
}

std::optional<platform::Fold> Engine::getFold() const {
    return state->platform->getFold();
}

std::span<const math::Rect> Engine::getCutouts() const noexcept {
    return state->platform->getCutouts();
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

std::vector<platform::AppPlugin> Engine::getAppPlugins() const {
    return state->platform->getAppPlugins();
}

std::vector<std::string> Engine::getNativePlugins() const {
    return state->platform->getNativePlugins();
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

    if (current.errorScreen) {
        return;
    }

    const auto* scriptError = dynamic_cast<const core::AppError*>(&exception);
    showError(scriptError != nullptr ? *scriptError : core::AppError(exception.what()), !lifecycle);
}

void Engine::cancel(const core::AppError& error) {
    EngineState& current = *state;
    current.cancelled = true;
    current.recovering = false;
    current.errorScreen.reset();
    showError(error, false);
}

bool Engine::isCancelled() const noexcept {
    return state->cancelled;
}

void Engine::showError(const core::AppError& error, bool resumable) {
    EngineState& current = *state;
    current.errorScreen = std::make_unique<ErrorScreen>(*this, error, resumable);

    Log::error("{}", current.errorScreen->getReport());
    current.errorPhase = current.starting ? std::string_view("startup") : kPhaseNames[static_cast<std::size_t>(current.phase)];

    // An error ends the start of the app, so the errors after a recovery name the phase they happen in.
    current.starting = false;

    current.platform->reportError(getErrorRecord());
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

    current.errorScreen.reset();
    current.recovering = false;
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

    const std::string_view server = launch.developmentServer;
    if (!server.empty() && !server.starts_with("ws://") && !server.starts_with("wss://")) {
        throw std::invalid_argument("The development server \"" + launch.developmentServer + "\" is not an address that starts with \"ws://\" or \"wss://\".");
    }

    state->launchRequest = std::move(launch);
}

const std::optional<Engine::Launch>& Engine::getLaunchRequest() const noexcept {
    return state->launchRequest;
}

bool Engine::isLaunched() const noexcept {
    return state->host.isLaunched();
}

bool Engine::hasNativeAccess() const noexcept {
    return state->host.hasNativeAccess();
}

platform::DevelopmentSession* Engine::getDevelopmentSession() const noexcept {
    return state->host.getDevelopmentSession();
}

std::span<const std::string> Engine::getLaunchArguments() const noexcept {
    return state->host.getLaunchArguments();
}

void Engine::quit(std::uint8_t status) {
    state->running = false;
    state->exitStatus = status;
    state->host.requestQuit();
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
    return state->host;
}

std::string_view Engine::getPlatformName() const noexcept {
    return platform::RuntimeServices::find<platform::SystemClient>(state->host.getKernel()).getName();
}

io::Package& Engine::getPackage() noexcept {
    return *state->package;
}

storage::UserStorage& Engine::getStorage() noexcept {
    return *state->storage;
}

void Engine::captureScreen(graphics::Device::ReadCallback done) {
    state->composer->readScreen(std::move(done));
}

JobSystem& Engine::getJobs() noexcept {
    return *state->jobs;
}

TimerScheduler& Engine::getTimers() noexcept {
    return getService<TimerScheduler>();
}

input::GestureRecognizer& Engine::getGestures() noexcept {
    return state->gestures;
}

debug::Profiler& Engine::getProfiler() noexcept {
    return state->profiler;
}

TweenManager& Engine::getTweens() noexcept {
    return getService<TweenManager>();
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

audio::Mixer& Engine::getAudio() noexcept {
    return *state->audio;
}

graphics::Viewport& Engine::getViewport() noexcept {
    return state->viewport;
}

input::Input& Engine::getInput() noexcept {
    return state->input;
}

input::ActionMap& Engine::getActions() noexcept {
    return *state->actions.getDefault();
}

input::ActionMaps& Engine::getActionMaps() noexcept {
    return state->actions;
}

input::VirtualInput& Engine::getVirtualInput() noexcept {
    return state->virtualInput;
}

input::PointerEmulation& Engine::getPointerEmulation() noexcept {
    return state->pointerEmulation;
}

input::AppTextField& Engine::getAppTextField() noexcept {
    return state->appTextField;
}

SceneManager& Engine::getScenes() noexcept {
    return getService<SceneManager>();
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

input::GamepadMotion& Engine::getGamepadMotion() noexcept {
    return state->platform->getGamepadMotion();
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

HaylenObject Engine::findObject(HaylenName service) const noexcept {
    return state->services.find(service).value_or(HaylenObject{});
}

void Engine::throwMissingService(std::string_view service) {
    throw std::logic_error(std::format("No plugin of the engine provides the service \"{}\". Add the plugin that provides it to the plugin set of the app.", service));
}

const std::shared_ptr<text::Font>& Engine::getDefaultFont() noexcept {
    return state->defaultFont;
}

const Engine::EventLoopPoll& Engine::getEventLoopPoll() const noexcept {
    return state->frameRunner->getEventLoopPoll();
}

// The events of the engine and of the services it owns register before any service or plugin publishes one.
void Engine::registerEvents(TypeRegistry& types) {
    types.add<AppStarted>();
    types.add<AppActive>();
    types.add<AppInactive>();
    types.add<AppBackground>();
    types.add<AppLowMemory>();
    types.add<AppQuitRequested>();
    types.add<AppStopping>();
    types.add<AppErrorRaised>();
    types.add<AppRecovered>();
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
    types.add<WindowMoved>();
    types.add<KeyboardShown>();
    types.add<KeyboardHidden>();
    types.add<GamepadConnected>();
    types.add<GamepadDisconnected>();
    types.add<NetworkOnline>();
    types.add<NetworkOffline>();
    types.add<InterruptionBegan>();
    types.add<InterruptionEnded>();
    types.add<AudioServicesReset>();
    types.add<BackRequested>();
    types.add<PackageChanged>();
    platform::Displays::registerEvents(types);
    platform::Outputs::registerEvents(types);
    platform::System::registerEvents(types);
    platform::Accessibility::registerEvents(types);
    assets::Manager::registerEvents(types);
    content::ContentManager::registerEvents(types);
}

} // namespace haylen::core
