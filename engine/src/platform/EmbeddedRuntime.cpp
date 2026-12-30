#include "haylen/platform/EmbeddedRuntime.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <exception>
#include <format>
#include <functional>
#include <iterator>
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
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/TraceRecorder.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/input/VirtualGamepadsClient.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/EmbeddedHostPlugin.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "haylen/platform/native/NativeLibraries.hpp"
#include "haylen/ui/TextInputSessionsClient.hpp"
#include "io/OverlayPackage.hpp"
#include "platform/AppShaders.hpp"
#include "platform/BridgeHandlersService.hpp"
#include "platform/ConsoleRelay.hpp"
#include "platform/EmbeddedChannel.hpp"
#include "platform/EmbeddedGamepads.hpp"
#include "platform/EmbeddedTextInput.hpp"
#include "platform/EmbeddedWindow.hpp"
#include "platform/LaunchStack.hpp"
#include "platform/NativeOverlays.hpp"
#include "platform/NativeRepliesService.hpp"
#include "platform/ProvidedDisplays.hpp"
#include "platform/ScreenOpenersService.hpp"
#include "platform/SystemStateService.hpp"

namespace haylen::platform {

// The services of the process that the engine of the embedded app takes as its own, its window and the surface it draws into, and what its frames hand the app around it.
struct EmbeddedRuntime::Internals {
    struct Failure {
        core::AppError error;
        std::string phase;
    };

    // The recording that the runtime makes, the moment it started, whether the surface took another size since and the gamepads that its last frame kept.
    struct Recorder {
        std::shared_ptr<EmbeddedRecording> recording;
        std::uint64_t start = 0;
        bool resized = false;
        std::array<EmbeddedRecording::Gamepad, input::Input::kMaxGamepads> gamepads{};
    };

    // The recording that the app plays, the frame that plays next, the moment the first one played and the end of the owner, which stops it.
    struct Playback {
        std::shared_ptr<const EmbeddedRecording> recording;
        std::size_t next = 0;
        std::uint64_t start = 0;
        std::function<void(bool completed)> done{};
        core::ScopedConnection ending{};
    };

    // A line for the console of the app, which its debug plugin answers in a frame of the app and whose answer the app around it hears once that frame ended.
    struct Command {
        std::function<void(const debug::Console::Result& result)> done;
        std::optional<debug::Console::Result> result;
    };

    // Names the lines of the log after the embedded app, counts the objects that the app makes into its account and gives the frame thread the trace recorder of its engine while the app runs on it, so a trace of either app records the spans of the frame thread of that app alone.
    class Scope final {
      public:
        explicit Scope(Internals& value) : state(value), source(&value), counted(value.account), outer(debug::TraceRecorder::getThreadRecorder()) {
            debug::TraceRecorder::setThreadRecorder(state.traceRecorder);
        }
        ~Scope() {
            state.traceRecorder = debug::TraceRecorder::getThreadRecorder();
            debug::TraceRecorder::setThreadRecorder(outer);
        }

        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

      private:
        Internals& state;
        core::Log::Source source;
        debug::ObjectAccount::Scope counted;
        debug::TraceRecorder* outer;
    };

    // Hands the listeners what waited for a report, in storage that the reports share. A listener may stop or start the app, which reports again, so the list belongs to the call meanwhile.
    template <typename Item, typename Listener> static void tell(std::vector<Item>& waiting, std::vector<Item>& storage, const Listener& listener) {
        std::vector<Item> told = std::exchange(storage, {});
        std::swap(told, waiting);
        for (const Item& item : told) {
            listener(item);
        }

        told.clear();
        storage = std::move(told);
    }

    Internals(core::Engine& owner, std::uint64_t number, Options value) : host(owner), id(number), options(std::move(value)), overlays(&Internals::getOverlayScale), bridgeHandlers(owner.getKernel().getLifetimes().getClient()), screenOpeners(owner.getKernel().getLifetimes().getClient()) {}

    // The native views of plugins never cover an embedded app, so nothing scales their reserved insets.
    [[nodiscard]] static float getOverlayScale() noexcept {
        return 1.0F;
    }

    // Whether the app has the input of the player, which neither an app in the background nor one that plays a recording has.
    [[nodiscard]] bool hasInput() const noexcept {
        return focused && !paused && !playback;
    }

    // Whether the app is in the background, because the app around it paused it or went there itself.
    [[nodiscard]] bool isSuspended() const noexcept {
        return paused || background;
    }

    // The session of an app in development reaches the development server through the services of the process, and halts the frames of the app, and with them those of the app around it, only where the program lets frames halt.
    void develop(std::string server) {
        core::Kernel& kernel = host.getKernel();
        launches.setDevelopmentSession(std::make_unique<DevelopmentSession>(kernel, console, kernel.getProgram().framesHalt, std::nullopt, std::move(server)));
    }

    // An app that a development server sends files to plays its package under an overlay that takes them. A protected release plays as it ships, since no file of it is ever replaced.
    [[nodiscard]] std::shared_ptr<io::Package> dress(std::shared_ptr<io::Package> source) const {
        const DevelopmentSession* session = launches.getDevelopmentSession();
        const bool overlaid = session != nullptr && session->hasServer();
        if (!overlaid || std::dynamic_pointer_cast<io::OverlayPackage>(source) || std::dynamic_pointer_cast<content::ReleasePackage>(source)) {
            return source;
        }

        return std::make_shared<io::OverlayPackage>(std::move(source));
    }

    // The application that the options name plays the app, or the one of the program without it.
    [[nodiscard]] std::unique_ptr<core::Application> makeApplication() const {
        if (options.createApplication) {
            return options.createApplication();
        }

        const core::Kernel::Program& program = host.getKernel().getProgram();
        if (!program.createApplication) {
            throw std::logic_error("This program has no application that plays an embedded app. Name one in the option \"createApplication\" of the embedded app.");
        }

        return program.createApplication();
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

    void runInScope(const std::function<void()>& work) {
        const Scope scope(*this);
        work();
    }

    [[nodiscard]] core::Engine::Setup getSetup() {
        return {.kernel = host.getKernel(), .window = window, .launches = launches, .nativeOverlays = overlays, .systemState = systemState, .nativeReplies = nativeReplies, .console = console, .bridgeHandlers = bridgeHandlers, .screenOpeners = screenOpeners, .nativeLibraries = nativeLibraries, .pluginStreams = pluginStreams, .providedDisplays = providedDisplays, .launchReason = core::Engine::kWindowLaunchReason, .appVariant = host.getAppVariant(), .audioDevice = false, .unseen = host.isUnseen(), .embedded = true, .budget = options.budget, .outer = core::Engine::Outer{.composer = host.getFrameComposer(), .run = [this](const std::function<void()>& work) { runInScope(work); }}, .inputClock = [this] { return host.getInputTime(); }};
    }

    core::Engine& host;
    std::uint64_t id = 0;
    Options options;
    std::shared_ptr<io::Package> package;
    NativeOverlays overlays;
    SystemStateService systemState;
    NativeRepliesService nativeReplies{core::Owners(host.getKernel())};
    ConsoleRelay console;

    // Declared after the console, so the development session that it holds takes its lines out of the console before the console ends.
    LaunchStack launches;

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

    // The texture that the frame of the app draws into, which stays until the frame ended, whatever size the app takes in between.
    graphics::RenderTarget drawn;
    std::shared_ptr<debug::ObjectAccount> account;
    gpu::EmbeddedDevice::Census gpuObjects;
    std::vector<debug::ObjectAccount::Entry> leaks;
    gpu::EmbeddedDevice* device = nullptr;

    // The owner of the follower of the GPU device of the app around it, for as long as the engine lives.
    std::optional<core::LifetimeSource> graphicsFollower;
    std::unique_ptr<core::Engine> engine;
    audio::MixerClient mixer;
    HaylenHandle bus = 0;
    HaylenHandle voice = 0;
    State status = State::Stopped;
    bool paused = false;
    bool background = false;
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
    std::optional<Recorder> recorder;
    std::optional<Playback> playback;
    std::vector<std::shared_ptr<Command>> commands;
    std::vector<std::function<void()>> settled;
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

    state = std::make_unique<Internals>(host, id, std::move(options));
    Internals& current = *state;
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

    resize(current.options.size, current.options.pixelDensity, current.options.safeArea);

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
    Internals& current = *state;
    requireAlive();
    if (current.status != State::Stopped) {
        throw std::logic_error("The embedded app runs already. Stop it before starting it again.");
    }

    while (current.launches.isLaunched()) {
        static_cast<void>(current.launches.pop());
    }

    current.launches.setArguments(current.options.arguments);
    current.launches.setNativeAccess(current.options.nativeAccess);
    current.exitStatus = 0;
    current.launches.setShaders(AppShaders(current.host.getOfferedShaders()));
    open(current.launches.mountShaders(current.options.package, current.host.getGraphics().getGpu().getApi()));
    report();
}

void EmbeddedRuntime::stop() {
    if (state->engine == nullptr) {
        return;
    }

    close();
    setState(State::Stopped);
    report();
}

void EmbeddedRuntime::destroy() {
    close();
    state->target = {};
    state->destroyed = true;
    setState(State::Stopped);
    settle();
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
    Internals& current = *state;
    requireAlive();
    if (current.paused == value) {
        return;
    }

    const bool before = current.hasInput();
    const bool suspended = current.isSuspended();
    current.paused = value;
    if (value) {
        followFocus(before);
        followSuspension(suspended);
    } else {
        followSuspension(suspended);
        followFocus(before);
    }

    if (current.engine != nullptr) {
        setState(value ? State::Paused : State::Running);
    }
}

// An app that the app around it paused stays in the background once that app comes back.
void EmbeddedRuntime::setBackground(bool value) {
    const bool before = state->isSuspended();
    state->background = value;
    followSuspension(before);
}

void EmbeddedRuntime::followSuspension(bool before) {
    Internals& current = *state;
    const bool now = current.isSuspended();
    if (before != now && current.engine != nullptr) {
        current.events.push_back({.type = now ? Event::Type::Suspended : Event::Type::Resumed});
    }
}

void EmbeddedRuntime::setFocused(bool value) {
    Internals& current = *state;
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
    Internals& current = *state;
    current.placement = pixels;
    current.textInput.setPlacement(pixels, current.window.getFramebufferSize());
}

// The engine of the app hears the input come and go as the focus of a window, whose loss releases every key, button and finger that went down in the app.
void EmbeddedRuntime::followFocus(bool before) {
    Internals& current = *state;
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
void EmbeddedRuntime::resize(math::Vec2 size, float pixelDensity, const math::Insets& safeArea) {
    requireAlive();
    if (!std::isfinite(size.x) || !std::isfinite(size.y) || size.x <= 0.0F || size.y <= 0.0F || !std::isfinite(pixelDensity) || pixelDensity <= 0.0F) {
        throw std::invalid_argument("An embedded app needs a size and a pixel density that are positive numbers.");
    }

    const int width = static_cast<int>(std::lround(size.x * pixelDensity));
    const int height = static_cast<int>(std::lround(size.y * pixelDensity));
    if (width < 1 || height < 1 || width > kMaxSide || height > kMaxSide) {
        throw std::invalid_argument(std::format("The surface of an embedded app is {} by {} pixels. Give it a size whose sides in pixels run from 1 to {}.", width, height, kMaxSide));
    }

    Internals& current = *state;
    if (width != current.target.getWidth() || height != current.target.getHeight()) {
        leaveRecordings();
    }

    graphics::Device& graphics = current.host.getGraphics();
    const gpu::Device::PixelFormat depth = gpu::EmbeddedDevice::getDepthFormat(graphics.getGpu());
    current.target = graphics.createRenderTarget(width, height, {}, {.colorFormats = {gpu::EmbeddedDevice::kColorFormat}, .depthFormat = depth, .announcesLoss = false});
    current.options.size = size;
    current.options.pixelDensity = pixelDensity;
    current.options.safeArea = safeArea;

    const math::Insets pixels{safeArea.left * pixelDensity, safeArea.top * pixelDensity, safeArea.right * pixelDensity, safeArea.bottom * pixelDensity};
    current.window.setSurface({static_cast<float>(width), static_cast<float>(height)}, pixelDensity, pixels);
    current.textInput.setPlacement(current.placement, {static_cast<float>(width), static_cast<float>(height)});
    if (current.device != nullptr) {
        current.events.push_back({.type = Event::Type::Resized});
    }
}

// The positions of a recording count in the pixels of one size, so neither a recording nor its playback goes on in a surface of another one.
void EmbeddedRuntime::leaveRecordings() {
    if (state->recorder) {
        state->recorder->resized = true;
    }

    stopPlaying();
}

void EmbeddedRuntime::send(std::string_view name, const core::Json& data) {
    requireRunning("no message reaches it");
    Internals& current = *state;
    current.channel.toApp.push_back({.name = std::string(name), .data = data});
}

// An app that plays a recording hears the input of the recording alone.
void EmbeddedRuntime::handleEvent(const Event& event) {
    if (state->engine != nullptr && !(state->playback && EmbeddedRecording::keeps(event))) {
        state->events.push_back(event);
    }
}

void EmbeddedRuntime::capture(graphics::Device::ReadCallback done, core::Lifetime owner) {
    requireAlive();
    state->host.getGraphics().readTarget(state->target, std::move(done), std::move(owner));
}

// The app runs its frame with its lines named after it, and the app around it hears what the frame did once the code of the app returned, so a listener that stops or restarts the app never runs inside it.
void EmbeddedRuntime::frame(double seconds) {
    Internals& current = *state;

    // A hook of the app around it that failed at the end of its frame kept the plugin from ending the frame of this one.
    completeFrame();

    // No plugin pumps the development session of an app that is stopped, so the runtime keeps its connection going until the app starts again.
    if (current.engine == nullptr) {
        if (DevelopmentSession* session = current.launches.getDevelopmentSession()) {
            session->pump();
        }

        return;
    }

    const bool playing = current.playback && !current.isSuspended();
    current.window.setHostFrameRate(current.host.getWindow().getFrameRate());
    if (playing) {
        seconds = takeRecordedFrame();
    } else if (!current.playback) {
        current.gamepads.follow(current.host, current.hasInput());
    }

    if (current.recorder && !current.isSuspended()) {
        recordFrame(seconds);
    }

    current.gamepads.write(current.host, current.virtualGamepads, current.contributions, current.hasInput());
    current.window.setTakingFrames(current.host.isDrawing());
    current.drawn = current.target;
    current.device->setImages({.color = current.drawn.getColorAttachment(0), .depth = current.drawn.getDepthAttachment(), .width = current.drawn.getWidth(), .height = current.drawn.getHeight()});
    {
        const Internals::Scope scope(current);
        current.handing.clear();
        std::swap(current.handing, current.events);
        for (const Event& event : current.handing) {
            current.engine->handleEvent(event);
        }

        current.engine->getClock().setRefreshTime(current.host.getClock().getRefreshTime());
        current.engine->frame(seconds);
    }

    // The passes of the app draw on the GPU device through its own graphics device, so the one of the host never sees them.
    current.host.getGraphics().noteWritten(current.drawn.getTexture());

    if (playing && current.playback->next == current.playback->recording->getFrames().size()) {
        finishPlaying(true);
    }

    // A playback that ended reads its image from the frame that just drew, before the app quits or restarts, as it does when the frame waits for the app around it.
    if (!current.engine->isFrameWaiting()) {
        settle();
        followRequests();
    }

    report();
}

void EmbeddedRuntime::completeFrame() {
    Internals& current = *state;
    if (current.engine == nullptr || !current.engine->isFrameWaiting()) {
        return;
    }

    {
        const Internals::Scope scope(current);
        current.engine->completeFrame();
    }

    followRequests();
    report();
}

// The app quits, restarts or launches another one once its frame ended, unless who heard of that frame stopped it.
void EmbeddedRuntime::followRequests() {
    Internals& current = *state;
    current.drawn = {};
    if (current.engine == nullptr) {
        return;
    }

    if (!current.engine->isRunning()) {
        end();
    } else if (current.engine->isRestartRequested()) {
        reopen(current.package);
    } else if (const std::optional<core::Engine::Launch>& request = current.engine->getLaunchRequest()) {
        launch(*request);
    }
}

EmbeddedRuntime::State EmbeddedRuntime::getState() const noexcept {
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

float EmbeddedRuntime::getPixelDensity() const noexcept {
    return state->options.pixelDensity;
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
    Internals& current = *state;
    current.account = std::make_shared<debug::ObjectAccount>();
    current.gpuObjects = {};
    current.leaks.clear();
    const Internals::Scope scope(current);
    const debug::DebugPlugin* tools = current.host.findService<debug::DebugPlugin>();
    current.console.setOpen(current.options.console.value_or(tools != nullptr && tools->isConsoleEnabled()));
    current.package = current.dress(std::move(source));
    if (DevelopmentSession* session = current.launches.getDevelopmentSession()) {
        session->setOverlay(std::dynamic_pointer_cast<io::OverlayPackage>(current.package));
    }

    current.window.setHostFrameRate(current.host.getWindow().getFrameRate());
    core::Engine::Setup setup = current.getSetup();
    const core::Kernel::Program& program = current.host.getKernel().getProgram();
    std::unique_ptr<core::Application> application;
    std::optional<core::PluginSet> plugins;
    core::AppConfig config;
    try {
        application = current.makeApplication();
        if (DevelopmentSession* session = current.launches.getDevelopmentSession()) {
            session->prepare(*application);
        }

        const core::AppConfig::EnginePlugins enginePlugins = core::AppConfig::readEnginePlugins(*current.package);
        const std::vector<core::AppPlugins::Entry> appPlugins = current.findAppPlugins(*current.package);
        plugins.emplace(core::Engine::createPlugins(setup, *application, program.builtIns, enginePlugins, appPlugins, current.package));
        plugins->addBuiltIn(std::make_unique<EmbeddedHostPlugin>(current.channel));
        plugins->check(core::PluginDefinition::Scope::Engine);
        config = core::AppConfig::fromPackage(*current.package, plugins->getConfigSections());
        application->configure(config);
    } catch (const std::exception& error) {
        core::Log::error("The embedded app could not be loaded: {}", core::ExceptionText::describe(error));
        application = std::make_unique<core::FailedApplication>(std::string("The app could not be loaded. ") + core::ExceptionText::describe(error));
        plugins.emplace(core::Engine::createPlugins(setup, *application, program.builtIns));
        plugins->addBuiltIn(std::make_unique<EmbeddedHostPlugin>(current.channel));
        config = {};
    }

    auto device = std::make_unique<gpu::EmbeddedDevice>(current.host.getGraphics().getGpu(), current.gpuObjects);
    device->setImages({.color = current.target.getColorAttachment(0), .depth = current.target.getDepthAttachment(), .width = current.target.getWidth(), .height = current.target.getHeight()});
    gpu::EmbeddedDevice* opened = device.get();
    try {
        current.engine = std::make_unique<core::Engine>(setup, std::move(device), current.package, std::move(config), std::move(application), std::move(*plugins));
    } catch (const std::exception& error) {
        core::Log::error("The embedded app could not start: {}", core::ExceptionText::describe(error));
        current.failures.push_back({.error = core::AppError(core::ExceptionText::describe(error)), .phase = "startup"});
        return;
    }

    current.device = opened;
    // The app loses its GPU device with the app around it and goes on with it on the next one, whose objects take the handles that both know.
    // clang-format off
    current.host.getGraphics().follow({
        .released = [&current](gpu::Device& standIn) {
            const Internals::Scope running(current);
            current.engine->loseGraphicsObjects(standIn);
            current.device->setHost(standIn);
        },
        .restored = [&current](gpu::Device& replacement) {
            current.device->setHost(replacement);
            current.engine->getGraphics().restoreObjects();
        },
        .refill = [&current] {
            const Internals::Scope running(current);
            current.engine->refillGraphics();
        },
    }, current.graphicsFollower.emplace().getLifetime());
    // clang-format on
    current.contributions = current.host.getKernel().getLifetimes().create({});
    current.textInput.connect(current.host.findClient<ui::TextInputSessionsClient>(), current.host.getWindow().getTextInput().isOpenedAtEnd(), current.host.getKernel().getLifetimes(), current.contributions);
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

    if (current.isSuspended()) {
        current.events.push_back({.type = Event::Type::Suspended});
    }

    setState(current.paused ? State::Paused : State::Running);
}

// The engine that restarts closes before the next one opens, since both would draw into the same texture.
void EmbeddedRuntime::reopen(std::shared_ptr<io::Package> source) {
    close();
    open(std::move(source));
    if (state->engine == nullptr) {
        setState(State::Stopped);
    }
}

// The texture keeps the last frame of the app, and its sound, the session of its text field and its gamepads end with its engine.
void EmbeddedRuntime::close() {
    Internals& current = *state;
    if (current.engine == nullptr) {
        return;
    }

    if (current.voice != 0) {
        current.mixer.stop(current.voice, 0.0F);
        current.voice = 0;
    }

    current.graphicsFollower.reset();

    // What the runtime added to the app ends before its engine stops, so the app that stops reaches no session of the app around it.
    current.textInput.reset();
    current.host.getKernel().getLifetimes().end(std::exchange(current.contributions, 0));
    {
        const Internals::Scope scope(current);
        current.engine->stop();
        current.engine.reset();
    }

    current.gamepads.clear();
    current.virtualGamepads = {};
    current.device = nullptr;
    current.drawn = {};
    current.events.clear();
    current.channel.toApp.clear();
    failCommands();
    findLeaks();
}

// The engine, its jobs and its Lua are gone, so whatever the account and the device still count is held from outside the app.
void EmbeddedRuntime::findLeaks() {
    Internals& current = *state;
    current.leaks = current.account->getEntries();
    const auto& counts = current.gpuObjects.getCounts();
    for (std::size_t kind = 0; kind < counts.size(); ++kind) {
        if (counts[kind] > 0) {
            current.leaks.push_back({.name = std::string(gpu::EmbeddedDevice::Census::kKinds[kind]), .count = static_cast<std::uint64_t>(counts[kind])});
        }
    }

    if (current.leaks.empty()) {
        return;
    }

    std::string list;
    for (const debug::ObjectAccount::Entry& leak : current.leaks) {
        list += std::format("{}{} \"{}\"", list.empty() ? "" : ", ", leak.count, leak.name);
    }

    core::Log::warning("The embedded app {} ended and left objects that something outside it still holds: {}.", current.id, list);
}

void EmbeddedRuntime::requireRunning(std::string_view purpose) const {
    requireAlive();
    if (state->engine == nullptr) {
        throw std::logic_error(std::format("The embedded app does not run, so {}. Start it first.", purpose));
    }
}

void EmbeddedRuntime::startRecording() {
    requireRunning("no input of it can be recorded");
    Internals& current = *state;
    if (current.recorder) {
        throw std::logic_error("The embedded app records its input already. End that recording before starting another one.");
    }

    if (current.playback) {
        throw std::logic_error("The embedded app plays a recording, so its input cannot be recorded. Wait until the recording ends or stop it.");
    }

    Internals::Recorder& recorder = current.recorder.emplace(Internals::Recorder{.recording = std::make_shared<EmbeddedRecording>(current.target.getWidth(), current.target.getHeight()), .start = current.host.getInputTime()});
    for (std::size_t slot = 0; slot < recorder.gamepads.size(); ++slot) {
        recorder.gamepads[slot].slot = slot;
    }

    // The app that has the input of the player gains it again as the recording plays, which starts without it.
    if (current.hasInput()) {
        current.events.insert(current.events.begin(), Event{.type = Event::Type::FocusGained});
    }
}

std::shared_ptr<EmbeddedRecording> EmbeddedRuntime::stopRecording() {
    if (!state->recorder) {
        throw std::logic_error("The embedded app records no input. Start a recording first.");
    }

    Internals::Recorder recorder = std::move(*state->recorder);
    state->recorder.reset();
    if (recorder.resized) {
        throw std::logic_error("The surface of the embedded app took another size during the recording, whose positions count in the pixels of one size. Keep the size of the app while it records.");
    }

    return std::move(recorder.recording);
}

bool EmbeddedRuntime::isRecording() const noexcept {
    return state->recorder.has_value();
}

// Keeps the input that the frame hands the app, whose times count from the start of the recording, and the gamepads that changed since the frame before.
void EmbeddedRuntime::recordFrame(double seconds) {
    Internals& current = *state;
    Internals::Recorder& recorder = *current.recorder;
    EmbeddedRecording::Frame frame{.seconds = seconds, .hostFrameRate = current.host.getWindow().getFrameRate()};
    for (const Event& event : current.events) {
        if (EmbeddedRecording::keeps(event)) {
            Event& kept = frame.events.emplace_back(event);
            kept.time = event.time == 0 ? 0 : event.time - recorder.start + EmbeddedRecording::kStart;
        }
    }

    for (const EmbeddedRecording::Gamepad& gamepad : current.gamepads.getStates()) {
        EmbeddedRecording::Gamepad& last = recorder.gamepads[gamepad.slot];
        if (gamepad != last) {
            last = gamepad;
            frame.gamepads.push_back(gamepad);
        }
    }

    recorder.recording->add(std::move(frame));
}

void EmbeddedRuntime::play(std::shared_ptr<const EmbeddedRecording> recording, std::function<void(bool completed)> done, const core::Lifetime& owner) {
    requireRunning("it plays no recording");
    Internals& current = *state;
    if (current.playback) {
        throw std::logic_error("The embedded app plays a recording already. Stop it before playing another one.");
    }

    if (current.recorder) {
        throw std::logic_error("The embedded app records its input, so it plays no recording. End the recording first.");
    }

    if (recording->getWidth() != current.target.getWidth() || recording->getHeight() != current.target.getHeight()) {
        throw std::invalid_argument(std::format("The recording was made on a surface of {} by {} pixels, and the surface of the embedded app is {} by {}. Give the app the size and the pixel density of the recording.", recording->getWidth(), recording->getHeight(), current.target.getWidth(), current.target.getHeight()));
    }

    if (owner.isEnded()) {
        return;
    }

    // The app lets go of the input of the player and of its gamepads before the first frame of the recording.
    const bool before = current.hasInput();
    current.playback.emplace(Internals::Playback{.recording = std::move(recording), .start = current.host.getInputTime()});
    current.playback->done = owner.guard(std::move(done));
    current.playback->ending = core::ScopedConnection(owner.onEnd([this] { stopPlaying(); }));
    followFocus(before);
    current.gamepads.reset();
    if (current.playback->recording->getFrames().empty()) {
        finishPlaying(true);
    }
}

void EmbeddedRuntime::stopPlaying() {
    if (state->playback) {
        finishPlaying(false);
    }
}

bool EmbeddedRuntime::isPlaying() const noexcept {
    return state->playback.has_value();
}

// Hands the app the input of the next frame of the recording, with its times moved to the moment the recording started to play and the frame rate that the app around it had, and returns the seconds that the frame advances.
double EmbeddedRuntime::takeRecordedFrame() {
    Internals& current = *state;
    Internals::Playback& playback = *current.playback;
    const EmbeddedRecording::Frame& frame = playback.recording->getFrames()[playback.next];
    ++playback.next;
    for (const Event& event : frame.events) {
        Event& played = current.events.emplace_back(event);
        played.time = event.time == 0 ? 0 : event.time - EmbeddedRecording::kStart + playback.start;
    }

    current.gamepads.play(frame.gamepads);
    current.window.setHostFrameRate(frame.hostFrameRate);
    return frame.seconds;
}

// The app lets go of what the recording left down, and gains the input of the player back when it has it.
void EmbeddedRuntime::finishPlaying(bool completed) {
    Internals& current = *state;
    std::function<void(bool completed)> done = std::move(current.playback->done);
    const bool before = current.hasInput();
    current.playback.reset();
    if (current.engine != nullptr) {
        current.events.push_back({.type = Event::Type::FocusLost});
    }

    followFocus(before);
    if (done) {
        current.settled.emplace_back([done = std::move(done), completed] { done(completed); });
    }
}

void EmbeddedRuntime::runCommand(std::string line, std::function<void(const debug::Console::Result& result)> done, const core::Lifetime& owner) {
    requireRunning("its console runs no line");
    Internals& current = *state;
    const auto command = std::make_shared<Internals::Command>();
    command->done = owner.guard(std::move(done));
    current.commands.push_back(command);
    current.console.submit(std::move(line), [command](const debug::Console::Result& result) { command->result = result; }, this);
}

// The lines that the app that ended did not run fail, and never reach the app that runs next.
void EmbeddedRuntime::failCommands() {
    Internals& current = *state;
    current.console.withdraw(this);
    for (const std::shared_ptr<Internals::Command>& command : current.commands) {
        if (!command->result) {
            command->result = debug::Console::Result{.ok = false, .output = "The embedded app ended before its console ran the line."};
        }
    }
}

const std::vector<debug::ObjectAccount::Entry>& EmbeddedRuntime::getLeaks() const noexcept {
    return state->leaks;
}

// Hands the answers of the console and the ends of the recordings to those who asked for them, from storage of their own, since an answer may ask for more.
void EmbeddedRuntime::settle() {
    Internals& current = *state;
    std::vector<std::shared_ptr<Internals::Command>> answered;
    std::ranges::copy_if(current.commands, std::back_inserter(answered), [](const std::shared_ptr<Internals::Command>& command) { return command->result.has_value(); });
    std::erase_if(current.commands, [](const std::shared_ptr<Internals::Command>& command) { return command->result.has_value(); });
    for (const std::shared_ptr<Internals::Command>& command : answered) {
        command->done(*command->result);
    }

    for (const std::function<void()>& ending : std::exchange(current.settled, {})) {
        ending();
    }
}

void EmbeddedRuntime::requireAlive() const {
    if (state->destroyed) {
        throw std::logic_error("The embedded app was destroyed, so it runs no more. Make another one.");
    }
}

// A launched app opens like any package, in development with a session of its own when it names a development server, and an app that it launched returns to it once it quits.
void EmbeddedRuntime::launch(const core::Engine::Launch& request) {
    Internals& current = *state;
    current.launches.push(current.package, request, current.engine->getOfferedShaders());
    if (!request.developmentServer.empty()) {
        current.develop(request.developmentServer);
    }

    try {
        reopen(current.launches.mountShaders(io::Package::open(request.package, request.address), current.host.getGraphics().getGpu().getApi()));
    } catch (const std::exception& error) {
        current.failures.push_back({.error = core::AppError(core::ExceptionText::describe(error)), .phase = "startup"});
        reopen(current.launches.pop().package);
    }
}

void EmbeddedRuntime::end() {
    Internals& current = *state;
    if (current.launches.isLaunched()) {
        reopen(current.launches.pop().package);
        return;
    }

    // A listener of the status may start the app again, which clears the status of the run that ended.
    const std::uint8_t exitStatus = current.engine->getExitStatus();
    current.exitStatus = exitStatus;
    close();
    setState(State::Stopped);
    quit.emit(exitStatus);
}

// A recording that plays outlives a restart of the app, which the recorded run did too, and ends with the app.
void EmbeddedRuntime::setState(State value) {
    if (value == State::Stopped && state->playback) {
        finishPlaying(false);
    }

    if (state->status == value) {
        return;
    }

    state->status = value;
    stateChanged.emit(value);
}

// The app around it hears the lines, the errors, the messages and the requests of the window of the frame in that order.
void EmbeddedRuntime::report() {
    Internals& current = *state;
    // clang-format off
    Internals::tell(current.lines, current.reporting, [this](const LogLine& line) { logged.emit(line); });
    Internals::tell(current.failures, current.failing, [this](const Internals::Failure& failure) { failed.emit(failure.error, failure.phase); });
    Internals::tell(current.channel.toHost, current.received, [this](const EmbeddedChannel::Message& message) { messageReceived.emit(message.name, message.data); });
    // clang-format on

    if (current.window.getRequests() != current.reportedRequests) {
        current.reportedRequests = current.window.getRequests();
        windowChanged.emit(current.reportedRequests);
    }

    settle();
}

} // namespace haylen::platform
