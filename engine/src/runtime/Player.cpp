#include "runtime/Player.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "content/ReleasePackage.hpp"
#include "core/FailedApplication.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/content/Bootstrap.hpp"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Applications.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EngineHolds.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/DeviceOptions.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/LinksClient.hpp"
#include "haylen/platform/NativeCallsClient.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "haylen/platform/UserDataClient.hpp"
#include "haylen/platform/native/NativeLibraries.hpp"
#include "io/OverlayPackage.hpp"
#include "platform/ContractDisplays.hpp"
#include "platform/ContractOutputs.hpp"
#include "platform/EnginePlatform.hpp"
#include "platform/LaunchOptions.hpp"
#include "platform/LaunchStack.hpp"
#include "platform/PageShaders.hpp"
#include "platform/RuntimeServices.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/GraphicsApiOrder.hpp"
#include "runtime/Process.hpp"

namespace haylen::platform {

// The services of the runtime exist once the plugins of the process started, before the runtime creates the player.
Player::Player(const Options& options) : allowed(options), desktop(RuntimeServices::find<DesktopClient>(getKernel())), window(RuntimeServices::require<WindowClient>(getKernel())), appWindow(getKernel(), launches) {
    getKernel().getProgram().framesHalt = options.canHaltFrames;
}

const Player::Options& Player::getOptions() noexcept {
    return getCurrent().allowed;
}

int Player::getExitStatus() noexcept {
    return Process::getCurrent().getExitStatus();
}

// A player that fails to start leaves no player behind, so the process ends without a player to clean up.
void Player::create(int argc, char** argv, const Options& options) {
    try {
        prepare(argc, argv, options);
    } catch (...) {
        Process::getCurrent().setPlayer(nullptr);
        throw;
    }
}

void Player::prepare(int argc, char** argv, const Options& options) {
    Process& process = Process::getCurrent();
    process.setPlayer(std::make_unique<Player>(options));
    Player& runtime = getCurrent();
    LaunchOptions launchOptions = LaunchOptions::parse(argc, argv);
    // A release build carries the bootstrap of its app and plays its protected release, which never runs in development.
    if (launchOptions.development && content::Bootstrap::find() != nullptr) {
        core::Log::warning("The release build of the app ignores \"--dev\" and \"--dev-server\", since a release never runs in development.");
        launchOptions.development = false;
    }

    if (!launchOptions.package.empty() && content::Bootstrap::find() != nullptr) {
        core::Log::warning("The release build of the app ignores the package \"{}\", since it plays only its own release.", launchOptions.package);
        launchOptions.package.clear();
    }

    for (const std::string& folder : launchOptions.nativeFolders) {
        process.getNativeLibraries().addSearchFolder(folder);
    }

    if (!launchOptions.licenses.empty() && content::Bootstrap::find() != nullptr) {
        core::Log::warning("The release build of the app ignores the notices of \"{}\", since it ships its own.", launchOptions.licenses);
    } else if (!launchOptions.licenses.empty()) {
        process.setNoticesFolder(launchOptions.licenses);
    }

    runtime.launches.setArguments(std::move(launchOptions.arguments));

    if (launchOptions.development) {
        // A player that a development server feeds takes the saved files from the server alone, so a save never reloads twice.
        std::error_code error;
        const bool watched = launchOptions.developmentServer.empty() && !launchOptions.package.empty() && std::filesystem::is_directory(launchOptions.package, error);
        runtime.enableDevelopment(watched ? std::optional<std::filesystem::path>(launchOptions.package) : std::nullopt, launchOptions.developmentServer);
    }

    // clang-format off
    runtime.pending = runtime.load([path = launchOptions.package] {
        return path.empty() ? Process::getCurrent().openBundledPackage() : std::shared_ptr<io::Package>(io::Package::open(path));
    });
    // clang-format on
    runtime.package = runtime.pending.package;
    runtime.reopen = runtime.pending.reopen;

    // A link that launched the process reaches the instance that runs already, or this app once it starts, which takes the links of later processes from then on.
    const std::string& identifier = runtime.pending.config.identifier;
    const auto links = RuntimeServices::find<LinksClient>(getKernel());
    if (!launchOptions.link.empty()) {
        if (links.forward(identifier, launchOptions.link)) {
            process.setLaunchForwarded();
            return;
        }

        Process::getCurrent().getSystemState().reportLink(std::move(launchOptions.link));
    }

    if (links.isPresent()) {
        links.listen(identifier);
    }

    // The window opens with its desktop options already in effect, so a frameless window never shows a title bar for its first frame. Whether it can be transparent lasts for the whole run.
    const core::AppConfig::Window& window = runtime.pending.config.window;
    runtime.openingSize = {static_cast<float>(window.width), static_cast<float>(window.height)};
    runtime.graphics.emplace(runtime.resolveGraphicsApis(launchOptions.graphicsApi, window.graphicsApis));
    runtime.appWindow.prepare({.transparent = window.transparent, .resizable = window.resizable, .decorated = window.decorated, .alwaysOnTop = window.alwaysOnTop, .shownInTaskbar = window.showInTaskbar}, window.focusable);
}

bool Player::isLaunchForwarded() noexcept {
    return Process::getCurrent().isLaunchForwarded();
}

const core::AppConfig& Player::getOpeningConfig() noexcept {
    const Player& runtime = getCurrent();
    return runtime.recovering ? runtime.engine->getConfig() : runtime.pending.config;
}

math::Vec2 Player::getOpeningSize() noexcept {
    return getCurrent().openingSize;
}

std::optional<math::Rect2D> Player::getOpeningFrame() {
    const core::AppConfig::Window& window = getCurrent().pending.config.window;
    const DesktopClient& desktop = getCurrent().desktop;
    if (!window.position || !desktop.isPresent() || desktop.getWindowLimits().placesWindows) {
        return std::nullopt;
    }

    const std::vector<Display> displays = ContractDisplays::read(RuntimeServices::require<SystemDisplaysClient>(getKernel()));
    return window.position->resolve(displays, {static_cast<float>(window.width), static_cast<float>(window.height)});
}

void Player::restart(std::shared_ptr<io::Package> source) {
    restart([opened = std::move(source)] { return opened; });
}

void Player::restart(const std::function<std::shared_ptr<io::Package>()>& open) {
    Player& runtime = getCurrent();
    runtime.endLaunched();
    runtime.replace(runtime.load(open));
}

void Player::restart() {
    Player& runtime = getCurrent();
    runtime.endLaunched();
    runtime.restartApp();
}

// The app that plays starts again as it started, so one that another app launched still returns to it. A package that did not open opens again, so its reason shows again or the app plays once the package is right, unless a page or a development server wrote files in its place.
void Player::restartApp() {
    if (reopen != nullptr && package->list("").empty()) {
        replace(load(std::function(reopen)));
        return;
    }

    replace(load([opened = package] { return opened; }));
}

// The engine of the launched app closes before its development session ends, since the plugins of that engine hold it.
void Player::endLaunched() {
    if (!launches.isLaunched()) {
        return;
    }

    close();
    while (launches.isLaunched()) {
        package = launches.pop().package;
        reopen = nullptr;
    }
}

void Player::stage(std::shared_ptr<io::Package> source) {
    stop();
    Player& runtime = getCurrent();
    runtime.launches.setShaders({});
    runtime.package = std::move(source);
    runtime.reopen = nullptr;
}

DevelopmentSession* Player::getDevelopmentSession() noexcept {
    return getCurrent().launches.getDevelopmentSession();
}

io::OverlayPackage& Player::getOverlay() {
    const Player& runtime = getCurrent();
    const std::shared_ptr<io::Package>& first = runtime.launches.isLaunched() ? runtime.launches.getFirstPackage() : runtime.package;
    auto* overlay = dynamic_cast<io::OverlayPackage*>(first.get());
    if (overlay == nullptr) {
        throw std::runtime_error("The app plays a protected release, whose files a page never edits.");
    }

    return *overlay;
}

void Player::stop() {
    Player& runtime = getCurrent();
    runtime.endLaunched();
    runtime.replace(runtime.makeStopped(std::make_shared<io::MemoryPackage>("stopped")));
}

// The pipelines belong to the app that plays, in the folder of its caches, and an app that was updated starts new files, since its build and the version of the plugin contract, which grows with the engine, name them. An app without an identifier keeps no files.
std::optional<gpu::PipelineFile::Location> Player::findPipelineCache(const core::AppConfig& config) {
    if (config.identifier.empty()) {
        return std::nullopt;
    }

    const std::string_view directory = RuntimeServices::require<UserDataClient>(getKernel()).getCacheFolder(config.identifier);
    if (directory.empty()) {
        return std::nullopt;
    }

    const std::filesystem::path folder(std::u8string(directory.begin(), directory.end()));
    return gpu::PipelineFile::Location{.folder = folder / "pipelines", .build = std::format("{} {} {}", config.version, config.build, static_cast<int>(HAYLEN_CONTRACT_VERSION))};
}

// Debug builds turn on the validation of the graphics API, and an app that keeps the XR plugin asks for a device that draws the XR device of the system.
bool Player::openGpuDevice() {
    Player& runtime = getCurrent();
    if (runtime.openedDevice != nullptr) {
        return true;
    }

#if defined(NDEBUG)
    constexpr bool validation = false;
#else
    constexpr bool validation = true;
#endif
    const core::AppConfig::Window& opening = getOpeningConfig().window;
    const std::vector<std::string>& removed = getOpeningConfig().engine.remove;
    const bool xr = std::ranges::find(removed, std::string_view("haylen.xr")) == removed.end();
    const gpu::DeviceOptions options{.validation = validation, .adapter = opening.adapter, .extendedRange = opening.dynamicRange == Window::DynamicRange::Extended, .displayP3 = opening.colorSpace == Window::ColorSpace::DisplayP3, .windowDepth = opening.depthStencil, .xrCompatible = xr, .pipelineCache = findPipelineCache(getOpeningConfig())};
    runtime.openedDevice = runtime.graphics->open(runtime.window, options, std::chrono::steady_clock::now());
    return runtime.openedDevice != nullptr;
}

// A device that stopped working, after a reset of the GPU, the removal of the adapter or a lost context, gives way to a new one, on which the app goes on with its whole state once the window prepared it. The lost device goes first, since a window takes one device at a time. The app lets go of what the player holds before it waits, since it hears no input until then.
void Player::replaceLostDevice() {
    if (engine == nullptr || (!recovering && !engine->getGraphics().getGpu().isLost())) {
        return;
    }

    try {
        if (!recovering) {
            if (const std::optional<std::string> failure = graphics->recordLoss(std::chrono::steady_clock::now())) {
                fail(*failure);
                return;
            }

            if (window.isContextLost()) {
                core::Log::info("The window lost the context of its graphics API, such as a canvas whose WebGL2 context the browser took, so the app goes on once the context comes back.");
            }

            for (const Event& release : heldInput.release()) {
                hand(release);
            }

            engine->loseGraphics(gpu::Devices::createLost(engine->getGraphics().getGpu()));
            recovering = true;
            Process::getCurrent().getEmbedding().report(core::EmbeddingClient::ReportKind::DeviceChanged);
        }

        if (openGpuDevice()) {
            restoreGraphics();
        }
    } catch (const std::exception& error) {
        fail(core::ExceptionText::describe(error));
    }
}

// The objects of an app belong to the features and the formats of the GPU that they were made for, so an app whose graphics API starts no more, whose adapter is gone or whose driver came back with other capabilities starts again on the device that took its place.
// The app hears the news that it missed before anything newer, so an event that arrives while it hears the others waits behind them.
void Player::restoreGraphics() {
    if (!engine->getGraphics().canRestore(*openedDevice)) {
        core::Log::warning("The app starts again, since the GPU that took the place of the lost one is another one, runs another graphics API or has other capabilities.");
        engine->reportGraphicsChanged(openedDevice->getApi());
        restartApp();
        return;
    }

    engine->restoreGraphics(std::move(openedDevice));
    for (std::size_t index = 0; index < missed.size(); ++index) {
        const Event event = missed[index];
        hand(event);
    }

    missed.clear();
    recovering = false;
    Process::getCurrent().getEmbedding().report(core::EmbeddingClient::ReportKind::DeviceChanged);
}

void Player::followSurface() {
    Player& runtime = getCurrent();
    if (runtime.engine == nullptr || !runtime.window.hasArea()) {
        return;
    }

    const GpuSurface described = runtime.window.getSurface();
    const gpu::Surface surface = ContractOutputs::read(described);
    if (described.detached || !surface.size.hasArea()) {
        return;
    }

    runtime.engine->getGraphics().getGpu().resizeSurface(surface.size);
}

void Player::followVsync() {
    const Player& runtime = getCurrent();
    if (runtime.engine != nullptr) {
        runtime.engine->getGraphics().getGpu().setVsync(runtime.appWindow.isVsync());
    }
}

void Player::end() {
    getCurrent().appWindow.closeWindow();
}

void Player::reportFailure(const core::Json& report) {
    EnginePlatform::reportToPlatform(RuntimeServices::find<NativeCallsClient>(getKernel()), report);
}

void Player::fail(std::string_view reason) {
    Player& runtime = getCurrent();
    runtime.close();
    core::Log::error("{}", reason);
    core::Json report = core::AppError(std::string(reason)).toJson();
    report["phase"] = "graphics";
    reportFailure(report);
    runtime.closeAfterFailure();
}

void Player::closeAfterFailure() {
    if (allowed.keepsWindowAfterFailure) {
        return;
    }

    Process::getCurrent().setExitStatus(1);
    appWindow.closeWindow();
}

// The page and whoever waits for the start, such as a request of the web editor, hear the same record.
void Player::reportFailedStart(const std::string& reason) {
    core::Json report = core::AppError(reason).toJson();
    report["phase"] = "startup";
    reportFailure(report);
    Process::getCurrent().getEmbedding().report(core::EmbeddingClient::ReportKind::StartFailed, report.dump());
}

// A page that pauses an app in a hidden tab, or resumes it there, changes nothing the app hears until the tab shows again.
void Player::setPaused(bool value) {
    Player& runtime = getCurrent();
    if (runtime.engine == nullptr) {
        return;
    }

    const std::optional<Event> event = runtime.reported.setPaused(value);
    if (event && !runtime.recovering) {
        runtime.engine->handleEvent(*event);
    } else if (event) {
        runtime.missed.push_back(*event);
    }
}

bool Player::isPlaying() noexcept {
    const Player& runtime = getCurrent();
    return runtime.engine != nullptr && runtime.playing;
}

bool Player::isPaused() noexcept {
    return getCurrent().reported.isPaused();
}

// Observers of the system outlive the player, such as those of GameController, so an event after the window closed goes nowhere.
void Player::handleEvent(const Event& event) {
    if (isHalted()) {
        postEvent(event);
        return;
    }

    if (Player* current = Process::getCurrent().getPlayer()) {
        current->deliver(event);
    }
}

bool Player::isHalted() noexcept {
    const Player* current = Process::getCurrent().getPlayer();
    if (current == nullptr) {
        return false;
    }

    const DevelopmentSession* session = current->launches.getDevelopmentSession();
    return session != nullptr && session->isHalted();
}

void Player::postEvent(Event event) {
    Process::getCurrent().postEvent(std::move(event));
}

void Player::postBack() {
    Process::getCurrent().postBack();
}

// Back reaches the app as escape, a launched app included, which leaves only through the hold of the player.
void Player::pressBack() {
    deliver({.type = Event::Type::KeyDown, .key = input::Key::Escape, .fromBackButton = true});
    deliver({.type = Event::Type::KeyUp, .key = input::Key::Escape, .fromBackButton = true});
}

core::Kernel& Player::getKernel() noexcept {
    return Process::getCurrent().getKernel();
}

core::Engine::Setup Player::getEngineSetup() noexcept {
    Player& runtime = getCurrent();
    Process& process = Process::getCurrent();
    return {.kernel = getKernel(), .window = runtime.appWindow, .launches = runtime.launches, .nativeOverlays = process.getNativeOverlays(), .systemState = process.getSystemState(), .nativeReplies = process.getNativeReplies(), .console = process.getConsoleRelay(), .bridgeHandlers = process.getBridgeHandlers(), .screenOpeners = process.getScreenOpeners(), .nativeLibraries = process.getNativeLibraries(), .pluginStreams = process.getPluginStreams(), .providedDisplays = process.getProvidedDisplays(), .launchReason = runtime.launchReason, .appVariant = process.getAppVariant(), .audioDevice = runtime.allowed.audioDevice, .unseen = runtime.allowed.unseen, .inputClock = process.getInputClock()};
}

bool Player::loadPlugins(const std::filesystem::path& list) {
    if (list.empty()) {
        return true;
    }

    if (content::Bootstrap::find() != nullptr) {
        core::Log::warning("The release build of the app ignores the plugins of \"{}\", since it links in the plugins of its app.", list.generic_string());
        return true;
    }

    Process& process = Process::getCurrent();
    try {
        process.loadPluginLibraries(list);
    } catch (const std::exception& error) {
        const std::string reason = std::format("The plugins of the app could not load. {}", core::ExceptionText::describe(error));
        core::Log::error("{}", reason);
        reportFailure(core::AppError(reason).toJson());
        process.end(1);
        return false;
    }

    return true;
}

// The plugins of the process are those of the executable, which the first phase configures. A plugin that ends the process leaves its status for the exit of the process, and a plugin that cannot start ends it with the status 1, with its failure in the log and on the page, since no app runs without the plugins of its process.
bool Player::launchProcess(core::Kernel::Phase phase) {
    Process& process = Process::getCurrent();
    if (process.isEnded()) {
        return false;
    }

    core::Kernel& kernel = process.getKernel();
    try {
        if (kernel.getScope() == nullptr) {
            core::PluginSet set(kernel);
            set.addBuiltIn(process.takeRuntime());
            process.configureProcess(set);
            kernel.configure(std::move(set));
        }

        kernel.launch(phase);
    } catch (const std::exception& error) {
        const std::string reason = std::format("The plugins of the process could not start. {}", core::ExceptionText::describe(error));
        core::Log::error("{}", reason);
        reportFailure(core::AppError(reason).toJson());
        process.end(1);
        return false;
    }

    const std::optional<core::Kernel::Exit>& exit = kernel.getExit();
    if (!exit) {
        return true;
    }

    process.end(exit->status);
    return false;
}

void Player::shutdownProcess() noexcept {
    Process::getCurrent().getKernel().shutdown();
}

Player& Player::getCurrent() noexcept {
    return *Process::getCurrent().getPlayer();
}

// Creates the application with the plugins of its engine and reads the package configuration with the sections that those plugins read, turning any failure into an app that shows the error in every orientation. A package that opened stays with the failed app, so a restart tries it again, and an app in development restarts as soon as its files change. One that did not open leaves an empty package and how it opens, for a restart to open it again.
Player::App Player::load(const std::function<std::shared_ptr<io::Package>()>& open) {
    App app;
    try {
        std::shared_ptr<io::Package> source = withOverlay(open());
        if (source->list("").empty() && !launches.isLaunched()) {
            core::Log::info("The package \"{}\" holds no files, so no app plays until it gets some.", source->getName());
            return makeStopped(std::move(source));
        }

        app.package = std::move(source);
        app.application = createApplication(core::AppConfig::readKind(*app.package));
        if (DevelopmentSession* session = launches.getDevelopmentSession()) {
            session->prepare(*app.application);
        }

        Process::getCurrent().adoptPluginLibraries();
        const core::AppConfig::EnginePlugins enginePlugins = core::AppConfig::readEnginePlugins(*app.package);
        app.plugins.emplace(core::Engine::createPlugins(getEngineSetup(), *app.application, getKernel().getProgram().builtIns, enginePlugins, getKernel().getProgram().appPlugins, app.package));
        app.plugins->check(core::PluginDefinition::Scope::Engine);
        app.config = core::AppConfig::fromPackage(*app.package, app.plugins->getConfigSections());
        app.application->configure(app.config);
    } catch (const std::exception& error) {
        if (app.package == nullptr) {
            app.package = withOverlay(std::make_shared<io::MemoryPackage>("missing"));
            app.reopen = open;
        }

        app.config = {};
        app.config.orientation = Orientation::Any;
        failLoad(app, error);
    }

    return app;
}

// The program of the process makes the application of the kinds `lua` and `cpp` itself, and a language runtime of the process the application of its kind.
std::unique_ptr<core::Application> Player::createApplication(std::string_view kind) {
    if (kind == core::Applications::kLua || kind == core::Applications::kCpp) {
        return getKernel().getProgram().createApplication();
    }

    return getKernel().getApplications().create(kind);
}

// A package without files that no app launched has nothing to play, such as the empty package of a page of the web editor before its first project, so the player shows the empty screen of a stopped app, which runs with the plugins of the engine alone. In development the application of the program prepares the session for the apps to come, since the debugger takes requests before the first one.
Player::App Player::makeStopped(std::shared_ptr<io::Package> source) {
    if (DevelopmentSession* session = launches.getDevelopmentSession(); session != nullptr && session->getExtension() == nullptr) {
        session->prepare(*getKernel().getProgram().createApplication());
    }

    App stopped{.package = std::move(source), .config = {}, .application = std::make_unique<StoppedApplication>(), .plugins = std::nullopt, .playing = false};
    stopped.config.orientation = Orientation::Any;
    stopped.plugins.emplace(core::Engine::createPlugins(getEngineSetup(), *stopped.application, getKernel().getProgram().builtIns));
    return stopped;
}

// The app that shows a failure to load runs with the plugins of the engine alone.
void Player::failLoad(App& app, const std::exception& error) {
    core::Log::error("The app could not be loaded: {}", error.what());
    app.failed = true;
    app.application = std::make_unique<core::FailedApplication>(std::string("The app could not be loaded. ") + error.what());
    app.plugins.emplace(core::Engine::createPlugins(getEngineSetup(), *app.application, getKernel().getProgram().builtIns));
}

// A graphics API that the command line or the web page names wrongly fails the app with the reason on its error screen, which opens through the order of the app.
std::vector<gpu::Api> Player::resolveGraphicsApis(std::string_view requested, std::span<const gpu::Api> configured) {
    try {
        return GraphicsApiOrder::resolve(requested, configured);
    } catch (const std::invalid_argument& error) {
        failLoad(pending, error);
        return GraphicsApiOrder::resolve({}, configured);
    }
}

// The web plays every package under an overlay, which the page edits file by file, and so does an app that a development server sends files to. A protected release plays as it ships, since no file of it is ever replaced.
std::shared_ptr<io::Package> Player::withOverlay(std::shared_ptr<io::Package> source) const {
    const DevelopmentSession* session = launches.getDevelopmentSession();
    const bool overlaid = allowed.overlaysEveryPackage || (session != nullptr && session->hasServer());
    if (!overlaid || std::dynamic_pointer_cast<io::OverlayPackage>(source) || std::dynamic_pointer_cast<content::ReleasePackage>(source)) {
        return source;
    }

    return std::make_shared<io::OverlayPackage>(std::move(source));
}

void Player::initialize() {
    Player& runtime = getCurrent();
    runtime.desktop.watchWindow();
    // The window shows the launch color of the app until the app draws into it, and a transparent window keeps the desktop showing through.
    const core::AppConfig& config = runtime.pending.config;
    if (!config.window.transparent) {
        runtime.desktop.setWindowBackground(config.splash.background);
    }

    runtime.initialized = true;
    runtime.waiting = true;
    runtime.launchWhenReady();
}

// A lost device gives way at every frame, before the device answers whether it takes the frame, since the frames in flight on a context that the platform lost and restored never end. An app that waits for the next device plays no frame.
void Player::frame(double seconds, std::uint64_t refreshTime) {
    Player& runtime = getCurrent();
    runtime.replaceLostDevice();
    if (runtime.reported.isPaused() || runtime.recovering) {
        return;
    }

    if (runtime.waiting) {
        runtime.launchWhenReady();
    }

    // No plugin pumps the development session between two apps, so the player keeps its connection going until the next app starts.
    if (runtime.engine == nullptr) {
        if (DevelopmentSession* session = runtime.launches.getDevelopmentSession()) {
            session->pump();
        }

        return;
    }

    runtime.frameHeld = !runtime.engine->getGraphics().getGpu().canTakeFrame();
    if (runtime.frameHeld) {
        runtime.heldSeconds += seconds;
        return;
    }

    runtime.play(std::exchange(runtime.heldSeconds, 0.0) + seconds, refreshTime);
    if (!runtime.engine->isRunning()) {
        if (runtime.launches.isLaunched()) {
            runtime.returnToLauncher();
            return;
        }

        runtime.appWindow.closeWindow();
        return;
    }

    Process::getCurrent().getEmbedding().report(core::EmbeddingClient::ReportKind::FrameFinished);

    // Every platform reads the events of the next frame after this one returns, so the frame ends with the wait of the presenter, which the presenter of the engine spends until the displays can take another frame, and that input reaches the screen as soon as they allow. A presenter that fails waits no more, and its failure reaches the app as an error of the frame.
    runtime.waitBeforeInput();

    // A restart or a launch happens between frames, where no engine code is on the stack.
    if (runtime.engine->isRestartRequested()) {
        runtime.restartApp();
    } else if (const std::optional<core::Engine::Launch>& request = runtime.engine->getLaunchRequest()) {
        runtime.launchPackage(*request);
    }
}

// The events that wait run before the frame, and the frame decides whether another app takes over.
void Player::play(double seconds, std::uint64_t refreshTime) {
    desktop.updateWindow();

    Process& process = Process::getCurrent();
    if (const std::optional<Event::MemoryLevel> level = process.getSystemState().getMemoryWarning().take()) {
        engine->handleEvent({.type = Event::Type::LowMemory, .memoryLevel = *level});
    }

    for (const Event& event : process.takePostedEvents()) {
        deliver(event);
    }

    for (int press = process.takeBackPresses(); press > 0 && engine->isRunning(); --press) {
        pressBack();
    }

    endSplashScreenWhenDue();
    engine->getClock().setRefreshTime(refreshTime);
    engine->frame(seconds);
    played = true;
    if (engine->isDrawing()) {
        shown = shown || engine->isFrameComplete();
        graphics->recordFrame(std::chrono::steady_clock::now());
    }
}

// The session scans the package folder it is given or connects to the development server whose address the launch gave, and the reporter of the platform, such as the page, hears what every batch of changes did, as the web editor shows it.
void Player::enableDevelopment(std::optional<std::filesystem::path> folder, std::string server) {
    auto session = std::make_unique<DevelopmentSession>(getKernel(), Process::getCurrent().getConsoleRelay(), getKernel().getProgram().framesHalt, std::move(folder), std::move(server));
    if (allowed.reportReloaded) {
        session->addReporter(allowed.reportReloaded);
    }

    launches.setDevelopmentSession(std::move(session));
}

// The app that launches keeps its package and what it started with for its return, and the launched app opens like any package, in development with a session of its own when it names a development server, and with the error screen when it cannot open.
void Player::launchPackage(const core::Engine::Launch& request) {
    launches.push(package, request, engine->getOfferedShaders());

    if (!request.developmentServer.empty()) {
        enableDevelopment(std::nullopt, request.developmentServer);
    }

    // A launcher that downloaded the package names the address it came from, which names the app whose `haylen.json` names no identifier.
    replace(load([path = request.package, address = request.address] { return std::shared_ptr<io::Package>(io::Package::open(path, address)); }));
}

// The session of the launched app lasts until its engine closed, since the plugins of that engine hold it.
void Player::returnToLauncher() {
    LaunchStack::Return launcher = launches.pop();
    replace(load([opened = std::move(launcher.package)] { return opened; }));
}

void Player::waitBeforeInput() {
    const std::uint64_t next = engine->getFrames().getMarker().frame + 1;
    try {
        engine->getFrameComposer().getPresenter().beforeInputSample(next);
    } catch (const std::exception& error) {
        engine->reportError(error);
    }
}

// The launch screen of the platform stays until the app drew its first complete frame and the splash of haylen.json lasted its duration since the launch. It ends as the next frame starts, which leaves the GPU a whole frame to present the complete one, so a window that shows at that moment never shows the frame before it. The frames of an app without a window are complete and draw nothing, so the launch screen stays for the window that joins the app later.
void Player::endSplashScreenWhenDue() {
    if (splashEnded || !shown || !engine->isFrameComplete()) {
        return;
    }

    const core::AppConfig::Splash& splash = engine->getConfig().splash;
    if (std::chrono::steady_clock::now() - launched < std::chrono::duration<float>(splash.duration)) {
        return;
    }

    splashEnded = true;
    appWindow.endSplashScreen(splash.fadeOut);
}

bool Player::isBackToSystem() {
    const Player* current = Process::getCurrent().getPlayer();
    if (current == nullptr) {
        return true;
    }

    if (current->launches.isLaunched()) {
        return false;
    }

    if (current->engine == nullptr) {
        return true;
    }

    return current->played && !current->engine->isBackCaptured();
}

core::Engine* Player::getEngine() noexcept {
    const Player* current = Process::getCurrent().getPlayer();
    return current != nullptr ? current->engine.get() : nullptr;
}

gpu::Device* Player::getGpuDevice() noexcept {
    const Player* current = Process::getCurrent().getPlayer();
    if (current == nullptr || current->engine == nullptr) {
        return nullptr;
    }

    return &current->engine->getGraphics().getGpu();
}

bool Player::isDrawing() noexcept {
    const Player* current = Process::getCurrent().getPlayer();
    return current != nullptr && current->engine != nullptr && !current->frameHeld && current->engine->isDrawing();
}

void Player::requestRedraw() noexcept {
    const Player* current = Process::getCurrent().getPlayer();
    if (current != nullptr && current->engine != nullptr) {
        current->engine->requestRedraw();
    }
}

// The back button leaves the app from its root screen, which on the Apple TV means the system takes the press, and goes back inside the app everywhere else. The release goes where its press went.
Player::Back Player::routeBack(bool pressed) {
    Player& runtime = getCurrent();
    if (pressed) {
        runtime.backTaken = !isBackToSystem();
    }

    return runtime.backTaken ? Back::App : Back::System;
}

void Player::cleanup() {
    Process& process = Process::getCurrent();
    getCurrent().close();
    process.setPlayer(nullptr);
}

void Player::launch() {
    App app = std::exchange(pending, {});
    playing = app.playing;

    if (DevelopmentSession* session = launches.getDevelopmentSession()) {
        session->setOverlay(std::dynamic_pointer_cast<io::OverlayPackage>(app.package));
    }

    // An engine that starts without a window starts for the oldest hold that keeps it, and one with a window for the reason of the runtime.
    launchReason = reported.isWindowAttached() ? std::string(Process::getCurrent().getWindowLaunchReason()) : getKernel().getEngineHolds().getReason();

    try {
        if (!launchProcess(core::Kernel::Phase::Ready)) {
            appWindow.closeWindow();
            return;
        }

        // The packages of 3D join the package here alone, so what a restart keeps holds the files of the app and nothing else, and files that a page wrote since the last start count.
        const gpu::Api api = openedDevice->getApi();
        std::shared_ptr<io::Package> mounted = app.package;
        if (app.playing && !app.failed) {
            mounted = launches.mountShaders(std::move(app.package), api);
        } else if (!app.playing) {
            // The page of a web editor waits for its first project here, whose shaders of 3D then need not wait for their index.
            PageShaders::prepare(api);
        }

        engine = std::make_unique<core::Engine>(getEngineSetup(), std::move(openedDevice), std::move(mounted), std::move(app.config), std::move(app.application), std::move(*app.plugins));
        played = false;
        shown = false;
        frameHeld = false;
        heldSeconds = 0.0;
    } catch (const std::exception& error) {
        // Without an engine there is no error screen, so the failure goes to the log and the page.
        core::Log::error("The engine could not start: {}", core::ExceptionText::describe(error));
        reportFailedStart(core::ExceptionText::describe(error));
    }

    if (engine == nullptr) {
        leaveFailedStart();
        return;
    }

    engine->start();

    for (const Event& event : reported.getReplay()) {
        engine->handleEvent(event);
    }

    if (playing) {
        Process::getCurrent().getEmbedding().report(core::EmbeddingClient::ReportKind::Started);
    }
}

// An app whose engine could not start returns to the app that launched it. The app that runs first closes its desktop window, while the web runtime waits for the next package.
void Player::leaveFailedStart() {
    if (launches.isLaunched()) {
        returnToLauncher();
        return;
    }

    closeAfterFailure();
}

// A GPU on which no graphics API starts for the next app ends the app with the reason.
void Player::launchWhenReady() {
    try {
        if (!openGpuDevice()) {
            return;
        }
    } catch (const std::exception& error) {
        waiting = false;
        const std::string reason = core::ExceptionText::describe(error);
        core::Log::error("{}", reason);
        reportFailedStart(reason);
        closeAfterFailure();
        return;
    }

    waiting = false;
    launch();
}

void Player::close() noexcept {
    if (engine == nullptr) {
        return;
    }

    Process::getCurrent().setExitStatus(engine->getExitStatus());
    engine.reset();
    recovering = false;
    missed.clear();
    heldInput.clear();

    if (playing) {
        Process::getCurrent().getEmbedding().report(core::EmbeddingClient::ReportKind::Stopped);
    }
}

// The typing of the plain keyboard reaches the app as the key and character events a physical keyboard would send.
void Player::deliver(const Event& event) {
    const bool heard = reported.record(event);
    if (engine == nullptr || !heard) {
        return;
    }

    if (recovering) {
        keepMissed(event);
        return;
    }

    hand(event);
}

// An app that waits for a GPU device hears the news of the system and of the window once the next one took its place, besides a quit, which it could not answer. The picture stands still meanwhile, so what the player presses and types over it goes nowhere, and the plain keyboard only keeps up with the text of its field.
void Player::keepMissed(const Event& event) {
    if (event.isInput()) {
        if (event.type == Event::Type::TextEdited && event.textEdit.field == TextInput::kKeyboardField) {
            static_cast<void>(appWindow.translateKeyboard(event));
        }

        return;
    }

    if (event.type == Event::Type::QuitRequested) {
        appWindow.closeWindow();
    }

    if (isLatestAlone(event.type)) {
        std::erase_if(missed, [&event](const Event& earlier) { return earlier.type == event.type && earlier.output == event.output; });
    }

    missed.push_back(event);
}

// The app reads the state that these events tell of as it hears them, so only the last of several counts.
bool Player::isLatestAlone(Event::Type type) noexcept {
    switch (type) {
    case Event::Type::Resized:
    case Event::Type::WindowMoved:
    case Event::Type::KeyboardChanged:
    case Event::Type::DisplaysChanged:
    case Event::Type::OutputChanged:
    case Event::Type::NetworkChanged:
        return true;
    default:
        return false;
    }
}

void Player::hand(const Event& event) {
    heldInput.follow(event);

    // The swapchain follows the drawable of the window before the app hears that it changed.
    if (event.type == Event::Type::Resized && event.output == 0) {
        followSurface();
    }

    const bool typed = event.type == Event::Type::TextEdited || event.type == Event::Type::TextAction;
    if (!typed || event.textEdit.field != TextInput::kKeyboardField) {
        engine->handleEvent(event);
        return;
    }

    for (const Event& key : appWindow.translateKeyboard(event)) {
        engine->handleEvent(key);
    }
}

// The package of the last playing app stays around, so a restart after a stop brings that app back. The pause of a page ends with the app that it paused, so the frames go on while the next app waits for its GPU device.
void Player::replace(App app) {
    close();
    static_cast<void>(reported.setPaused(false));

    if (app.playing) {
        package = app.package;
        reopen = app.reopen;
    }

    pending = std::move(app);

    // Before the window opens, which on the web waits for the GPU device, the new app simply replaces the one waiting to start. Once it opened, the new app starts as soon as the platform can create its GPU device, which WebGPU hands over a few frames later in browsers, also after an app whose engine could not start, which the web page replaces this way.
    if (initialized) {
        appWindow.setTitle(pending.config.window.title);
        waiting = true;
        launchWhenReady();
    }
}

} // namespace haylen::platform
