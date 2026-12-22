#include "haylen/platform/EmbeddedRuntime.hpp"

#include <cmath>
#include <exception>
#include <format>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "content/ReleasePackage.hpp"
#include "core/FailedApplication.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "gpu/EmbeddedDevice.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/MixerValues.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/AppPlugins.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/debug/TraceRecorder.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/input/VirtualGamepadsClient.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/EmbeddedHostPlugin.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "haylen/platform/native/NativeLibraries.hpp"
#include "haylen/ui/TextInputSessionsClient.hpp"
#include "io/OverlayPackage.hpp"
#include "platform/BridgeHandlersService.hpp"
#include "platform/ConsoleRelay.hpp"
#include "platform/EmbeddedChannel.hpp"
#include "platform/EmbeddedGamepads.hpp"
#include "platform/EmbeddedTextInput.hpp"
#include "platform/EmbeddedWindow.hpp"
#include "platform/LaunchStack.hpp"
#include "platform/NativeOverlays.hpp"
#include "platform/NativeRepliesService.hpp"
#include "platform/PluginManifest.hpp"
#include "platform/ProvidedDisplays.hpp"
#include "platform/ScreenOpenersService.hpp"
#include "platform/SystemStateService.hpp"

namespace haylen::platform {

// The services of the process that the engine of the embedded app takes as its own, its window and the surface it draws into, and what its frames hand the app around it.
struct EmbeddedRuntime::State {
    struct Failure {
        core::AppError error;
        std::string phase;
    };

    // Names the lines of the log after the embedded app and gives the frame thread the trace recorder of its engine while the app runs on it, so a trace of either app records the spans of the frame thread of that app alone.
    class Scope final {
      public:
        explicit Scope(State& value) : state(value), source(&value), outer(debug::TraceRecorder::getThreadRecorder()) {
            debug::TraceRecorder::setThreadRecorder(state.traceRecorder);
        }
        ~Scope() {
            state.traceRecorder = debug::TraceRecorder::getThreadRecorder();
            debug::TraceRecorder::setThreadRecorder(outer);
        }

        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

      private:
        State& state;
        core::Log::Source source;
        debug::TraceRecorder* outer;
    };

    State(core::Engine& owner, std::uint64_t number, Options value) : host(owner), id(number), options(std::move(value)), overlays(&State::getOverlayScale), bridgeHandlers(owner.getKernel().getLifetimes().getClient()), screenOpeners(owner.getKernel().getLifetimes().getClient()) {}

    // The native views of plugins never cover an embedded app, so nothing scales their reserved insets.
    [[nodiscard]] static float getOverlayScale() noexcept {
        return 1.0F;
    }

    // Whether the app has the input of the player, which an app in the background never has.
    [[nodiscard]] bool hasInput() const noexcept {
        return focused && !paused;
    }

    // The session of an app in development reaches the development server through the services of the process, and halts the frames of the app, and with them those of the app around it, only where the program lets frames halt.
    void develop(std::string server) {
        core::Kernel& kernel = host.getKernel();
        launches.setDevelopmentSession(std::make_unique<DevelopmentSession>(kernel, console, kernel.getProgram().framesHalt, std::nullopt, std::move(server)));
    }

    // An app that a development server sends files to plays its package under an overlay that takes them, while a protected release plays as it ships, since no file of it is ever replaced.
    [[nodiscard]] std::shared_ptr<io::Package> withOverlay(std::shared_ptr<io::Package> source) const {
        const DevelopmentSession* session = launches.getDevelopmentSession();
        if (session == nullptr || !session->isConnected() || std::dynamic_pointer_cast<io::OverlayPackage>(source) || std::dynamic_pointer_cast<content::ReleasePackage>(source)) {
            return source;
        }

        return std::make_shared<io::OverlayPackage>(std::move(source));
    }

    // The plugins of the contract that the program has for its apps and that the embedded app lists in `haylen.json` join its engine as they join every engine of the program, while a plugin whose engine part the program lacks runs its Lua API alone.
    [[nodiscard]] std::vector<core::AppPlugins::Entry> findAppPlugins(const io::Package& source) const {
        const std::map<std::string, core::AppConfig::Plugin> listed = core::AppConfig::readPlugins(source);
        std::vector<core::AppPlugins::Entry> found;
        for (const core::AppPlugins::Entry& entry : host.getKernel().getProgram().appPlugins) {
            if (listed.contains(std::string(entry.id))) {
                found.push_back(entry);
            }
        }

        return found;
    }

    [[nodiscard]] core::Engine::Setup getSetup() noexcept {
        return {.kernel = host.getKernel(), .window = window, .launches = launches, .nativeOverlays = overlays, .systemState = systemState, .nativeReplies = nativeReplies, .console = console, .bridgeHandlers = bridgeHandlers, .screenOpeners = screenOpeners, .nativeLibraries = nativeLibraries, .pluginStreams = pluginStreams, .providedDisplays = providedDisplays, .launchReason = core::Engine::kWindowLaunchReason, .appVariant = host.getAppVariant(), .audioDevice = false, .embedded = true, .budget = options.budget};
    }

    core::Engine& host;
    std::uint64_t id = 0;
    Options options;
    std::shared_ptr<io::Package> package;
    LaunchStack launches;
    NativeOverlays overlays;
    SystemStateService systemState;
    NativeRepliesService nativeReplies;
    ConsoleRelay console;
    BridgeHandlersService bridgeHandlers;
    ScreenOpenersService screenOpeners;
    NativeLibraries nativeLibraries;
    PluginStreams pluginStreams;
    ProvidedDisplays providedDisplays;
    std::vector<Event> events;
    EmbeddedTextInput textInput{events};
    EmbeddedWindow window{textInput};
    EmbeddedChannel channel;
    graphics::RenderTarget target;
    gpu::EmbeddedDevice* device = nullptr;
    std::unique_ptr<core::Engine> engine;
    audio::MixerClient mixer;
    HaylenHandle bus = 0;
    HaylenHandle voice = 0;
    Status status = Status::Stopped;
    bool paused = false;
    bool focused = false;
    math::Rect2D placement;
    EmbeddedGamepads gamepads;
    input::VirtualGamepadsClient virtualGamepads;
    HaylenOwner contributions = 0;
    WindowRequests reportedRequests;
    bool destroyed = false;
    std::uint8_t exitStatus = 0;
    std::vector<Event> handing;
    std::vector<LogLine> lines;
    std::vector<LogLine> reporting;
    std::vector<Failure> failures;
    std::vector<Failure> failing;
    std::vector<EmbeddedChannel::Message> received;
    std::uint64_t logListener = 0;
    debug::TraceRecorder* traceRecorder = nullptr;
};

EmbeddedRuntime::EmbeddedRuntime(core::Engine& host, std::uint64_t id, Options options) {
    if (!options.package) {
        throw std::invalid_argument("An embedded app needs a package to play.");
    }

    if (options.budget.time < kMinBudgetTime || options.budget.time > kMaxBudgetTime) {
        throw std::invalid_argument("The execution budget of an embedded app must be from 0.1 to 600 seconds.");
    }

    if (options.budget.memory < kMinBudgetMemory || options.budget.memory > kMaxBudgetMemory) {
        throw std::invalid_argument("The memory budget of an embedded app must be from 16 to 4096 megabytes.");
    }

    if (!options.developmentServer.empty()) {
        DevelopmentSession::checkServer(options.developmentServer);
    }

    state = std::make_unique<State>(host, id, std::move(options));
    State& current = *state;
    if (!current.options.developmentServer.empty()) {
        current.develop(current.options.developmentServer);
    }

    current.mixer = host.findClient<audio::MixerClient>();
    if (current.mixer.isPresent()) {
        const std::optional<HaylenHandle> bus = audio::MixerValues::findBus(current.mixer, current.options.bus);
        if (!bus) {
            throw std::invalid_argument(std::format("The mixer of the app has no bus \"{}\" for the sound of the embedded app. Name a bus that the app made, such as \"master\".", current.options.bus));
        }

        current.bus = *bus;
    }

    resize(current.options.size, current.options.density, current.options.safeArea);

    // Only the lines that the embedded app writes on the frame thread while its engine runs name it as their source.
    // clang-format off
    current.logListener = core::Log::addListener([&current](core::Log::Level level, std::string_view line) {
        if (core::Log::getSource() == &current) {
            current.lines.push_back({.level = level, .text = std::string(line)});
        }
    });
    // clang-format on
}

// No listener hears an app that ends with its runtime.
EmbeddedRuntime::~EmbeddedRuntime() {
    close();
    core::Log::removeListener(state->logListener);
}

// An app that launched others starts again as the app of its package, with what the options give it.
void EmbeddedRuntime::start() {
    State& current = *state;
    requireAlive();
    if (current.status != Status::Stopped) {
        throw std::logic_error("The embedded app runs already. Stop it before starting it again.");
    }

    while (current.launches.isLaunched()) {
        (void)current.launches.pop();
    }

    current.launches.setArguments(current.options.arguments);
    current.launches.setNativeAccess(current.options.nativeAccess);
    current.exitStatus = 0;
    open(current.options.package);
    report();
}

void EmbeddedRuntime::stop() {
    if (state->engine == nullptr) {
        return;
    }

    close();
    setStatus(Status::Stopped);
    report();
}

void EmbeddedRuntime::destroy() {
    close();
    state->target = {};
    state->destroyed = true;
    setStatus(Status::Stopped);
}

bool EmbeddedRuntime::isDestroyed() const noexcept {
    return state->destroyed;
}

void EmbeddedRuntime::restart() {
    requireAlive();
    stop();
    start();
}

// The app loses the input of the player before it goes to the background and gains it back once it came back.
void EmbeddedRuntime::setPaused(bool value) {
    State& current = *state;
    requireAlive();
    if (current.paused == value) {
        return;
    }

    const bool before = current.hasInput();
    current.paused = value;
    if (value) {
        followFocus(before);
        current.events.push_back({.type = Event::Type::Suspended});
    } else {
        current.events.push_back({.type = Event::Type::Resumed});
        followFocus(before);
    }

    if (current.engine != nullptr) {
        setStatus(value ? Status::Paused : Status::Running);
    }
}

void EmbeddedRuntime::setFocused(bool value) {
    State& current = *state;
    requireAlive();
    if (current.focused == value) {
        return;
    }

    const bool before = current.hasInput();
    current.focused = value;
    followFocus(before);
}

bool EmbeddedRuntime::isFocused() const noexcept {
    return state->focused;
}

void EmbeddedRuntime::setPlacement(const math::Rect2D& pixels) {
    State& current = *state;
    current.placement = pixels;
    current.textInput.setPlacement(pixels, current.window.getFramebufferSize());
}

// The engine of the app hears the input come and go as the focus of a window, whose loss releases every key, button and finger that went down in the app.
void EmbeddedRuntime::followFocus(bool before) {
    State& current = *state;
    const bool now = current.hasInput();
    if (before == now) {
        return;
    }

    current.textInput.setFocused(now);
    if (current.engine != nullptr) {
        current.events.push_back({.type = now ? Event::Type::FocusGained : Event::Type::FocusLost});
    }
}

// The app draws into a new texture of the new size from its next frame, and hears that its window resized before it draws.
void EmbeddedRuntime::resize(math::Vec2 size, float density, const math::Insets& safeArea) {
    requireAlive();
    if (!std::isfinite(size.x) || !std::isfinite(size.y) || size.x <= 0.0F || size.y <= 0.0F || !std::isfinite(density) || density <= 0.0F) {
        throw std::invalid_argument("An embedded app needs a size and a density that are positive numbers.");
    }

    const int width = static_cast<int>(std::lround(size.x * density));
    const int height = static_cast<int>(std::lround(size.y * density));
    if (width < 1 || height < 1 || width > kMaxSide || height > kMaxSide) {
        throw std::invalid_argument(std::format("The surface of an embedded app is {} by {} pixels. Give it a size whose sides in pixels run from 1 to {}.", width, height, kMaxSide));
    }

    State& current = *state;
    graphics::Device& graphics = current.host.getGraphics();
    const gpu::Device::PixelFormat depth = gpu::EmbeddedDevice::getDepthFormat(graphics.getGpu());
    current.target = graphics.createRenderTarget(width, height, {}, {.colors = {gpu::EmbeddedDevice::kColorFormat}, .depthFormat = depth});
    current.options.size = size;
    current.options.density = density;
    current.options.safeArea = safeArea;

    const math::Insets pixels{safeArea.left * density, safeArea.top * density, safeArea.right * density, safeArea.bottom * density};
    current.window.setSurface({static_cast<float>(width), static_cast<float>(height)}, density, pixels);
    current.textInput.setPlacement(current.placement, {static_cast<float>(width), static_cast<float>(height)});
    if (current.device != nullptr) {
        current.device->setImages({.color = current.target.getColorAttachment(0), .depth = current.target.getDepthAttachment(), .width = width, .height = height});
        current.events.push_back({.type = Event::Type::Resized});
    }
}

void EmbeddedRuntime::send(std::string_view name, const core::Json& data) {
    State& current = *state;
    if (current.engine == nullptr) {
        throw std::logic_error("The embedded app does not run, so no message reaches it. Start it first.");
    }

    current.channel.toApp.push_back({.name = std::string(name), .data = data});
}

void EmbeddedRuntime::handleEvent(const Event& event) {
    if (state->engine != nullptr) {
        state->events.push_back(event);
    }
}

void EmbeddedRuntime::capture(graphics::Device::ReadCallback done, core::Lifetime owner) {
    requireAlive();
    state->host.getGraphics().readTarget(state->target, std::move(done), std::move(owner));
}

// The app runs its frame with its lines named after it, and the app around it hears what the frame did once the frame ended, so a listener that stops or restarts the app never runs inside its frame.
void EmbeddedRuntime::frame(double seconds) {
    State& current = *state;

    // No plugin pumps the development session of an app that is stopped, so the runtime keeps its connection going until the app starts again.
    if (current.engine == nullptr) {
        if (DevelopmentSession* session = current.launches.getDevelopmentSession()) {
            session->pump();
        }

        return;
    }

    current.gamepads.update(current.host, current.virtualGamepads, current.contributions, current.hasInput());
    {
        const State::Scope scope(current);
        current.handing.clear();
        std::swap(current.handing, current.events);
        for (const Event& event : current.handing) {
            current.engine->handleEvent(event);
        }

        current.engine->frame(seconds);
    }

    if (!current.engine->isRunning()) {
        end();
    } else if (current.engine->isRestartRequested()) {
        reopen(current.package);
    } else if (const std::optional<core::Engine::Launch>& request = current.engine->getLaunchRequest()) {
        launch(*request);
    }

    report();
}

EmbeddedRuntime::Status EmbeddedRuntime::getStatus() const noexcept {
    return state->status;
}

std::uint64_t EmbeddedRuntime::getId() const noexcept {
    return state->id;
}

const graphics::Texture& EmbeddedRuntime::getTexture() const {
    requireAlive();
    return state->target.getTexture();
}

math::Vec2 EmbeddedRuntime::getSize() const noexcept {
    return state->options.size;
}

float EmbeddedRuntime::getDensity() const noexcept {
    return state->options.density;
}

const math::Insets& EmbeddedRuntime::getSafeArea() const noexcept {
    return state->options.safeArea;
}

const EmbeddedRuntime::WindowRequests& EmbeddedRuntime::getWindowRequests() const noexcept {
    return state->window.getRequests();
}

std::uint8_t EmbeddedRuntime::getExitStatus() const noexcept {
    return state->exitStatus;
}

core::Engine* EmbeddedRuntime::getEngine() noexcept {
    return state->engine.get();
}

// A package that cannot open or a `haylen.json` that is invalid starts the error screen of the app instead, and an engine that cannot start leaves the app stopped with the reason.
void EmbeddedRuntime::open(std::shared_ptr<io::Package> source) {
    State& current = *state;
    const State::Scope scope(current);
    current.package = current.withOverlay(std::move(source));
    if (DevelopmentSession* session = current.launches.getDevelopmentSession()) {
        session->setOverlay(std::dynamic_pointer_cast<io::OverlayPackage>(current.package));
    }

    core::Engine::Setup setup = current.getSetup();
    const core::Kernel::Program& program = current.host.getKernel().getProgram();
    std::unique_ptr<core::Application> application;
    std::optional<core::PluginSet> plugins;
    core::AppConfig config;
    try {
        application = current.options.createApplication();
        const core::AppConfig::EnginePlugins enginePlugins = core::AppConfig::readEnginePlugins(*current.package);
        const std::vector<core::AppPlugins::Entry> appPlugins = current.findAppPlugins(*current.package);
        plugins.emplace(core::Engine::createPlugins(setup, *application, program.builtIns, enginePlugins, appPlugins, current.package));
        plugins->addBuiltIn(std::make_unique<EmbeddedHostPlugin>(current.channel));
        plugins->check(core::PluginDefinition::Scope::Engine);
        const std::vector<std::string> sections = PluginManifest::readConfigSections(*plugins, *current.package);
        config = core::AppConfig::fromPackage(*current.package, std::vector<std::string_view>(sections.begin(), sections.end()));
        application->configure(config);
    } catch (const std::exception& error) {
        core::Log::error("The embedded app could not be loaded: {}", error.what());
        application = std::make_unique<core::FailedApplication>(std::string("The app could not be loaded. ") + error.what());
        plugins.emplace(core::Engine::createPlugins(setup, *application, program.builtIns));
        plugins->addBuiltIn(std::make_unique<EmbeddedHostPlugin>(current.channel));
        config = {};
    }

    auto device = std::make_unique<gpu::EmbeddedDevice>(current.host.getGraphics().getGpu());
    device->setImages({.color = current.target.getColorAttachment(0), .depth = current.target.getDepthAttachment(), .width = current.target.getWidth(), .height = current.target.getHeight()});
    gpu::EmbeddedDevice* opened = device.get();
    try {
        current.engine = std::make_unique<core::Engine>(setup, std::move(device), current.package, std::move(config), std::move(application), std::move(*plugins));
    } catch (const std::exception& error) {
        core::Log::error("The embedded app could not start: {}", error.what());
        current.failures.push_back({.error = core::AppError(error.what()), .phase = "startup"});
        return;
    }

    current.device = opened;
    current.contributions = current.host.getKernel().getLifetimes().create({});
    current.textInput.connect(current.host.findClient<ui::TextInputSessionsClient>(), current.host.getKernel().getLifetimes(), current.contributions);
    current.textInput.setFocused(current.hasInput());
    // clang-format off
    current.engine->getEvents().on<core::Engine::AppErrorRaised>([&current](const core::Engine::AppErrorRaised& raised, core::EventBus::Event&) {
        current.failures.push_back({.error = raised.error, .phase = std::string(raised.phase)});
    }, {.priority = core::EventBus::kAfterApp});
    // clang-format on

    current.engine->start();
    current.virtualGamepads = current.engine->findClient<input::VirtualGamepadsClient>();
    if (current.mixer.isPresent()) {
        audio::MixerClient::PlayOptions play = audio::MixerValues::makePlayOptions(current.bus);
        current.voice = current.mixer.playStream(current.channel.audio.lendStream(), play);
    }

    if (current.paused) {
        current.events.push_back({.type = Event::Type::Suspended});
    }

    setStatus(current.paused ? Status::Paused : Status::Running);
}

// The engine that restarts closes before the next one opens, since both would draw into the same texture.
void EmbeddedRuntime::reopen(std::shared_ptr<io::Package> source) {
    close();
    open(std::move(source));
    if (state->engine == nullptr) {
        setStatus(Status::Stopped);
    }
}

// The texture keeps the last frame of the app, and its sound, the session of its text field and its gamepads end with its engine.
void EmbeddedRuntime::close() {
    State& current = *state;
    if (current.engine == nullptr) {
        return;
    }

    if (current.voice != 0) {
        current.mixer.stop(current.voice, 0.0F);
        current.voice = 0;
    }

    // What the runtime added to the app ends before its engine stops, so the app that stops reaches no session of the app around it.
    current.textInput.reset();
    current.host.getKernel().getLifetimes().end(std::exchange(current.contributions, 0));
    {
        const State::Scope scope(current);
        current.engine->stop();
        current.engine.reset();
    }

    current.gamepads.clear();
    current.virtualGamepads = {};
    current.device = nullptr;
    current.events.clear();
    current.channel.toApp.clear();
}

void EmbeddedRuntime::requireAlive() const {
    if (state->destroyed) {
        throw std::logic_error("The embedded app was destroyed, so it runs no more. Make another one.");
    }
}

// A launched app opens like any package, in development with a session of its own when it names a development server, and an app that it launched returns to it once it quits.
void EmbeddedRuntime::launch(const core::Engine::Launch& request) {
    State& current = *state;
    current.launches.push(current.package, request);
    if (!request.developmentServer.empty()) {
        current.develop(request.developmentServer);
    }

    try {
        reopen(std::shared_ptr<io::Package>(io::Package::open(request.package, request.address)));
    } catch (const std::exception& error) {
        current.failures.push_back({.error = core::AppError(error.what()), .phase = "startup"});
        reopen(current.launches.pop().package);
    }
}

void EmbeddedRuntime::end() {
    State& current = *state;
    if (current.launches.isLaunched()) {
        reopen(current.launches.pop().package);
        return;
    }

    current.exitStatus = current.engine->getExitStatus();
    close();
    setStatus(Status::Stopped);
    quit.emit(current.exitStatus);
}

void EmbeddedRuntime::setStatus(Status value) {
    if (state->status == value) {
        return;
    }

    state->status = value;
    statusChanged.emit(value);
}

// The app around it hears the lines, the errors, the messages and the requests of the window of the frame in that order, from storage that each report reuses.
void EmbeddedRuntime::report() {
    State& current = *state;
    current.reporting.clear();
    std::swap(current.reporting, current.lines);
    for (const LogLine& line : current.reporting) {
        logged.emit(line);
    }

    current.failing.clear();
    std::swap(current.failing, current.failures);
    for (const State::Failure& failure : current.failing) {
        failed.emit(failure.error, failure.phase);
    }

    current.received.clear();
    std::swap(current.received, current.channel.toHost);
    for (const EmbeddedChannel::Message& message : current.received) {
        messageReceived.emit(message.name, message.data);
    }

    if (current.window.getRequests() != current.reportedRequests) {
        current.reportedRequests = current.window.getRequests();
        windowRequested.emit(current.reportedRequests);
    }
}

} // namespace haylen::platform
