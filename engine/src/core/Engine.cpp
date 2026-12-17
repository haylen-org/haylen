#include "haylen/core/Engine.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <exception>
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
#include "core/kernel/LifetimesService.hpp"
#include "core/kernel/PluginScope.hpp"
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
#include "haylen/core/StartHoldsClient.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/debug/ProfileScope.hpp"
#include "haylen/graphics/ScreenCanvas.hpp"
#include "haylen/platform/Displays.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/native/NativeApi.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/LinkRelay.hpp"
#include "platform/ScreenRelay.hpp"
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
    static constexpr std::array<std::string_view, 9> kServices{kService, PluginsClient::kName, TypesClient::kName, EventsClient::kName, JobsClient::kName, FramesClient::kName, ProfilerClient::kName, StartHoldsClient::kName, platform::DisplaysClient::kName};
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
    host.setBackgroundAudio(current.backgroundAudio);

    if (current.config.audioOutput.limiter) {
        current.audio->addBusEffect("master", std::make_shared<audio::Limiter>(audio::Limiter::Settings{}));
    }

    // An app without an identifier, such as the screen of an app that did not load, keeps no files, so it never reaches the storage of another app.
    if (current.config.identifier.empty()) {
        current.storage = std::make_unique<storage::UserStorage>(std::filesystem::path{}, std::function<void()>{}, std::string(kNoIdentityRefusal));
    } else {
        // clang-format off
        current.storage = std::make_unique<storage::UserStorage>(host.getUserDataDirectory(current.config.identifier), [&host] { host.persistUserData(); }, host.getUserDataRefusal());
        // clang-format on
    }

    // Handlers that native libraries register through the C interface answer before the handlers of the platform.
    // clang-format off
    current.platform = std::make_unique<platform::Bridge>(
        [&host](std::uint64_t id, std::string_view method, std::string_view params, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) {
            if (!platform::NativeApi::dispatch(id, method, params, buffers)) {
                host.dispatchPlatformCall(id, method, params, buffers, views);
            }
        },
        [&host](std::uint64_t id, std::string_view method) {
            if (!platform::NativeApi::cancel(id, method)) {
                host.cancelPlatformCall(id);
            }
        });
    // clang-format on

    current.system = std::make_unique<platform::System>(host, current.events, current.graphics->getAdapterName());
    current.gamepadMotion = std::make_unique<input::GamepadMotion>(host);
    current.displays = std::make_unique<platform::Displays>(host, current.events);
    current.outputs = std::make_unique<platform::Outputs>(host, *current.displays, *current.graphics, current.events);
    current.accessibility = std::make_unique<platform::Accessibility>(host, current.events);
    current.screens = std::make_unique<platform::Screens>(host, *current.platform, [this] { return getAppState(); });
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

    current.scenes = std::make_unique<SceneManager>(*this);

    const std::span<const std::uint8_t> font = EmbeddedFiles::getDefaultFont();
    current.defaultFont = std::make_shared<text::TrueTypeFont>(*current.graphics, std::vector<std::uint8_t>(font.begin(), font.end()));

    current.safeAreaSimulation = current.config.debug.safeArea;
    current.foldSimulation = current.config.debug.fold;
    current.pointerEmulation.setMouseAsTouch(current.config.input.mouseAsTouch);
    current.pointerEmulation.setTouchAsMouse(current.config.input.touchAsMouse);
    current.input.setScrollSpeed(current.config.input.scrollSpeed);

    current.reservedInsets = host.getReservedInsets();
    current.viewport.update(host.getFramebufferSize(), getOrientedDesignSize(host.getFramebufferSize()), current.config.scaling, getSafeAreaInsets(), host.getDpiScale());
    current.fullscreen = host.isFullscreen();
    current.windowPosition = host.getFrame().getPosition();
    current.orientation = host.getOrientation();
    current.safeRect = current.viewport.getSafeRect();
    current.fold = getFold();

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

    // Everything that holds values of the scripts of the app lets go before the plugin that runs them closes their runtime, including scenes that stop hooks requested and work still queued on the pools, and the worker pools stop before the plugins, assets and GPU resources that their work still references. The job system drops what is posted from then on, so what the closing runtime and the services after it post is dropped at once, and it outlives every service that holds it.
    EngineState& current = *state;
    current.timers.clear();
    current.tweens.clear();
    current.frameQueue.clear();
    current.events.clear();
    current.assets->cancelAll();
    current.content.reset();
    current.scenes.reset();
    current.screens.reset();
    current.platform.reset();
    current.accessibility.reset();
    current.system->stopRumbles();
    current.system.reset();
    current.gamepadMotion->clear();
    current.outputs.reset();
    current.displays.reset();
    current.jobs->stop();

    // The plugins go in reverse order, so a plugin that runs scripts closes their runtime before the plugins it builds on go, and the motion of gamepads, audio and assets outlive it, since its owners still end their requests while it closes.
    current.pluginsService.setScope(nullptr);
    current.plugins.reset();
    current.jobsService.reset();
    current.gamepadMotion.reset();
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

    applyWindowOptions();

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

// Every start applies the window options of haylen.json again, so an app that restarts from its package gets the window it asks for, with the mouse, the cursor and the keyboard as a new window has them. The position only applies when the window opens, so a restart leaves the window where the player moved it.
void Engine::applyWindowOptions() {
    EngineState& current = *state;
    const AppConfig::Window& window = current.config.window;
    platform::Host& host = current.host;
    host.setTransparent(window.transparent && host.canBeTransparent());
    host.setResizable(window.resizable);
    host.setDecorated(window.decorated);
    host.setAlwaysOnTop(window.alwaysOnTop);
    host.setShowInTaskbar(window.showInTaskbar);
    host.setFocusable(window.focusable);
    host.setStatusBar(window.statusBar);
    host.setSystemGestures(window.systemGestures);
    host.setExternalDisplays(window.externalDisplays);

    // clang-format off
    host.setKeepScreenOn(window.keepScreenOn, [](const platform::SystemAnswer& answer) {
        if (answer.state != platform::SystemAnswer::State::Granted) {
            Log::warning("The screen follows the settings of the system instead of the \"window.keepScreenOn\" of \"haylen.json\". {}", answer.message);
        }
    });
    // clang-format on

    host.setFrameRate(window.frameRate);
    host.setMaxPixelDensity(window.maxPixelDensity);
    current.statusBarColor = window.statusBarColor;
    host.setMousePassthrough(window.mousePassthrough ? platform::Window::Passthrough::Whole : platform::Window::Passthrough::Off, {});

    // Every platform grants the mode `Normal`, so the mouse goes free without an answer.
    host.setMouseMode(platform::Window::MouseMode::Normal, {});
    host.setCursor(platform::Window::Cursor::Default);
    host.setKeyboardVisible(false);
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
    attempt([&current] { current.scenes->clear(); });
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

    showTurnScreen(false);
}

void Engine::frame(double frameSeconds) {
    const EntryScope entry(*this, "frame");
    EngineState& current = *state;
    if (!current.running) {
        return;
    }

    // The failures of realtime entries, such as the callbacks of the audio device, reach the log from the frame, since their threads cannot allocate.
    platform::BoundaryGuard::reportRealtime();

    // Native UI that covered or uncovered the app since the last frame changes its state before the frame decides whether it is halted, and the screen that the app asked for reaches the platform once the cover holds.
    try {
        applyCover();
        current.screens->present();
    } catch (const std::exception& exception) {
        reportError(exception);
    }

    // A halted app lets no time pass, and an app in the background draws nothing, so it does no GPU work. A covered app draws one frame once the cover began, which shows it covered and stays on screen, and no more while the cover lasts, and an opaque screen of a plugin hides the app, which draws nothing under it. A window without area, such as a canvas that its page hides, shows nothing, so the app draws nothing and lays nothing out until it has an area again.
    const bool halted = isHalted();
    const bool hidden = current.appState == AppState::Background;
    const bool taking = current.host.isTakingFrames();
    current.drawing = !hidden && taking && !current.hiddenByScreen && !(current.covered && current.coveredFrameDrawn) && hasWindowArea();
    remapViewport();
    current.clock.advance(halted ? 0.0 : frameSeconds);
    const auto delta = static_cast<float>(current.clock.getDelta());

    debug::Profiler& profiler = current.profiler;
    profiler.beginFrame(frameSeconds);
    current.frames.beginFrame();
    current.lifecycleFailed = false;

    try {
        runPlatformStage(delta);
    } catch (const std::exception& exception) {
        reportError(exception);
    }

    runInputStage(delta, halted, hidden);

    try {
        if (current.errorScreen) {
            current.errorScreen->update();
        }

        // Decoded assets create their GPU resources within the upload budget of the frame, so a burst of loads never stalls it, and before the event loop runs, so the promises they settle resume their coroutines in this frame. An app in the background creates none.
        if (!hidden && current.assets->finalizePending()) {
            requestRedraw();
        }

        runEventLoop(frameSeconds);

        // A frame that an app that redraws on change skips draws nothing and updates nothing, so the picture of the frame before stays on the screen, and it only lets the time of the timers pass and keeps its time out of the fixed steps, so the frame after it neither jumps nor catches up. A change that a frame updated while the window system took no frame draws once it takes frames again.
        if (taking && std::exchange(current.drawMissed, false)) {
            requestRedraw();
        }

        const bool updating = takeRedraw(halted);
        current.drawMissed = current.drawMissed || (updating && !taking);
        current.drawing = current.drawing && updating;

        if (!hidden) {
            current.plugins->runStage(PluginScope::Stage::PreUpdate, makeStageContext(delta, 0.0F, nullptr));
        }

        if (!current.errorScreen && !halted && updating) {
            updateApp(delta);
        } else if (!current.errorScreen && !halted) {
            current.clock.skipFixedSteps();
            current.timers.advance(current.clock);
        }

        current.audio->update(static_cast<float>(current.clock.getUnscaledDelta()));
        followBackgroundPlayback();
    } catch (const std::exception& exception) {
        reportError(exception);
    }

    if (current.drawing) {
        render();
        current.coveredFrameDrawn = current.covered;
        current.frameComplete = checkFrameComplete();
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
    current.frames.endFrame(current.drawing);
    profiler.endFrame();
}

// An app that waited for its holds starts first, as a lifecycle step, so it hears the news of its first frame. Window changes, the events of the plugins of the process and the replies of the platform arrive before the app updates, and their callbacks may fail like any app code. The replies of the platform settle their promises before the event loop runs, so a coroutine that awaits a native call resumes in the frame its reply reaches, and whatever arrived asks an app that redraws on change for this frame.
void Engine::runPlatformStage(float delta) {
    EngineState& current = *state;
    if (current.recovering) {
        leaveErrorScreen();
    }

    if (current.applicationPending && !current.errorScreen && !current.startHolds.isHeld()) {
        const PhaseScope scope(*this, Phase::Lifecycle);
        startApplication();
    }

    publishWindowChanges();
    if (current.kernel.deliver(current.events)) {
        requestRedraw();
    }

    platform::Displays::takeNews(current.displayNews);
    for (const platform::Event& news : current.displayNews) {
        handleEvent(news);
    }

    current.displayNews.clear();

    const debug::ProfileScope scope(current.profiler, "platform");
    const bool replied = current.platform->pump();
    const bool answered = current.system->pump();
    publishLinks();
    const bool accessed = current.accessibility->pump();
    current.tweens.setReducedMotion(current.accessibility->getSettings().reducedMotion);
    const bool ended = current.screens->pump();
    if (replied || answered || accessed || ended) {
        requestRedraw();
    }

    // A screen that ended in the pump uncovers the app before the code that awaited its answer resumes.
    applyCover();
    current.plugins->runStage(PluginScope::Stage::Platform, makeStageContext(delta, 0.0F, nullptr));
}

// The input of the player reaches the listeners of the input and then the top scene in the order it arrived, and every input reaches them also when a listener of an earlier one failed. The gamepads, the action map and the gestures update after it, and the gamepads that connected or disconnected are announced, the ones of the start in the first frame.
void Engine::runInputStage(float delta, bool halted, bool hidden) {
    EngineState& current = *state;
    const debug::ProfileScope scope(current.profiler, "input");
    std::swap(current.queuedInput, current.deliveredInput);
    for (const platform::Event& event : current.deliveredInput) {
        try {
            current.input.dispatch(event);
            if (!current.errorScreen) {
                current.scenes->event(event);
            }
        } catch (const std::exception& exception) {
            reportError(exception);
        }
    }

    current.deliveredInput.clear();

    try {
        current.gamepadMotion->update(!hidden);
        current.host.pollGamepads(current.gamepads);
        current.input.updateGamepads(current.gamepads);
        if (!std::exchange(current.gamepadsPolled, true)) {
            current.input.hideHeldButtons();
        }

        current.actions.update(current.input, current.virtualInput, halted || current.scenes->isInputBlocked());
        current.input.updateTouchDurations(static_cast<float>(current.clock.getUnscaledDelta()));
        current.gestures.update(current.input, static_cast<float>(current.clock.getUnscaledDelta()));
        publishGamepadChanges();
        current.plugins->runStage(PluginScope::Stage::Input, makeStageContext(delta, 0.0F, nullptr));
    } catch (const std::exception& exception) {
        reportError(exception);
    }
}

void Engine::runEventLoop(double frameSeconds) {
    EngineState& current = *state;
    const debug::ProfileScope scope(current.profiler, "scripts");
    const std::chrono::nanoseconds budget = getPollBudget(frameSeconds);
    const JobSystem::Poll polled = current.jobs->poll(budget);
    current.loopPoll = {.budget = budget, .ran = polled.ran, .pending = polled.pending, .idleMilliseconds = polled.idleMilliseconds};
}

// An app that redraws always needs every frame. The frame that a change or a request of a plugin needs starts the settle of the frames after it, and a frame without a change still draws while the settle lasts. The requests of the plugins are taken in every frame, so none of them outlasts the frame after it.
bool Engine::takeRedraw(bool halted) {
    EngineState& current = *state;
    const bool requested = current.frames.takeRequests();
    if (current.redraw == platform::Window::Redraw::Always) {
        return true;
    }

    const bool needed = requested || isRedrawNeeded(halted);
    current.redrawRequested = false;
    current.heardEvents = current.events.getHeardCount();
    if (needed) {
        current.settleFrames = kSettleFrames;
        return true;
    }

    if (current.settleFrames > 0) {
        --current.settleFrames;
        return true;
    }

    return false;
}

// The checks run from the cheapest.
bool Engine::isRedrawNeeded(bool halted) const {
    const EngineState& current = *state;
    if (current.redrawRequested || current.loopPoll.ran || current.events.getHeardCount() != current.heardEvents) {
        return true;
    }

    if (!current.frameComplete || current.errorScreen || current.applicationPending || current.input.isActive() || current.scenes->isTransitioning()) {
        return true;
    }

    if (current.composer->isReadingScreen() || current.graphics->isCapturing() || current.graphics->getPendingReadCount() > 0) {
        return true;
    }

    if (!halted && (current.timers.isDue(current.clock) || current.tweens.isAnimating(current.clock))) {
        return true;
    }

    return false;
}

// The fixed steps the clock owes run first, then the frame update of the timers, the tweens, the plugins and the scenes, and last the late update of the plugins.
void Engine::updateApp(float delta) {
    EngineState& current = *state;
    debug::Profiler& profiler = current.profiler;
    const auto step = static_cast<float>(current.clock.getFixedStep());
    while (current.clock.consumeFixedStep()) {
        const debug::ProfileScope scope(profiler, "fixedUpdate");
        current.actions.beginStep(step);
        current.scenes->fixedUpdate(current.clock);
        current.tweens.fixedUpdate(current.clock);

        current.plugins->runStage(PluginScope::Stage::FixedUpdate, makeStageContext(delta, step, nullptr));
    }

    const debug::ProfileScope scope(profiler, "update");
    current.timers.update(current.clock);
    current.tweens.update(current.clock);

    current.plugins->runStage(PluginScope::Stage::Update, makeStageContext(delta, 0.0F, nullptr));
    current.scenes->update(current.clock);
    current.plugins->runStage(PluginScope::Stage::LateUpdate, makeStageContext(delta, 0.0F, nullptr));
}

HaylenStageContext Engine::makeStageContext(float delta, float step, const SceneView* view) const noexcept {
    return {.header = {}, .stage = 0, .frame = state->clock.getFrameIndex(), .delta = delta, .step = step, .view = view};
}

void Engine::publishWindowChanges() {
    EngineState& current = *state;
    const bool fullscreen = current.host.isFullscreen();
    if (fullscreen != current.fullscreen) {
        current.fullscreen = fullscreen;
        current.events.emit(WindowFullscreenChanged{.fullscreen = fullscreen});
    }

    const platform::Orientation orientation = current.host.getOrientation();
    if (orientation != current.orientation) {
        current.orientation = orientation;
        current.events.emit(WindowOrientationChanged{.orientation = orientation});
    }

    const math::Rect safe = current.viewport.getSafeRect();
    if (safe != current.safeRect) {
        current.safeRect = safe;
        current.events.emit(WindowSafeAreaChanged{.x = safe.x, .y = safe.y, .width = safe.width, .height = safe.height});
    }

    if (std::optional<platform::Fold> fold = getFold(); fold != current.fold) {
        current.fold = fold;
        current.events.emit(WindowFoldChanged{.fold = fold});
    }

    if (current.safeAreaSimulation) {
        current.safeAreaSimulation->getCutouts(current.host.getFramebufferSize(), current.readCutouts);
    } else {
        current.host.getCutouts(current.readCutouts);
    }

    if (current.readCutouts != current.cutouts) {
        std::swap(current.readCutouts, current.cutouts);
        current.events.emit(WindowCutoutsChanged{.cutouts = current.cutouts});
    }
}

// Gamepads count from one in the event, as haylen.input counts them.
void Engine::publishGamepadChanges() {
    EngineState& current = *state;
    for (std::size_t index = 0; index < current.gamepads.size(); ++index) {
        const auto& gamepad = current.gamepads[index];
        std::optional<std::string>& known = current.gamepadNames[index];
        if (gamepad.connected == known.has_value()) {
            continue;
        }

        const int number = static_cast<int>(index) + 1;
        if (gamepad.connected) {
            known = gamepad.name;
            current.events.emit(GamepadConnected{.gamepad = number, .name = gamepad.name});
            continue;
        }

        const std::string name = std::move(*known);
        known.reset();
        current.events.emit(GamepadDisconnected{.gamepad = number, .name = name});
    }
}

void Engine::render() {
    EngineState& current = *state;
    debug::Profiler& profiler = current.profiler;
    graphics::FrameComposer& composer = *current.composer;

    // Rendering records the entries of every renderer and the composer submits the whole frame at the end. A frame the app asked to read back renders into an image of the pixel size of the viewport, which then covers the screen.
    current.frames.beginDrawing();
    composer.beginFrame(current.viewport, current.config.clearColor);

    try {
        const debug::ProfileScope scope(profiler, "render");

        if (!current.errorScreen) {
            renderScenes();
        }
    } catch (const std::exception& exception) {
        reportError(exception);
    }

    if (current.errorScreen) {
        current.errorScreen->render();
    }

    if (current.statusBarColor) {
        paintStatusBar(*current.statusBarColor);
    }

    try {
        current.plugins->runStage(PluginScope::Stage::Overlay, makeStageContext(0.0F, 0.0F, nullptr));
    } catch (const std::exception& exception) {
        reportError(exception);
    }

    for (const std::shared_ptr<platform::Output>& output : current.outputs->getAll()) {
        if (output->getSurface() != 0) {
            composer.present(output->getTarget(), output->getSurface(), output->getSurfaceSize(), output->getClearColor());
        }
    }

    try {
        const debug::ProfileScope scope(profiler, "submit");
        composer.setWindowShown(current.windowAttached && !current.windowSuspended);
        composer.endFrame(current.host.isFrameTransparent());
    } catch (const std::exception& exception) {
        reportError(exception);
    }

    try {
        composer.processReads();
    } catch (const std::exception& exception) {
        reportError(exception);
    }

    try {
        current.graphics->processPreparations();
    } catch (const std::exception& exception) {
        reportError(exception);
    }

    try {
        current.plugins->runStage(PluginScope::Stage::EndFrame, makeStageContext(0.0F, 0.0F, nullptr));
    } catch (const std::exception& exception) {
        reportError(exception);
    }
}

// The status bar lies over the top of the screen, so its background covers the part of the visible area under it.
void Engine::paintStatusBar(math::Color color) {
    EngineState& current = *state;
    const graphics::Viewport& viewport = current.viewport;
    const float covered = current.host.getStatusBarHeight() - viewport.getPixelRect().y;
    if (covered <= 0.0F) {
        return;
    }

    const math::Rect visible = viewport.getVisibleRect();
    graphics::ScreenCanvas& canvas = getScreenCanvas();
    canvas.begin({});
    canvas.drawRect({visible.x, visible.y, visible.width, covered / viewport.getPixelsPerUnit().y}, color);
}

// Each view renders its scenes, with the drawing of the plugins in the current view and the interface of the plugins in every view. During a transition the views before the last one go into their own images, and the last one draws the effect on the screen before its own scenes.
void Engine::renderScenes() {
    EngineState& current = *state;
    graphics::FrameComposer& composer = *current.composer;
    SceneManager& scenes = *current.scenes;
    scenes.prepareViews();
    current.plugins->runStage(PluginScope::Stage::PrepareRender, makeStageContext(0.0F, 0.0F, nullptr));

    for (const SceneView& view : scenes.getViews()) {
        if (view.target.isValid()) {
            composer.beginCapture(view.target, current.config.clearColor);
        }

        if (view.effect) {
            scenes.renderTransition(view);
        }

        scenes.render(view);

        if (view.current) {
            current.plugins->runStage(PluginScope::Stage::Render, makeStageContext(0.0F, 0.0F, &view));
        }

        scenes.renderUi(view);
        current.plugins->runStage(PluginScope::Stage::Ui, makeStageContext(0.0F, 0.0F, &view));

        if (view.target.isValid()) {
            composer.endCapture();
        }
    }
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

// Every event of the platform may change what the app shows, so it asks an app that redraws on change for the next frame.
void Engine::dispatchEvent(const platform::Event& event) {
    EngineState& current = *state;
    requestRedraw();

    // The reports and the pointers of outputs on other displays belong to the outputs, apart from the input of the window.
    if (event.output != 0) {
        try {
            if (event.type == platform::Event::Type::OutputChanged) {
                current.outputs->refresh(event.output);
            } else {
                current.outputs->receiveInput(event);
            }
        } catch (const std::exception& exception) {
            reportError(exception);
        }

        return;
    }

    current.input.handleEvent(event, current.viewport);

    // The error screen takes the input of the stopped app, so its actions work even when a plugin fails on the same event.
    if (current.errorScreen) {
        current.errorScreen->handleEvent(event);
    }

    try {
        switch (event.type) {
        case platform::Event::Type::Resized: {
            // The frame on screen no longer fits the window, so a covered app draws it once more. A window without area keeps the size that the app knows, which hears the next size with an area.
            current.coveredFrameDrawn = false;
            if (hasWindowArea()) {
                const math::Vec2 size = current.host.getFramebufferSize();
                current.events.emit(WindowResized{.width = size.x, .height = size.y});
            }

            current.displays->refreshWindowDisplay();
            break;
        }
        case platform::Event::Type::FocusLost:
            // The releases of what is held go to the window that takes the focus, so nothing stays pressed, also in an app that something else made inactive before.
            current.focused = false;
            releaseHeldInput();
            current.events.emit(WindowFocusLost{});
            refreshForegroundState();
            break;
        case platform::Event::Type::FocusGained:
            current.focused = true;
            current.events.emit(WindowFocusGained{});
            refreshForegroundState();
            break;
        case platform::Event::Type::Suspended:
            current.windowSuspended = true;
            setAppState(getWindowState());
            break;
        case platform::Event::Type::Resumed:
            current.windowSuspended = false;
            setAppState(getWindowState());
            break;
        case platform::Event::Type::WindowAttached:
        case platform::Event::Type::WindowDetached:
            applyWindowAttachment(event.type == platform::Event::Type::WindowAttached);
            break;
        case platform::Event::Type::InterruptionBegan:
            // An interruption of the system, such as a phone call or another app taking the audio focus, makes a foreground app inactive until it ends.
            current.interrupted = true;
            refreshForegroundState();
            current.events.emit(InterruptionBegan{});
            break;
        case platform::Event::Type::InterruptionEnded:
            current.interrupted = false;
            refreshForegroundState();
            current.events.emit(InterruptionEnded{});
            break;
        case platform::Event::Type::AudioServicesReset:
            current.events.emit(AudioServicesReset{});
            break;
        case platform::Event::Type::KeyboardChanged:
            publishKeyboard(event.keyboardFrame);
            break;
        case platform::Event::Type::TextEdited:
            current.appTextField.receive(event.textEdit);
            break;
        case platform::Event::Type::WindowMoved: {
            // Platforms report every step of a move, and the app hears each new position once.
            const math::Vec2 position = current.host.getFrame().getPosition();
            if (position != current.windowPosition) {
                current.windowPosition = position;
                current.events.emit(WindowMoved{.x = position.x, .y = position.y});
            }

            current.displays->refreshWindowDisplay();
            break;
        }
        case platform::Event::Type::DisplaysChanged:
            current.displays->refresh();
            current.outputs->followDisplays();
            if (current.windowSuspended || !current.windowAttached) {
                setAppState(getSuspendedState());
            }

            break;
        case platform::Event::Type::NetworkChanged: {
            // The first report publishes the state the app starts in, and later reports publish only changes.
            const NetworkState reported = event.online ? NetworkState::Online : NetworkState::Offline;
            if (reported != current.network) {
                current.network = reported;
                if (event.online) {
                    current.events.emit(NetworkOnline{});
                } else {
                    current.events.emit(NetworkOffline{});
                }
            }

            break;
        }
        case platform::Event::Type::QuitRequested:
            current.events.emit(AppQuitRequested{});
            break;
        case platform::Event::Type::LowMemory:
            // The GPU device gives back what it holds for later once the assets and the listeners of the app released what they could.
            current.assets->releaseUnused();
            current.events.emit(AppLowMemory{.level = event.memoryLevel});
            current.graphics->trim();
            break;
        default:
            break;
        }
    } catch (const std::exception& exception) {
        reportError(exception);
    }

    // The listeners of the input and the top scene hear the input of the player in the input stage of the next frame, and every other fact reaches them as an event of the bus.
    if (event.isInput()) {
        current.queuedInput.push_back(event);
    }
}

// The keyboard frame reaches the app in design units, like the safe area. Every empty frame is the same hidden keyboard, wherever the platform places it.
void Engine::publishKeyboard(const math::Rect& value) {
    EngineState& current = *state;
    const math::Rect frame = value.isEmpty() ? math::Rect{} : value;
    if (frame == current.keyboardFrame) {
        return;
    }

    current.keyboardFrame = frame;
    if (frame.isEmpty()) {
        current.events.emit(KeyboardHidden{});
        return;
    }

    const math::Rect area = math::Rect::fromMinMax(current.viewport.toDesign(frame.getMin()), current.viewport.toDesign(frame.getMax()));
    current.events.emit(KeyboardShown{.x = area.x, .y = area.y, .width = area.width, .height = area.height});
}

void Engine::setAppState(AppState value) {
    EngineState& current = *state;
    if (current.appState == value) {
        return;
    }

    const AppState previous = current.appState;
    const bool wasHalted = isHalted();
    current.appState = value;

    // Leaving the foreground releases held input, including on-screen controls, and suspends audio unless the app plays in the background, and coming back skips the time the app was away. The platform may have dropped the surface of an app in the background, so a covered app draws its frame again when it comes back.
    if (value != AppState::Active) {
        releaseHeldInput();
    }

    if (value == AppState::Background && !current.backgroundAudio) {
        current.audio->suspend();
    }

    if (previous == AppState::Background) {
        current.backgroundSilent = false;
        current.audio->resume();
        current.clock.skipNextDelta();
        current.coveredFrameDrawn = false;
    }

    if (wasHalted && !isHalted()) {
        current.clock.skipNextDelta();
    }

    applyStateMute();

    switch (value) {
    case AppState::Active:
        current.events.emit(AppActive{});
        break;
    case AppState::Inactive:
        current.events.emit(AppInactive{});
        break;
    case AppState::Background:
        // The platform may end an app in the background without warning, so what the app just saved becomes durable now, also when a listener of the event failed. A storage that the platform keeps from the app holds nothing to save.
        try {
            current.events.emit(AppBackground{});
        } catch (...) {
            flushUserData();
            throw;
        }

        flushUserData();
        break;
    }
}

void Engine::releaseHeldInput() {
    EngineState& current = *state;
    current.input.releaseAll();
    current.pointerEmulation.releaseAll();
    current.gestures.cancel();
    current.virtualInput.clear();
    current.system->stopRumbles();
}

void Engine::refreshForegroundState() {
    if (state->appState == AppState::Background) {
        return;
    }

    setAppState(getForegroundState());
}

// An engine that started without a window hears that it has none again when the player replays the state of the platform, which tells the app nothing but sets its state.
void Engine::applyWindowAttachment(bool attached) {
    EngineState& current = *state;
    if (current.windowAttached != attached) {
        current.windowAttached = attached;
        remapViewport();
        requestRedraw();
        if (attached) {
            current.events.emit(WindowAttached{});
        } else {
            current.events.emit(WindowDetached{});
        }
    }

    setAppState(getWindowState());
}

// An app without a window, or whose window is in the background, is in the background as `getSuspendedState` tells, and in the foreground otherwise.
Engine::AppState Engine::getWindowState() const noexcept {
    const EngineState& current = *state;
    return current.windowAttached && !current.windowSuspended ? getForegroundState() : getSuspendedState();
}

// A window in the background leaves the app in the background, unless a display that a plugin provides shows the app, such as a car display while the phone is locked, which keeps the app in the foreground without the input of its window.
Engine::AppState Engine::getSuspendedState() const noexcept {
    return platform::Displays::hasForegroundProvided() ? AppState::Inactive : AppState::Background;
}

// An app in the foreground is active only while its window has the focus, no interruption of the system holds it and no native UI of a plugin covers it, also when it comes back from the background.
Engine::AppState Engine::getForegroundState() const noexcept {
    const EngineState& current = *state;
    return current.focused && !current.interrupted && !current.covered ? AppState::Active : AppState::Inactive;
}

// Covered content must never play under native UI, so a cover halts and mutes the app whatever the lifecycle options say. The covers of the platform, of native libraries and the screen of a plugin all count. The app state changes last, because its listeners may fail.
void Engine::applyCover() {
    EngineState& current = *state;
    const std::optional<platform::ScreenRelay::Screen> screen = platform::ScreenRelay::getShowing();
    current.hiddenByScreen = screen && screen->opaque;
    const bool covered = current.host.isAppCovered() || platform::NativeApi::isAppCovered() || screen.has_value();
    if (covered == current.covered) {
        return;
    }

    const bool wasHalted = isHalted();
    current.covered = covered;
    if (wasHalted && !isHalted()) {
        current.clock.skipNextDelta();
    }

    applyStateMute();
    refreshForegroundState();
}

// The links that opened the app wait until it started, so the listeners of its main script hear the link that launched it. The schemes of the links are those of the app that the process installed, so a link ends a launched app, and the app that launched it hears the link once it starts again.
void Engine::publishLinks() {
    EngineState& current = *state;
    if (current.applicationPending) {
        return;
    }

    if (isLaunched()) {
        if (platform::LinkRelay::hasLinks()) {
            quit();
        }

        return;
    }

    for (const std::string& url : platform::LinkRelay::take()) {
        current.events.emit(LinkOpened{.url = url});
    }
}

// An app that plays in the background keeps its output there only while a voice plays, so a platform that runs such apps, as iOS does, suspends the app once its sound ended or paused, and a voice that starts again, such as from the controls of the lock screen, brings the output back.
void Engine::followBackgroundPlayback() {
    EngineState& current = *state;
    if (current.appState != AppState::Background || !current.backgroundAudio) {
        return;
    }

    const bool silent = !current.audio->isPlaying();
    if (silent == current.backgroundSilent) {
        return;
    }

    current.backgroundSilent = silent;
    if (silent) {
        current.audio->suspend();
        return;
    }

    current.audio->resume();
}

void Engine::applyStateMute() {
    EngineState& current = *state;
    const bool mute = current.covered || (current.lifecycle.muteOnFocusLoss && current.appState != AppState::Active);
    if (mute != current.audio->isOutputMuted()) {
        current.audio->setOutputMuted(mute);
    }
}

void Engine::setPaused(bool value) {
    EngineState& current = *state;
    if (current.clock.isPaused() == value) {
        return;
    }

    current.clock.setPaused(value);
    current.scenes->notifyPauseChange(value);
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
    return state->appState;
}

Engine::NetworkState Engine::getNetworkState() const noexcept {
    return state->network;
}

bool Engine::isAppCovered() const noexcept {
    return state->covered;
}

bool Engine::isHalted() const noexcept {
    const EngineState& current = *state;
    return current.covered || (current.appState == AppState::Background && current.lifecycle.pauseOnBackground) || (current.appState == AppState::Inactive && current.lifecycle.pauseOnFocusLoss);
}

const AppConfig::Lifecycle& Engine::getLifecycle() const noexcept {
    return state->lifecycle;
}

void Engine::setLifecycle(const AppConfig::Lifecycle& value) {
    EngineState& current = *state;
    const bool wasHalted = isHalted();
    current.lifecycle = value;
    if (wasHalted && !isHalted()) {
        current.clock.skipNextDelta();
    }

    applyStateMute();
}

// The output of an app in the background follows the change at once: it stops when the sound may no longer play there, and plays again in the next frame when a voice plays.
void Engine::setBackgroundAudio(bool value) {
    EngineState& current = *state;
    if (value && !current.backgroundAudioDeclared) {
        throw std::invalid_argument("The app plays in the background only when it declares that to the system, with the mode \"audio\" of \"UIBackgroundModes\" in its \"Info.plist\" on Apple platforms and a service of the type \"mediaPlayback\" in its manifest on Android, which a plugin that plays in the background brings.");
    }

    if (value == current.backgroundAudio) {
        return;
    }

    current.backgroundAudio = value;
    current.host.setBackgroundAudio(value);

    if (current.appState != AppState::Background) {
        return;
    }

    current.backgroundSilent = value;
    if (!value) {
        current.audio->suspend();
    }
}

bool Engine::isBackgroundAudio() const noexcept {
    return state->backgroundAudio;
}

void Engine::setScaling(graphics::Viewport::ScalingPolicy value) {
    state->config.scaling = value;
    remapViewport();
}

void Engine::setDesignSize(math::Vec2 value) {
    if (!(value.x > 0.0F) || !(value.y > 0.0F)) {
        throw std::invalid_argument("The design size needs a positive width and height.");
    }

    state->config.designSize = value;
    remapViewport();
}

// Input positions live in design units, so they move with the viewport whenever it maps the screen differently, such as after a resize or a rotation. A window without area keeps the last mapping, which the app lays out for, until it has an area again.
void Engine::remapViewport() {
    EngineState& current = *state;
    if (!hasWindowArea()) {
        return;
    }

    const graphics::Viewport previous = current.viewport;
    current.reservedInsets = current.host.getReservedInsets();
    const math::Vec2 framebuffer = getFramebufferSize();

    // A window of the other shape than the orientation of the app shows the whole design, which neither stretches nor leaves the window, and asks the person to turn the device while it fills the screen.
    const bool otherShape = isWindowOfOtherShape(framebuffer);
    const graphics::Viewport::ScalingPolicy configured = current.config.scaling;
    const bool fitting = configured == graphics::Viewport::ScalingPolicy::Fit || configured == graphics::Viewport::ScalingPolicy::PixelPerfect;
    const graphics::Viewport::ScalingPolicy scaling = otherShape && !fitting ? graphics::Viewport::ScalingPolicy::Fit : configured;
    current.viewport.update(framebuffer, getOrientedDesignSize(framebuffer), scaling, getSafeAreaInsets(), current.host.getDpiScale());
    showTurnScreen(otherShape && current.host.isWindowFillingScreen());

    if (current.viewport.getPixelRect() != previous.getPixelRect() || current.viewport.getVisibleRect() != previous.getVisibleRect()) {
        current.input.followViewport(previous, current.viewport);
    }

    if (current.viewport.getFramebufferSize() != previous.getFramebufferSize() || current.viewport.getDesignSize() != previous.getDesignSize() || current.viewport.getPixelRect() != previous.getPixelRect() || current.viewport.getSafeRect() != previous.getSafeRect()) {
        requestRedraw();
    }
}

void Engine::flushUserData() {
    storage::UserStorage& files = *state->storage;
    if (files.isAvailable()) {
        files.flush();
    }
}

// A window without area, such as a canvas that its page hides, has a framebuffer of no pixels, while an app without a window lays out at the size of its design.
bool Engine::hasWindowArea() const noexcept {
    const math::Vec2 framebuffer = getFramebufferSize();
    return framebuffer.x >= 1.0F && framebuffer.y >= 1.0F;
}

// An app without a window lays its GUIs out at the size of its design, one pixel for each design unit, so they keep their layout for the window that comes.
math::Vec2 Engine::getFramebufferSize() const noexcept {
    const EngineState& current = *state;
    return current.windowAttached ? current.host.getFramebufferSize() : current.config.designSize;
}

bool Engine::isWindowAttached() const noexcept {
    return state->windowAttached;
}

std::string_view Engine::getLaunchReason() const noexcept {
    return state->host.getLaunchReason();
}

// An app that turns with the device lays its design out along the screen, so a design taller than wide turns wide on a screen wider than tall, and the app keeps the size of its design units and lays out again as a native app does.
math::Vec2 Engine::getOrientedDesignSize(math::Vec2 framebuffer) const noexcept {
    const math::Vec2 design = state->config.designSize;
    if (state->config.orientation != platform::Orientation::Any) {
        return design;
    }

    const bool turned = (framebuffer.x > framebuffer.y && design.x < design.y) || (framebuffer.x < framebuffer.y && design.x > design.y);
    return turned ? math::Vec2{design.y, design.x} : design;
}

// The system of a platform such as iPadOS turns and resizes the window whatever orientations the app takes, so the window of an app of one orientation may take the shape of the other one, while a square window fits both.
bool Engine::isWindowOfOtherShape(math::Vec2 framebuffer) const {
    const platform::Orientation orientation = state->config.orientation;
    if (orientation == platform::Orientation::Any || !state->host.isWindowShapeFree()) {
        return false;
    }

    return orientation == platform::Orientation::Landscape ? framebuffer.y > framebuffer.x : framebuffer.x > framebuffer.y;
}

// The turn screen takes the background of the splash, as the launch screen and the turn screen of a web page do.
void Engine::showTurnScreen(bool value) {
    EngineState& current = *state;
    if (value == current.turnScreenShown) {
        return;
    }

    current.turnScreenShown = value;
    if (!value) {
        current.host.hideTurnScreen();
        return;
    }

    const AppConfig::Splash& splash = current.config.splash;
    current.host.showTurnScreen({.orientation = current.config.orientation, .background = splash.background, .darkBackground = splash.darkBackground});
}

void Engine::setSafeAreaSimulation(std::optional<platform::SafeAreaSimulation> value) {
    EngineState& current = *state;
    current.safeAreaSimulation = std::move(value);
    remapViewport();
}

const std::optional<platform::SafeAreaSimulation>& Engine::getSafeAreaSimulation() const noexcept {
    return state->safeAreaSimulation;
}

std::optional<platform::Fold> Engine::getFold() const {
    const EngineState& current = *state;
    if (current.foldSimulation) {
        return current.foldSimulation->getFold(current.host.getFramebufferSize(), current.host.getDpiScale());
    }

    return current.host.getFold();
}

std::span<const math::Rect> Engine::getCutouts() const noexcept {
    return state->cutouts;
}

void Engine::setFoldSimulation(std::optional<platform::FoldSimulation> value) {
    state->foldSimulation = std::move(value);
}

const std::optional<platform::FoldSimulation>& Engine::getFoldSimulation() const noexcept {
    return state->foldSimulation;
}

// The screen edges that native views reserve widen the safe area of the device, or the simulated one, edge by edge. An app without a window lays out at the size of its design, which nothing of the screen covers.
math::Insets Engine::getSafeAreaInsets() const {
    const EngineState& current = *state;
    if (!current.windowAttached) {
        return {};
    }

    const math::Insets device = current.safeAreaSimulation ? current.safeAreaSimulation->getInsets(current.host.getFramebufferSize(), current.host.getDpiScale()) : current.host.getSafeAreaInsets();
    const math::Insets& reserved = current.reservedInsets;
    return {.left = std::max(device.left, reserved.left), .top = std::max(device.top, reserved.top), .right = std::max(device.right, reserved.right), .bottom = std::max(device.bottom, reserved.bottom)};
}

const math::Insets& Engine::getReservedInsets() const noexcept {
    return state->reservedInsets;
}

std::vector<platform::AppPlugin> Engine::getAppPlugins() const {
    const EngineState& current = *state;
    const std::vector<std::string> loaded = getNativePlugins();
    std::vector<platform::AppPlugin> all = platform::AppPlugin::readAll(*current.package, current.config.plugins);
    for (platform::AppPlugin& plugin : all) {
        plugin.native = std::ranges::binary_search(loaded, plugin.id);
    }

    return all;
}

std::vector<std::string> Engine::getNativePlugins() const {
    std::vector<std::string> ids = state->host.getNativePlugins();
    const std::vector<std::string> declared = platform::NativeApi::getPlugins();
    ids.insert(ids.end(), declared.begin(), declared.end());
    std::ranges::sort(ids);
    ids.erase(std::ranges::unique(ids).begin(), ids.end());
    return ids;
}

void Engine::setStatusBarColor(std::optional<math::Color> value) noexcept {
    state->statusBarColor = value;
}

std::optional<math::Color> Engine::getStatusBarColor() const noexcept {
    return state->statusBarColor;
}

void Engine::setBackLeavesApp(bool value) noexcept {
    state->backLeavesApp = value;
}

bool Engine::canBackLeaveApp() const noexcept {
    return state->backLeavesApp;
}

// The listeners of the question are code of the app that may fail, and a failure shows the error screen, which takes the press.
bool Engine::isBackCaptured() {
    const EntryScope entry(*this, "back");
    EngineState& current = *state;
    if (!current.backLeavesApp || (current.errorScreen && current.recoverable)) {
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
    state->redraw = value;
    requestRedraw();
}

platform::Window::Redraw Engine::getRedraw() const noexcept {
    return state->redraw;
}

void Engine::requestRedraw() noexcept {
    state->redrawRequested = true;
}

bool Engine::isFrameComplete() const noexcept {
    return state->frameComplete;
}

bool Engine::isDrawing() const noexcept {
    return state->drawing;
}

// The first scene that loads without a loading view leaves the screen to the clear color until it enters.
bool Engine::checkFrameComplete() const {
    const EngineState& current = *state;
    if (current.errorScreen || current.applicationPending) {
        return true;
    }

    const SceneManager& scenes = *current.scenes;
    if (scenes.empty() && scenes.isTransitioning() && !scenes.isLoadingViewShown()) {
        return false;
    }

    return !current.frames.isIncomplete();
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

// The player reaches the buttons of the error screen with the mouse, also when the app hid, locked or confined it.
void Engine::showError(const core::AppError& error, bool resumable) {
    EngineState& current = *state;
    current.errorScreen = std::make_unique<ErrorScreen>(*this, error, resumable);
    current.host.setMouseMode(platform::Window::MouseMode::Normal, {});

    Log::error("{}", current.errorScreen->getReport());
    current.errorPhase = current.starting ? std::string_view("startup") : kPhaseNames[static_cast<std::size_t>(current.phase)];

    // An error ends the start of the app, so the errors after a recovery name the phase they happen in.
    current.starting = false;

    const Json report = getErrorRecord();
    current.host.reportError(report);
    platform::NativeApi::reportError(report);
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
    return state->host.getPlatformName();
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
    return state->timers;
}

input::GestureRecognizer& Engine::getGestures() noexcept {
    return state->gestures;
}

debug::Profiler& Engine::getProfiler() noexcept {
    return state->profiler;
}

TweenManager& Engine::getTweens() noexcept {
    return state->tweens;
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
    return *state->scenes;
}

content::ContentManager& Engine::getContent() noexcept {
    return *state->content;
}

assets::Manager& Engine::getAssets() noexcept {
    return *state->assets;
}

platform::Bridge& Engine::getPlatform() noexcept {
    return *state->platform;
}

input::GamepadMotion& Engine::getGamepadMotion() noexcept {
    return *state->gamepadMotion;
}

platform::System& Engine::getSystem() noexcept {
    return *state->system;
}

platform::Displays& Engine::getDisplays() noexcept {
    return *state->displays;
}

platform::Outputs& Engine::getOutputs() noexcept {
    return *state->outputs;
}

platform::Accessibility& Engine::getAccessibility() noexcept {
    return *state->accessibility;
}

platform::Screens& Engine::getScreens() noexcept {
    return *state->screens;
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
    return state->loopPoll;
}

std::chrono::nanoseconds Engine::getPollBudget(double frameSeconds) noexcept {
    const std::chrono::duration<double> share(frameSeconds * kPollBudgetShare);
    return std::clamp(std::chrono::duration_cast<std::chrono::nanoseconds>(share), kMinimumPollBudget, kMaximumPollBudget);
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
    SceneManager::registerEvents(types);
    platform::Displays::registerEvents(types);
    platform::Outputs::registerEvents(types);
    platform::System::registerEvents(types);
    platform::Accessibility::registerEvents(types);
    assets::Manager::registerEvents(types);
    content::ContentManager::registerEvents(types);
}

} // namespace haylen::core
