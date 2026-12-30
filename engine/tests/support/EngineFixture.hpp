#pragma once

#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/audio/OutputClient.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/AppPlugins.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/platform/AudioRouteClient.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/InputClock.hpp"
#include "haylen/platform/NativeHandlesProvider.hpp"
#include "haylen/platform/NativeViewsProvider.hpp"
#include "haylen/platform/native/NativeLibraries.hpp"
#include "runtime/Process.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestDevice.hpp"

namespace haylen::test {

// A running app on the headless device with an in-memory package, which the player plays in a process of the fixture the way the runtime of a platform plays it, with a C++ application, by default one that does nothing, so the tests of the core run without Lua. The fixtures of a test program live one after another, since one process lives at a time.
class EngineFixture {
  public:
    // The time that a device may take to compile the programs that views of 3D need, which a processor that draws in place of a GPU takes for most of a minute. Such a processor compiles some of them only inside the first frame that draws with them, so the end of that frame and the read of its image wait as long.
    static constexpr std::chrono::seconds kCompileTimeout{60};

    // Makes the application of the fixture when a test gives none, at the start and at every restart.
    using ApplicationMaker = std::function<std::unique_ptr<core::Application>()>;

    // A fixture in development plays its apps the way the player does with "--dev", so changes queued in the development session of the player reach them. With the address of a development server, the session connects to it and the package plays under an overlay that takes the files the server sends. An audio output gives the mixer a device that opens through that output, a maker of GPU devices draws the apps through the devices it makes instead of the null device, and a wrapper of the package takes the package that the engine plays.
    struct Options {
        bool development = false;
        std::string developmentServer{};

        // The folder of an app that the command line of the player names, which the player plays instead of the package of the fixture and watches in development, as it does with "--dev".
        std::filesystem::path folder{};

        // The launch arguments of the app, which the command line of the player gives after "--".
        std::vector<std::string> arguments{};

        // The link that opens the app, which the system gives the process that it launches for the link.
        std::string link{};

        // Whether the debugger may halt the frames, which a fixture turns off to play the way a web page does.
        bool haltable = true;

        // Whether nobody sees the app, as on a dedicated server.
        bool unseen = false;
        audio::OutputClient audioOutput{};
        platform::AudioRouteClient audioRoute{};

        // The native views of the platform, which the fixture keeps while its process lives, and which a fixture without them leaves out, as a platform without native views does.
        std::shared_ptr<platform::NativeViewsProvider> nativeViews{};

        // The handles of the window of the system that the fixture stands for, which it keeps while its process lives, and which a fixture without them leaves out, as a platform without a window of the system does.
        std::shared_ptr<platform::NativeHandlesProvider> nativeHandles{};
        std::function<std::unique_ptr<gpu::Device>()> gpuDevice{};

        // The native parts of plugins that the platform of the apps runs.
        TestDevice::NativeParts nativeParts = TestDevice::NativeParts::Recorded;

        // Wraps the package that the engine plays, such as in a package that records where the engine reads its files.
        std::function<std::shared_ptr<io::Package>(std::shared_ptr<io::Package>)> wrapPackage{};

        // Adds the plugins of the process of the fixture, which start with every launch phase before the first engine, as those of `core::Application::configureProcess` do.
        std::function<void(core::PluginSet&)> processPlugins{};

        // The plugins of the contract that the executable of an app links in, which the process of the fixture adds after the plugin of the runtime or every engine adds after the built-ins, by their scope, while a fixture without them adds none.
        std::vector<core::AppPlugins::Entry> appPlugins{};

        // Adds the native libraries that the executable of an app links in, while a fixture without them adds none.
        std::function<void(platform::NativeLibraries&)> nativeLibraries{};

        // Picks the frames per second that the runtime of the fixture plays for the rate that the app asks for, as a dedicated server does.
        std::function<int(int asked)> pickFrameRate{};

        // Which product of the app the process of the fixture runs, as the runtime of a platform reads it from the bundle.
        core::Engine::AppVariant appVariant = core::Engine::AppVariant::App;
    };

    explicit EngineFixture(std::map<std::string, std::string> files = {}, std::unique_ptr<core::Application> application = nullptr);
    EngineFixture(std::map<std::string, std::string> files, std::unique_ptr<core::Application> application, Options options);
    virtual ~EngineFixture();

    EngineFixture(const EngineFixture&) = delete;
    EngineFixture& operator=(const EngineFixture&) = delete;

    // The engine of the app that plays now, which the player replaces when the app restarts or launches another app.
    [[nodiscard]] core::Engine& engine();
    [[nodiscard]] TestDevice& device() noexcept {
        return headlessDevice;
    }

    // Whether each frame tells the refresh of the display that it shows at, as a platform does that hands the touches at times of their own.
    void setTellingRefresh(bool value) noexcept {
        tellsRefresh = value;
    }
    [[nodiscard]] io::MemoryPackage& package() noexcept {
        return *memoryPackage;
    }

    // The folder where the device keeps the user data of the apps that the fixture plays.
    [[nodiscard]] std::filesystem::path getUserDataDirectory() const {
        return directory.getPath() / "data";
    }

    // The development session of the player, which only a fixture in development has, and which throws for a fixture that runs outside development.
    [[nodiscard]] platform::DevelopmentSession& developmentSession();

    // Starts the app again with a new engine from the package, with the application of the fixture, the way the player restarts an app, so what the device and the process keep outlives the app.
    void restart();

    // Launches an app whose folder holds the files, the way an app launches another, and plays the frame that ends with the launch, so the launched app plays from the next frame and the app of the fixture plays again once it ends.
    void launch(const std::map<std::string, std::string>& files);

    // The fixture plays frames through the player the way the platform does, and waits before each frame while the GPU still runs as many frames as the device keeps in flight.
    void frames(int count, double seconds = 1.0 / 60.0);

    // Plays frames until the condition holds or the timeout passes, which by default leaves the time that the programs of a view take to compile. An app outside development that stops with an error while the test waits ends the wait at once with the message of the error as a failure, since nothing starts it again.
    bool frameUntil(const std::function<bool()>& condition, std::chrono::milliseconds timeout = kCompileTimeout);

    // Plays frames until the condition holds, for work that ends after a count of frames, however long the machine takes for each. Returns false once that many frames completed without it. A frame that waits for a program completes nothing and counts for none, and the wait fails once no frame completed within `kCompileTimeout`.
    bool frameWithin(int most, const std::function<bool()>& condition);

    // Plays frames on the engine itself until the condition holds or the timeout passes, so a restart or a launch that a frame asks for stays for the test to read instead of the player acting on it.
    bool frameEngineUntil(const std::function<bool()>& condition, std::chrono::milliseconds timeout = std::chrono::seconds(10));

    void handleEvent(const platform::Event& event);

    // Starts reading the shader packages of 3D, as the first view of an app does, and plays frames until they are read, so the views of the next frame draw. Returns false when they did not read within the bound of `frameUntil`.
    [[nodiscard]] bool readPackages3D();

    // Reads the shader packages of 3D and plays frames until the compute programs that views run compiled too, so every view draws through them from its first frame instead of drawing without them while they compile in the background. Returns false when either took longer than its bound.
    [[nodiscard]] bool readShaders3D();

  protected:
    // A fixture whose application, when a test gives none, is the one that the maker makes, with the files that the package holds by default.
    EngineFixture(std::map<std::string, std::string> files, std::unique_ptr<core::Application> application, Options options, ApplicationMaker maker);

  private:
    // A compute program that views of 3D run, with its shader package and the storage buffers it binds, which a device that binds fewer never runs.
    struct ViewProgram {
        std::string_view package;
        std::string_view name;
        int storageBuffers = 0;
    };

    static constexpr std::array<ViewProgram, 9> kViewPrograms{{{"clusters3d", "clusters3d_count", 2}, {"clusters3d", "clusters3d_scan", 2}, {"clusters3d", "clusters3d_fill", 2}, {"culling3d", "culling3d_frustum", 4}, {"culling3d", "culling3d_occlusion", 5}, {"culling3d", "culling3d_first_level", 1}, {"culling3d", "culling3d_level", 1}, {"preskin3d", "preskin3d", 1}, {"shadingrate3d", "shadingrate3d", 1}}};

    [[nodiscard]] std::unique_ptr<core::Application> createApplication();
    [[nodiscard]] static std::vector<std::string> getCommandLine(const Options& options);
    void play(double seconds);

    // Plays a frame of a wait when the GPU takes one. Returns false when the app stopped with an error, which it reports as a failure unless the wait goes on past errors.
    [[nodiscard]] bool playWaiting(bool waitsPastErrors);
    [[nodiscard]] bool canTakeFrame();
    void waitUntilTheGpuTakesAFrame();
    void advanceInput(double seconds) noexcept;

    TemporaryDirectory directory;
    std::shared_ptr<platform::NativeViewsProvider> nativeViews;
    std::shared_ptr<platform::NativeHandlesProvider> nativeHandles;
    TestDevice headlessDevice;
    std::shared_ptr<io::MemoryPackage> memoryPackage;
    std::unique_ptr<core::Application> firstApplication;
    ApplicationMaker makeApplication;
    bool development = false;
    bool tellsRefresh = false;
    int launches = 0;

    // The moment of the input, which moves with the frames of the fixture, so the times that the engine measures between inputs and frames never depend on how fast the machine plays them.
    std::uint64_t inputTime = platform::InputClock::now();
    std::unique_ptr<platform::Process> process;
};

} // namespace haylen::test
