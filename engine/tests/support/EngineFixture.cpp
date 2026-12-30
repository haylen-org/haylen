#include "support/EngineFixture.hpp"

#include <algorithm>
#include <format>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/AppError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Typesetter.hpp"
#include "platform/SdkShaders.hpp"
#include "runtime/EmbeddingService.hpp"
#include "runtime/Player.hpp"
#include "support/EventLoop.hpp"
#include "support/TestApplication.hpp"
#include "support/TestFiles.hpp"
#include "support/TestShaders.hpp"
#include "text/GlyphFields.hpp"

namespace haylen::test {

EngineFixture::EngineFixture(std::map<std::string, std::string> files, std::unique_ptr<core::Application> application) : EngineFixture(std::move(files), std::move(application), Options{}) {}

// The default application of the core fixture runs no code, so a test drives the engine from C++.
EngineFixture::EngineFixture(std::map<std::string, std::string> files, std::unique_ptr<core::Application> application, Options options) : EngineFixture(std::move(files), std::move(application), std::move(options), [] { return std::make_unique<TestApplication>(nullptr); }) {}

// The process of the fixture plays the app through the player the way the headless runtime does, with the package as the app that the device ships. The plugins of the process start before the first engine, the plugin of the headless runtime first.
EngineFixture::EngineFixture(std::map<std::string, std::string> files, std::unique_ptr<core::Application> application, Options options, ApplicationMaker maker) : nativeViews(options.nativeViews), nativeHandles(options.nativeHandles), headlessDevice(getUserDataDirectory()), firstApplication(std::move(application)), makeApplication(std::move(maker)), development(options.development || !options.developmentServer.empty()) {
    headlessDevice.setAudioOutput(options.audioOutput);
    headlessDevice.setAudioRoute(options.audioRoute);
    if (nativeViews != nullptr) {
        headlessDevice.setNativeViews(nativeViews->getClient());
    }
    if (nativeHandles != nullptr) {
        headlessDevice.setNativeHandles(nativeHandles->getClient());
    }

    headlessDevice.setNativeParts(options.nativeParts);

    // A test compares the images of a real GPU at the whole quality, however long the GPU takes for them.
    if (options.gpuDevice) {
        headlessDevice.setGpuDeviceMaker(std::move(options.gpuDevice));
        files.try_emplace("haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "graphics3d": {"quality": {"adaptive": false}}})");
    }

    files.try_emplace("haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests"})");

    std::map<std::string, std::vector<std::uint8_t>> contents;
    for (const auto& [path, text] : files) {
        contents.emplace(path, TestFiles::bytes(text));
    }

    // The package of the fixture comes from its folder, which names an app whose "haylen.json" names no identifier, as a package on disk would. It plays with the shader packages of 3D of the build, as the players of an SDK do, unless a test gives the package its own.
    memoryPackage = std::make_shared<io::MemoryPackage>("test", std::move(contents), (directory.getPath() / "package").generic_string());
    std::shared_ptr<io::Package> played = platform::SdkShaders::mount(memoryPackage, TestShaders::getFolder());
    if (options.wrapPackage) {
        played = options.wrapPackage(played);
    }

    headlessDevice.setPackage(std::move(played));

    // clang-format off
    std::function<void(core::PluginSet&)> configureProcess = options.processPlugins ? std::move(options.processPlugins) : [](core::PluginSet&) {};
    std::function<void(platform::NativeLibraries&)> nativeLibraries = options.nativeLibraries ? std::move(options.nativeLibraries) : [](platform::NativeLibraries&) {};
    // clang-format on
    // The process copies the entries as it starts, while the runtime that holds them lives.
    platform::Process::Runtime runtime = headlessDevice.getRuntime([this] { return createApplication(); }, std::move(configureProcess), [appPlugins = std::move(options.appPlugins)] { return std::span<const core::AppPlugins::Entry>(appPlugins); }, std::move(nativeLibraries));
    runtime.appVariant = options.appVariant;
    runtime.pickFrameRate = std::move(options.pickFrameRate);
    runtime.inputClock = [this] { return inputTime; };
    process = std::make_unique<platform::Process>(runtime);

    platform::EmbeddingService& embedding = process->getEmbedding();
    if (!embedding.launch(core::EmbeddingClient::Phase::Early) || !embedding.launch(core::EmbeddingClient::Phase::Platform)) {
        throw std::runtime_error("The plugins of the process of the fixture ended the process before its first app.");
    }

    const std::vector<std::string> commandLine = getCommandLine(options);
    std::vector<HaylenString> arguments;
    arguments.reserve(commandLine.size());
    for (const std::string& argument : commandLine) {
        arguments.push_back(core::ContractValues::toC(std::string_view(argument)));
    }

    embedding.create({.arguments = arguments, .keepsWindowAfterFailure = true, .canHaltFrames = options.haltable, .unseen = options.unseen});
    embedding.start();
}

EngineFixture::~EngineFixture() = default;

// The application that the test gave plays first, and the maker of the fixture makes the next ones.
std::unique_ptr<core::Application> EngineFixture::createApplication() {
    if (firstApplication) {
        return std::move(firstApplication);
    }

    return makeApplication();
}

std::vector<std::string> EngineFixture::getCommandLine(const Options& options) {
    std::vector<std::string> commandLine{"haylen-tests"};
    if (!options.folder.empty()) {
        commandLine.push_back(options.folder.string());
    }

    if (!options.developmentServer.empty()) {
        commandLine.insert(commandLine.end(), {"--dev-server", options.developmentServer});
    } else if (options.development) {
        commandLine.emplace_back("--dev");
    }

    if (!options.link.empty()) {
        commandLine.insert(commandLine.end(), {"--link", options.link});
    }

    commandLine.emplace_back("--");
    commandLine.insert(commandLine.end(), options.arguments.begin(), options.arguments.end());
    return commandLine;
}

core::Engine& EngineFixture::engine() {
    core::Engine* playing = platform::Player::getEngine();
    if (playing == nullptr) {
        throw std::logic_error("The player of the fixture plays no app, since its app could not start or ended, such as after its graphics device was lost twice.");
    }

    return *playing;
}

platform::DevelopmentSession& EngineFixture::developmentSession() {
    platform::DevelopmentSession* session = platform::Player::getDevelopmentSession();
    if (session == nullptr) {
        throw std::logic_error("The fixture runs outside development, so it has no development session. Give it the option \"development\".");
    }

    return *session;
}

void EngineFixture::restart() {
    platform::Player::restart();
}

void EngineFixture::launch(const std::map<std::string, std::string>& files) {
    ++launches;
    const std::string folder = std::format("launched-{}", launches);
    for (const auto& [path, content] : files) {
        directory.write(folder + "/" + path, content);
    }

    engine().requestLaunch({.package = directory.getPath() / folder});
    frames(1);
    if (!engine().isLaunched()) {
        throw std::runtime_error(std::format("The app of the folder \"{}\" did not launch.", folder));
    }
}

void EngineFixture::frames(int count, double seconds) {
    for (int frame = 0; frame < count; ++frame) {
        waitUntilTheGpuTakesAFrame();
        play(seconds);
    }
}

bool EngineFixture::frameUntil(const std::function<bool()>& condition, std::chrono::milliseconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    const bool waitsPastErrors = development || engine().getError() != nullptr;
    while (!condition()) {
        if (std::chrono::steady_clock::now() > deadline || !playWaiting(waitsPastErrors)) {
            return false;
        }
    }

    return true;
}

bool EngineFixture::frameWithin(int most, const std::function<bool()>& condition) {
    const bool waitsPastErrors = development || engine().getError() != nullptr;
    auto deadline = std::chrono::steady_clock::now() + kCompileTimeout;
    int completed = 0;
    while (!condition()) {
        if (completed >= most) {
            return false;
        }

        if (std::chrono::steady_clock::now() > deadline) {
            ADD_FAILURE() << "No frame completed within " << kCompileTimeout.count() << " seconds, after " << completed << " frames of the wait.";
            return false;
        }

        waitUntilTheGpuTakesAFrame();
        if (!playWaiting(waitsPastErrors)) {
            return false;
        }

        if (engine().isFrameComplete()) {
            ++completed;
            deadline = std::chrono::steady_clock::now() + kCompileTimeout;
        }
    }

    return true;
}

bool EngineFixture::playWaiting(bool waitsPastErrors) {
    const core::AppError* error = engine().getError();
    if (error != nullptr && !waitsPastErrors) {
        ADD_FAILURE() << "The app stopped with an error while the test waited: " << error->getMessage();
        return false;
    }

    if (canTakeFrame()) {
        play(1.0 / 60.0);
    }

    // The condition of the wait may read the engine that it holds, so a frame that ended the app throws before the condition runs again.
    static_cast<void>(engine());
    EventLoop::yield();
    return true;
}

bool EngineFixture::frameEngineUntil(const std::function<bool()>& condition, std::chrono::milliseconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!condition()) {
        if (std::chrono::steady_clock::now() > deadline) {
            return false;
        }

        if (canTakeFrame()) {
            advanceInput(1.0 / 60.0);
            engine().frame(1.0 / 60.0);
        }

        EventLoop::yield();
    }

    return true;
}

// The exact images of glyphs reach a frame when their tasks end, so the fixture waits for them and a test sees the same frames on every machine.
void EngineFixture::play(double seconds) {
    if (core::Engine* playing = platform::Player::getEngine()) {
        const text::FontLibrary* fonts = playing->findService<text::FontLibrary>();
        if (const std::shared_ptr<text::GlyphFields> glyphs = fonts != nullptr ? fonts->getTypesetter()->getGlyphFields().lock() : nullptr) {
            glyphs->waitForTasks();
        }
    }

    advanceInput(seconds);
    if (tellsRefresh) {
        platform::Player::frame(seconds, inputTime);
        return;
    }

    process->getEmbedding().frame(seconds);
}

void EngineFixture::advanceInput(double seconds) noexcept {
    inputTime += static_cast<std::uint64_t>(seconds * 1e9);
}

void EngineFixture::handleEvent(const platform::Event& event) {
    engine().handleEvent(event);
}

bool EngineFixture::readPackages3D() {
    const graphics3d::Shaders3D& shaders = engine().getService<graphics3d::Graphics3DPlugin>().getShaders();
    shaders.preload();
    return frameUntil([&shaders] { return shaders.isLoaded(); }, kCompileTimeout);
}

// Only views of the modern tier run compute programs. The handles of the programs share their pipelines with those of the renderer, which come from the same packages.
bool EngineFixture::readShaders3D() {
    if (!readPackages3D()) {
        return false;
    }

    if (engine().getService<graphics3d::Renderer3D>().getTier() != graphics3d::Tier3D::Modern) {
        return true;
    }

    graphics::Device& device = engine().getGraphics();
    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    const graphics3d::Shaders3D& shaders = engine().getService<graphics3d::Graphics3DPlugin>().getShaders();
    std::vector<graphics::ComputeProgram> programs;
    for (const ViewProgram& program : kViewPrograms) {
        const bool runs = capabilities.compute && capabilities.maxComputeStorageBuffers >= program.storageBuffers;
        if (runs && !shaders.getFeatures().findMissingPackage(program.package)) {
            programs.emplace_back(device, shaders.get(program.package), program.name);
        }
    }

    // Every program is asked, so they compile side by side.
    const auto areReady = [&] { return std::ranges::count_if(programs, [&device](const graphics::ComputeProgram& program) { return !program.isReady(device); }) == 0; };
    return frameUntil(areReady, kCompileTimeout);
}

bool EngineFixture::canTakeFrame() {
    return engine().getGraphics().getGpu().canTakeFrame();
}

void EngineFixture::waitUntilTheGpuTakesAFrame() {
    const auto deadline = std::chrono::steady_clock::now() + kCompileTimeout;
    while (!canTakeFrame()) {
        if (std::chrono::steady_clock::now() > deadline) {
            throw std::runtime_error(std::format("The GPU did not finish its frames in flight within {} seconds.", kCompileTimeout.count()));
        }

        EventLoop::yield();
    }
}

} // namespace haylen::test
