#include "support/EngineFixture.hpp"

#include <format>
#include <stdexcept>

#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/plugins/Graphics3DPlugin.hpp"
#include "io/OverlayPackage.hpp"
#include "platform/SdkShaders.hpp"
#include "support/EventLoop.hpp"
#include "support/TestApplication.hpp"
#include "support/TestFiles.hpp"
#include "support/TestShaders.hpp"

namespace haylen::test {

EngineFixture::EngineFixture(std::map<std::string, std::string> files, std::unique_ptr<core::Application> application) : EngineFixture(std::move(files), std::move(application), Options{}) {}

// The default application of the core fixture runs no code, so a test drives the engine from C++.
EngineFixture::EngineFixture(std::map<std::string, std::string> files, std::unique_ptr<core::Application> application, Options options) : EngineFixture(std::move(files), std::move(application), std::move(options), [] { return std::make_unique<TestApplication>(nullptr); }) {}

EngineFixture::EngineFixture(std::map<std::string, std::string> files, std::unique_ptr<core::Application> application, Options options, ApplicationMaker maker) : headlessHost(directory.getPath() / "data"), makeApplication(std::move(maker)) {
    if (options.development || !options.developmentServer.empty()) {
        headlessHost.enableDevelopment(std::nullopt, options.developmentServer);
    }

    headlessHost.setAudioOutput(options.audioOutput);
    if (options.gpuDevice) {
        headlessHost.setGpuDeviceMaker(std::move(options.gpuDevice));
    }

    // The plugins of the process start before the first engine, the plugin of the headless runtime first, as they do in the headless player.
    core::Kernel& kernel = headlessHost.getKernel();
    core::PluginSet process(kernel);
    process.addBuiltIn(headlessHost.createRuntimePlugin());
    if (options.processPlugins) {
        options.processPlugins(process);
    }

    kernel.configure(std::move(process));
    kernel.launch(core::Kernel::Phase::Ready);

    files.try_emplace("haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests"})");

    std::map<std::string, std::vector<std::uint8_t>> contents;
    for (const auto& [path, text] : files) {
        contents.emplace(path, TestFiles::bytes(text));
    }

    // The package of the fixture comes from its folder, which names an app whose "haylen.json" names no identifier, as a package on disk would.
    memoryPackage = std::make_shared<io::MemoryPackage>("test", std::move(contents), (directory.getPath() / "package").generic_string());
    playedPackage = memoryPackage;
    if (platform::DevelopmentSession* session = headlessHost.getDevelopmentSession(); session != nullptr && session->isConnected()) {
        auto overlay = std::make_shared<io::OverlayPackage>(memoryPackage);
        session->setOverlay(overlay);
        playedPackage = overlay;
    }

    // The fixtures play with the shader packages of 3D of the build, as the players of an SDK do, unless a test gives the package its own.
    playedPackage = platform::SdkShaders::mount(playedPackage, TestShaders::getFolder());
    if (options.wrapPackage) {
        playedPackage = options.wrapPackage(playedPackage);
    }

    launch(std::move(application));
}

EngineFixture::~EngineFixture() {
    stop();
}

void EngineFixture::stop() {
    runningEngine.reset();
}

void EngineFixture::launch(std::unique_ptr<core::Application> application) {
    if (!application) {
        application = makeApplication();
    }

    const core::AppConfig::EnginePlugins enginePlugins = core::AppConfig::readEnginePlugins(*playedPackage);
    core::PluginSet plugins = core::Engine::createPlugins(headlessHost, *application, enginePlugins);
    core::AppConfig config = core::AppConfig::fromPackage(*playedPackage, plugins.getConfigSections());

    application->configure(config);
    headlessHost.setTransparencySupported(config.window.transparent);
    headlessHost.setWindowSampleCount(config.window.sampleCount);
    runningEngine = std::make_unique<core::Engine>(headlessHost, playedPackage, std::move(config), std::move(application), std::move(plugins));
    runningEngine->start();
}

platform::DevelopmentSession& EngineFixture::developmentSession() {
    platform::DevelopmentSession* session = headlessHost.getDevelopmentSession();
    if (session == nullptr) {
        throw std::logic_error("The fixture runs outside development, so it has no development session. Give it the option \"development\".");
    }

    return *session;
}

void EngineFixture::restart() {
    stop();
    launch(nullptr);
}

void EngineFixture::frames(int count, double seconds) {
    for (int frame = 0; frame < count; ++frame) {
        waitUntilTheGpuTakesAFrame();
        runningEngine->frame(seconds);
    }
}

bool EngineFixture::frameUntil(const std::function<bool()>& condition, std::chrono::milliseconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!condition()) {
        if (std::chrono::steady_clock::now() > deadline) {
            return false;
        }

        if (canTakeFrame()) {
            runningEngine->frame(1.0 / 60.0);
        }

        EventLoop::yield();
    }

    return true;
}

bool EngineFixture::readShaders3D() {
    const graphics3d::Shaders3D& shaders = runningEngine->getService<plugins::Graphics3DPlugin>().getShaders();
    shaders.preload();
    return frameUntil([&shaders] { return shaders.isLoaded(); });
}

bool EngineFixture::canTakeFrame() const {
    return runningEngine->getGraphics().getGpu().canTakeFrame();
}

void EngineFixture::waitUntilTheGpuTakesAFrame() const {
    const auto deadline = std::chrono::steady_clock::now() + kGpuTimeout;
    while (!canTakeFrame()) {
        if (std::chrono::steady_clock::now() > deadline) {
            throw std::runtime_error(std::format("The GPU did not finish its frames in flight within {} seconds.", kGpuTimeout.count()));
        }

        EventLoop::yield();
    }
}

} // namespace haylen::test
