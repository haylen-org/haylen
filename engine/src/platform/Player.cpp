#include "platform/Player.hpp"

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
#include "haylen/assets/Manager.hpp"
#include "haylen/content/Bootstrap.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EngineHolds.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/DeviceOptions.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/LinksClient.hpp"
#include "haylen/platform/NativeCallsClient.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "haylen/platform/native/NativeApi.hpp"
#include "haylen/platform/native/NativeLibraries.hpp"
#include "io/OverlayPackage.hpp"
#include "platform/ContractDesktop.hpp"
#include "platform/ContractDisplays.hpp"
#include "platform/ContractOutputs.hpp"
#include "platform/EnginePlatform.hpp"
#include "platform/GraphicsApiOrder.hpp"
#include "platform/LaunchOptions.hpp"
#include "platform/MemoryWarning.hpp"
#include "platform/Process.hpp"
#include "platform/RuntimeServices.hpp"
#include "platform/SdkShaders.hpp"
#include "platform/Services.hpp"
#include "platform/SystemStateService.hpp"

namespace haylen::platform {

Player::Player(std::unique_ptr<NativeHost> nativeHost, const Options& options) : host(std::move(nativeHost)), allowed(options), desktop(RuntimeServices::find<DesktopClient>(getKernel())), window(RuntimeServices::require<WindowClient>(getKernel())) {}

const Player::Options& Player::getOptions() noexcept {
    return getCurrent().allowed;
}

int Player::getExitStatus() noexcept {
    return getProcess().exitStatus;
}

// A player that fails to start leaves the services of the platform as it found them, so the process ends without a player to clean up.
void Player::create(int argc, char* argv[], std::unique_ptr<NativeHost> nativeHost, const Options& options) {
    Services::initialize();
    try {
        prepare(argc, argv, std::move(nativeHost), options);
    } catch (...) {
        getProcess().current.reset();
        Services::shutdown();
        throw;
    }
}

void Player::prepare(int argc, char* argv[], std::unique_ptr<NativeHost> nativeHost, const Options& options) {
    Process& process = getProcess();
    process.current = std::make_unique<Player>(std::move(nativeHost), options);
    Player& runtime = *process.current;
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
        NativeLibraries::addSearchFolder(folder);
    }

    runtime.host->setLaunchArguments(std::move(launchOptions.arguments));

    if (launchOptions.development) {
        // A player that a development server feeds takes the saved files from the server alone, so a save never reloads twice.
        std::error_code error;
        const bool watched = launchOptions.developmentServer.empty() && !launchOptions.package.empty() && std::filesystem::is_directory(launchOptions.package, error);
        runtime.enableDevelopment(watched ? std::optional<std::filesystem::path>(launchOptions.package) : std::nullopt, launchOptions.developmentServer);
    }

    // clang-format off
    runtime.pending = runtime.load([&launchOptions] {
        return launchOptions.package.empty() ? Services::openBundledPackage() : SdkShaders::mount(io::Package::open(launchOptions.package), SdkShaders::find());
    });
    // clang-format on
    runtime.package = runtime.pending.package;

    // A link that launched the process reaches the instance that runs already, or this app once it starts, which takes the links of later processes from then on.
    const std::string& identifier = runtime.pending.config.identifier;
    const auto links = RuntimeServices::find<LinksClient>(getKernel());
    if (!launchOptions.link.empty()) {
        if (links.forward(identifier, launchOptions.link)) {
            process.launchForwarded = true;
            return;
        }

        SystemStateService::reportLink(std::move(launchOptions.link));
    }

    if (links.isPresent()) {
        links.listen(identifier);
    }

    // The window opens with its desktop options already in effect, so a frameless window never shows a title bar for its first frame. Whether it can be transparent lasts for the whole run.
    const core::AppConfig::Window& window = runtime.pending.config.window;
    runtime.openingSize = {static_cast<float>(window.width), static_cast<float>(window.height)};
    runtime.graphics.emplace(runtime.resolveGraphicsApis(launchOptions.graphicsApi, window.graphicsApis));
    runtime.host->prepare({.transparent = window.transparent, .resizable = window.resizable, .decorated = window.decorated, .alwaysOnTop = window.alwaysOnTop, .shownInTaskbar = window.showInTaskbar}, window.focusable);
}

bool Player::isLaunchForwarded() noexcept {
    return getProcess().launchForwarded;
}

const core::AppConfig& Player::getOpeningConfig() noexcept {
    return getCurrent().pending.config;
}

math::Vec2 Player::getOpeningSize() noexcept {
    return getCurrent().openingSize;
}

std::optional<math::Rect> Player::getOpeningFrame() {
    const core::AppConfig::Window& window = getCurrent().pending.config.window;
    if (!window.position || !getCurrent().desktop.isPresent()) {
        return std::nullopt;
    }

    const std::vector<Display> displays = ContractDisplays::read(RuntimeServices::require<SystemDisplaysClient>(getCurrent().host->getKernel()));
    return window.position->resolve(displays, {static_cast<float>(window.width), static_cast<float>(window.height)});
}

void Player::restart(std::shared_ptr<io::Package> source) {
    restart([&source] { return std::move(source); });
}

void Player::restart(const std::function<std::shared_ptr<io::Package>()>& open) {
    Player& runtime = getCurrent();
    runtime.replace(runtime.load(open));
}

void Player::restart() {
    restart(getCurrent().package);
}

void Player::stage(std::shared_ptr<io::Package> source) {
    stop();
    getCurrent().package = std::move(source);
}

DevelopmentSession* Player::getDevelopmentSession() noexcept {
    return getCurrent().host->getDevelopmentSession();
}

io::OverlayPackage& Player::getOverlay() {
    auto* overlay = dynamic_cast<io::OverlayPackage*>(getCurrent().package.get());
    if (overlay == nullptr) {
        throw std::runtime_error("The app plays a protected release, whose files a page never edits.");
    }

    return *overlay;
}

void Player::stop() {
    Player& runtime = getCurrent();
    App stopped{.package = std::make_shared<io::MemoryPackage>("stopped"), .config = {}, .application = std::make_unique<StoppedApplication>(), .plugins = std::nullopt, .playing = false};
    stopped.plugins.emplace(core::Engine::createPlugins(*runtime.host, *stopped.application));
    runtime.replace(std::move(stopped));
}

// Debug builds turn on the validation of the graphics API.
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
    const gpu::DeviceOptions options{.validation = validation, .lowPower = getOpeningConfig().window.lowPowerGpu};
    runtime.openedDevice = runtime.graphics->open(runtime.window, options);
    return runtime.openedDevice != nullptr;
}

std::unique_ptr<gpu::Device> Player::takeGpuDevice() noexcept {
    return std::move(getCurrent().openedDevice);
}

// A device that stopped working, after a reset of the GPU, the removal of the adapter or a lost context, gives way to a new one, on which the app starts again once the window prepared it.
void Player::replaceLostDevice() {
    if (engine == nullptr || !engine->getGraphics().getGpu().isLost()) {
        return;
    }

    if (const std::optional<std::string> failure = graphics->recordLoss()) {
        fail(*failure);
        return;
    }

    if (window.isContextLost()) {
        core::Log::info("The window lost the context of its graphics API, such as a canvas whose WebGL2 context the browser took, so the app starts again once the context comes back.");
    }

    restart();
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

void Player::end() {
    getCurrent().host->closeWindow();
}

void Player::reportFailure(const core::Json& report) {
    EnginePlatform::reportToNativeParts(RuntimeServices::find<NativeCallsClient>(getKernel()), report);
}

void Player::fail(std::string_view reason) {
    Player& runtime = getCurrent();
    runtime.close();
    core::Log::error("{}", reason);
    reportFailure(core::AppError(std::string(reason)).toJson());
    if (runtime.allowed.keepsWindowAfterFailure) {
        return;
    }

    getProcess().exitStatus = 1;
    runtime.host->closeWindow();
}

// A page that pauses an app in a hidden tab, or resumes it there, changes nothing the app hears until the tab shows again.
void Player::setPaused(bool value) {
    Player& runtime = getCurrent();
    if (runtime.engine == nullptr) {
        return;
    }

    if (const std::optional<Event> event = runtime.reported.setPaused(value)) {
        runtime.engine->handleEvent(*event);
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

    if (const std::unique_ptr<Player>& current = getProcess().current) {
        current->deliver(event);
    }
}

bool Player::isHalted() noexcept {
    const std::unique_ptr<Player>& current = getProcess().current;
    if (current == nullptr) {
        return false;
    }

    const DevelopmentSession* session = current->host->getDevelopmentSession();
    return session != nullptr && session->isHalted();
}

void Player::postEvent(Event event) {
    Process& process = getProcess();
    const std::scoped_lock lock(process.postedMutex);
    process.posted.push_back(std::move(event));
}

std::vector<Event> Player::takePostedEvents() {
    Process& process = getProcess();
    const std::scoped_lock lock(process.postedMutex);
    return std::exchange(process.posted, {});
}

void Player::postBack() {
    Process& process = getProcess();
    const std::scoped_lock lock(process.postedMutex);
    ++process.backPresses;
}

int Player::takeBackPresses() {
    Process& process = getProcess();
    const std::scoped_lock lock(process.postedMutex);
    return std::exchange(process.backPresses, 0);
}

// Back reaches the app as escape, a launched app included, which leaves only through the hold of the player.
void Player::pressBack() {
    deliver({.type = Event::Type::KeyDown, .key = input::Key::Escape, .fromBackButton = true});
    deliver({.type = Event::Type::KeyUp, .key = input::Key::Escape, .fromBackButton = true});
}

void Player::setRuntime(std::unique_ptr<core::Plugin> plugin) {
    getProcess().runtime = std::move(plugin);
}

core::Kernel& Player::getKernel() noexcept {
    return getProcess().kernel;
}

// The plugins of the process are those of the executable, which the first phase configures. A plugin that ends the process leaves its status for the exit of the process, and a plugin that cannot start ends it with the status 1, with its failure in the log and on the page, since no app runs without the plugins of its process.
bool Player::launchProcess(core::Kernel::Phase phase) {
    Process& process = getProcess();
    if (process.processEnded) {
        return false;
    }

    core::Kernel& kernel = process.kernel;
    try {
        if (kernel.getScope() == nullptr) {
            core::PluginSet set(kernel);
            set.addBuiltIn(std::move(process.runtime));
            core::Application::configureProcess(set);
            kernel.configure(std::move(set));
        }

        kernel.launch(phase);
    } catch (const std::exception& error) {
        const std::string reason = std::format("The plugins of the process could not start. {}", error.what());
        core::Log::error("{}", reason);
        reportFailure(core::AppError(reason).toJson());
        process.exitStatus = 1;
        process.processEnded = true;
        return false;
    }

    const std::optional<core::Kernel::Exit>& exit = kernel.getExit();
    if (!exit) {
        return true;
    }

    process.exitStatus = exit->status;
    process.processEnded = true;
    return false;
}

void Player::shutdownProcess() noexcept {
    getProcess().kernel.shutdown();
}

Player::Process& Player::getProcess() noexcept {
    static Process& process = *new Process();
    return process;
}

Player& Player::getCurrent() noexcept {
    return *getProcess().current;
}

// Creates the application with the plugins of its engine and reads the package configuration with the sections that those plugins read, turning any failure into an app that shows the error. A package that opened stays with the failed app, so a restart tries it again, and an app in development restarts as soon as its files change.
Player::App Player::load(const std::function<std::shared_ptr<io::Package>()>& open) {
    App app;
    try {
        app.package = withOverlay(open());
        app.application = core::Application::create();
        const core::AppConfig::EnginePlugins enginePlugins = core::AppConfig::readEnginePlugins(*app.package);
        app.plugins.emplace(core::Engine::createPlugins(*host, *app.application, enginePlugins));
        app.plugins->check(core::PluginDefinition::Scope::Engine);
        app.config = core::AppConfig::fromPackage(*app.package, app.plugins->getConfigSections());
        app.application->configure(app.config);
    } catch (const std::exception& error) {
        if (app.package == nullptr) {
            app.package = withOverlay(std::make_shared<io::MemoryPackage>("missing"));
        }

        app.config = {};
        failLoad(app, error);
    }

    return app;
}

// The app that shows a failure to load runs with the plugins of the engine alone.
void Player::failLoad(App& app, const std::exception& error) {
    core::Log::error("The app could not be loaded: {}", error.what());
    app.application = std::make_unique<FailedApplication>(std::string("The app could not be loaded. ") + error.what());
    app.plugins.emplace(core::Engine::createPlugins(*host, *app.application));
}

// A graphics API that the command line or the web page names wrongly fails the app with the reason on its error screen, which opens through the order of the app.
std::vector<gpu::Device::Api> Player::resolveGraphicsApis(std::string_view requested, std::span<const gpu::Device::Api> configured) {
    try {
        return GraphicsApiOrder::resolve(requested, configured);
    } catch (const std::invalid_argument& error) {
        failLoad(pending, error);
        return GraphicsApiOrder::resolve({}, configured);
    }
}

// The web plays every package under an overlay, which the page edits file by file, and so does an app that a development server sends files to. A protected release plays as it ships, since no file of it is ever replaced.
std::shared_ptr<io::Package> Player::withOverlay(std::shared_ptr<io::Package> source) const {
    const DevelopmentSession* session = host->getDevelopmentSession();
    const bool overlaid = allowed.overlaysEveryPackage || (session != nullptr && session->isConnected());
    if (!overlaid || std::dynamic_pointer_cast<io::OverlayPackage>(source) || std::dynamic_pointer_cast<content::ReleasePackage>(source)) {
        return source;
    }

    return std::make_shared<io::OverlayPackage>(std::move(source));
}

// Native libraries open windows of their own over the window of the app, which exists from here on.
void Player::initialize() {
    Player& runtime = getCurrent();
    runtime.desktop.watchWindow();
    NativeApi::setWindow(ContractDesktop::read(runtime.desktop.getNativeWindow()));
    // The window shows the launch color of the app until the app draws into it, and a transparent window keeps the desktop showing through.
    const core::AppConfig& config = runtime.pending.config;
    if (!config.window.transparent) {
        runtime.desktop.setWindowBackground(config.splash.background);
    }

    runtime.initialized = true;
    runtime.waiting = true;
    runtime.launchWhenReady();
}

// A lost device gives way at every frame, before the device answers whether it takes the frame, since the frames in flight on a context that the platform lost and restored never end.
void Player::frame(double seconds) {
    Player& runtime = getCurrent();
    runtime.replaceLostDevice();
    if (runtime.reported.isPaused()) {
        return;
    }

    if (runtime.waiting) {
        runtime.launchWhenReady();
    }

    // No plugin pumps the development session between two apps, so the player keeps its connection going until the next app starts.
    if (runtime.engine == nullptr) {
        if (DevelopmentSession* session = runtime.host->getDevelopmentSession()) {
            session->pump();
        }

        return;
    }

    runtime.frameHeld = !runtime.engine->getGraphics().getGpu().canTakeFrame();
    if (runtime.frameHeld) {
        runtime.heldSeconds += seconds;
        return;
    }

    runtime.play(std::exchange(runtime.heldSeconds, 0.0) + seconds);
    if (!runtime.engine->isRunning()) {
        if (!runtime.launchers.empty()) {
            runtime.returnToLauncher();
            return;
        }

        runtime.host->closeWindow();
        return;
    }

    platform::Process::getEmbedding().report(core::EmbeddingClient::ReportKind::FrameFinished);

    // Every platform reads the events of the next frame after this one returns, so the frame ends once the displays can take another frame, and that input reaches the screen as soon as they allow.
    runtime.engine->getGraphics().getGpu().waitForDisplay();

    // A restart or a launch happens between frames, where no engine code is on the stack.
    if (runtime.engine->isRestartRequested()) {
        restart();
    } else if (const std::optional<core::Engine::Launch>& request = runtime.engine->getLaunchRequest()) {
        runtime.launchPackage(*request);
    }
}

// The events that wait run before the frame, and the frame decides whether another app takes over.
void Player::play(double seconds) {
    desktop.updateWindow();

    if (const std::optional<Event::MemoryLevel> level = MemoryWarning::take()) {
        engine->handleEvent({.type = Event::Type::LowMemory, .memoryLevel = *level});
    }

    for (const Event& event : takePostedEvents()) {
        deliver(event);
    }

    for (int press = takeBackPresses(); press > 0 && engine->isRunning(); --press) {
        pressBack();
    }

    endSplashScreenWhenDue();
    engine->frame(seconds);
    played = true;
}

// The page hears what every batch of a development server did, as the web editor shows it.
void Player::enableDevelopment(std::optional<std::filesystem::path> folder, std::string server) {
    host->enableDevelopment(std::move(folder), std::move(server));
    host->developmentEnabled(*host->getDevelopmentSession());
}

// The app that launches keeps its package, its development session and its native access for its return, and the launched app opens like any package, in development with a session of its own when it names a development server, with native access only when both apps have it, and with the error screen when it cannot open.
void Player::launchPackage(const core::Engine::Launch& request) {
    const std::span<const std::string> arguments = host->getLaunchArguments();
    launchers.push_back({.package = package, .development = host->exchangeDevelopmentSession(nullptr), .nativeAccess = host->hasNativeAccess(), .arguments = {arguments.begin(), arguments.end()}, .returnOverlay = host->getReturnOverlayStyle()});
    host->setLaunched(true);
    host->setReturnOverlayStyle(request.returnOverlay);
    host->setLaunchArguments({});
    host->setNativeAccess(host->hasNativeAccess() && request.nativeAccess);

    if (!request.developmentServer.empty()) {
        enableDevelopment(std::nullopt, request.developmentServer);
    }

    // A launcher that downloaded the package names the address it came from, which names the app whose `haylen.json` names no identifier.
    replace(load([&request] { return std::shared_ptr<io::Package>(io::Package::open(request.package, request.address)); }));
}

// The session of the launched app lasts until its engine closed, since the plugins of that engine hold it.
void Player::returnToLauncher() {
    Launcher launcher = std::move(launchers.back());
    launchers.pop_back();
    host->setLaunched(!launchers.empty());
    host->setReturnOverlayStyle(launcher.returnOverlay);
    host->setNativeAccess(launcher.nativeAccess);
    host->setLaunchArguments(std::move(launcher.arguments));
    const std::unique_ptr<DevelopmentSession> ended = host->exchangeDevelopmentSession(std::move(launcher.development));
    replace(load([&launcher] { return std::move(launcher.package); }));
}

// The launch screen of the platform stays until the app drew its first complete frame and the splash of haylen.json lasted its duration since the launch. It ends as the next frame starts, which leaves the GPU a whole frame to present the complete one, so a window that shows at that moment never shows the frame before it.
void Player::endSplashScreenWhenDue() {
    if (splashEnded || !engine->isFrameComplete()) {
        return;
    }

    const core::AppConfig::Splash& splash = engine->getConfig().splash;
    if (std::chrono::steady_clock::now() - launched < std::chrono::duration<float>(splash.duration)) {
        return;
    }

    splashEnded = true;
    host->endSplashScreen(splash.fadeOut);
}

bool Player::isBackToSystem() {
    const std::unique_ptr<Player>& current = getProcess().current;
    if (current == nullptr) {
        return true;
    }

    if (current->host->isLaunched()) {
        return false;
    }

    if (current->engine == nullptr) {
        return true;
    }

    return current->played && !current->engine->isBackCaptured();
}

core::Engine* Player::getEngine() noexcept {
    const std::unique_ptr<Player>& current = getProcess().current;
    return current != nullptr ? current->engine.get() : nullptr;
}

gpu::Device* Player::getGpuDevice() noexcept {
    const std::unique_ptr<Player>& current = getProcess().current;
    if (current == nullptr || current->engine == nullptr) {
        return nullptr;
    }

    return &current->engine->getGraphics().getGpu();
}

bool Player::isDrawing() noexcept {
    const std::unique_ptr<Player>& current = getProcess().current;
    return current != nullptr && current->engine != nullptr && !current->frameHeld && current->engine->isDrawing();
}

void Player::requestRedraw() noexcept {
    const std::unique_ptr<Player>& current = getProcess().current;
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
    getCurrent().close();
    getProcess().current.reset();
    Services::shutdown();
}

void Player::launch() {
    App app = std::exchange(pending, {});
    playing = app.playing;
    (void)reported.setPaused(false);

    if (DevelopmentSession* session = host->getDevelopmentSession()) {
        session->setOverlay(std::dynamic_pointer_cast<io::OverlayPackage>(app.package));
    }

    // An engine that starts without a window starts for the oldest hold that keeps it.
    host->setLaunchReason(reported.isWindowAttached() ? std::string(Host::kWindowLaunchReason) : getKernel().getEngineHolds().getReason());

    try {
        if (!launchProcess(core::Kernel::Phase::Ready)) {
            host->closeWindow();
            return;
        }

        engine = std::make_unique<core::Engine>(*host, std::move(app.package), std::move(app.config), std::move(app.application), std::move(*app.plugins));
        played = false;
        frameHeld = false;
        heldSeconds = 0.0;
    } catch (const std::exception& error) {
        // Without an engine there is no error screen, so the failure goes to the log and the page.
        core::Log::error("The engine could not start: {}", error.what());
        core::Json report = core::AppError(error.what()).toJson();
        report["phase"] = "startup";
        reportFailure(report);
        platform::Process::getEmbedding().report(core::EmbeddingClient::ReportKind::StartFailed, report.dump());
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
        platform::Process::getEmbedding().report(core::EmbeddingClient::ReportKind::Started);
    }
}

// An app whose engine could not start returns to the app that launched it. The app that runs first closes its desktop window, while the web runtime waits for the next package.
void Player::leaveFailedStart() {
    if (!launchers.empty()) {
        returnToLauncher();
        return;
    }

    if (allowed.keepsWindowAfterFailure) {
        return;
    }

    getProcess().exitStatus = 1;
    host->closeWindow();
}

// A GPU on which no graphics API starts for the next app ends the app with the reason.
void Player::launchWhenReady() {
    try {
        if (!openGpuDevice()) {
            return;
        }
    } catch (const std::exception& error) {
        fail(error.what());
        return;
    }

    waiting = false;
    launch();
}

void Player::close() noexcept {
    if (engine == nullptr) {
        return;
    }

    getProcess().exitStatus = engine->getExitStatus();
    engine.reset();

    if (playing) {
        platform::Process::getEmbedding().report(core::EmbeddingClient::ReportKind::Stopped);
    }
}

// The typing of the plain keyboard reaches the app as the key and character events a physical keyboard would send.
void Player::deliver(const Event& event) {
    const bool heard = reported.record(event);
    if (engine == nullptr || !heard) {
        return;
    }

    // The swapchain follows the drawable of the window before the app hears that it changed.
    if (event.type == Event::Type::Resized && event.output == 0) {
        followSurface();
    }

    const bool typed = event.type == Event::Type::TextEdited || event.type == Event::Type::TextAction;
    if (!typed || event.textEdit.field != TextInput::kKeyboardField) {
        engine->handleEvent(event);
        return;
    }

    for (const Event& key : host->translateKeyboard(event)) {
        engine->handleEvent(key);
    }
}

// The package of the last playing app stays around, so a restart after a stop brings that app back.
void Player::replace(App app) {
    close();

    if (app.playing) {
        package = app.package;
    }

    pending = std::move(app);

    // Before the window opens, which on the web waits for the GPU device, the new app simply replaces the one waiting to start. Once it opened, the new app starts as soon as the platform can create its GPU device, which WebGPU hands over a few frames later in browsers, also after an app whose engine could not start, which the web page replaces this way.
    if (initialized) {
        host->setTitle(pending.config.window.title);
        waiting = true;
        launchWhenReady();
    }
}

} // namespace haylen::platform
