#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "CounterPlugin.h"
#include "gpu/DeviceOwner.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/AppPlugins.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EngineHolds.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/gpu/DeviceOptions.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/gpu/PipelineFile.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/gpu/SurfaceKind.hpp"
#include "haylen/gpu/WindowTransactions.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/EventQueueClient.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/LinksProvider.hpp"
#include "haylen/platform/WindowProvider.hpp"
#include "haylen/platform/native/AppNativeLibraries.hpp"
#include "haylen/port/Provision.hpp"
#include "io/OverlayPackage.hpp"
#include "platform/ContractOutputs.hpp"
#include "platform/NativeOverlays.hpp"
#include "platform/RuntimeServices.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemService.hpp"
#include "runtime/GraphicsStartup.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/RuntimePlugin.hpp"
#include "runtime/UserDataService.hpp"
#include "support/LogListener.hpp"
#include "support/Owners.hpp"
#include "support/PlainWindow.hpp"
#include "support/ScaledWindow.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestApplication.hpp"
#include "support/TestFiles.hpp"
#include "support/ZipArchives.hpp"

namespace haylen::platform {

// The player starts in a process of its own for each test, since the services of the platform and the player belong to the process.
class PlayerTest : public ::testing::Test {
  public:
    // Adds the plugins of the process that the test of the process asks for, as `core::Application::configureProcess` of an app does.
    static void addProcessPlugins(core::PluginSet& set) {
        if (endsEarly) {
            set.add(std::make_unique<Restarter>());
        }
    }

    // The engines of the apps that the player of a test started, the latest last, which the test application records as each app starts.
    static inline std::vector<core::Engine*> startedEngines;

    // Records the engine of an app as it starts, with whether the app had a window when it started and the times it heard that it has none.
    static void recordStart(core::Engine& engine) {
        startedEngines.push_back(&engine);
        startedWithWindow.push_back(engine.isWindowAttached());
        engine.getEvents().on<core::Engine::WindowDetached>([](const core::Engine::WindowDetached&, core::EventBus::Event&) { ++heardDetaches; }, {.owner = listeners.getLifetime()});
    }

  protected:
    static inline std::vector<bool> startedWithWindow;
    static inline int heardDetaches = 0;
    // The owner of what the test application listens to, which lasts for the process of a test.
    static inline core::LifetimeSource& listeners = *new core::LifetimeSource();

    // The ways a run of the player in its own process ends, which the process returns as its status.
    enum class Outcome : int {
        Clean = 0,
        Created = 1,
        PlayerKept = 2,
        DisplayNotWaited = 3,
        TestFailed = 4,
        Launched = 5,
        BackLeftLaunchedApp = 6,
        BackMisrouted = 7,
        WindowlessStartMissed = 8,
        EventsLost = 9,
        BackLeftStartingApp = 10,
        EdgesMisplaced = 11,
        ReportsMissed = 12,
        DeviceNotReplaced = 13,
        HeldTimeLost = 14,
        SurfaceNotFollowed = 15,
        AppPluginsMissed = 16,
        PipelinesMisplaced = 17,
        NextAppMissed = 18,
        LaunchedAppKept = 19,
        PackageNotReopened = 20,
        EditsMissed = 21,
    };

    // The status that the plugin of the process ends the process with.
    static constexpr int kRestartStatus = 9;
    static constexpr std::string_view kRestartReason = "The store of the test restarts the game through itself.";

    // A plugin of the process that ends the process in its early phase, as a store client that restarts the game through itself does.
    class Restarter final : public core::Plugin {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.restarter");
            definition.setScope(core::PluginDefinition::Scope::Process);
            definition.hookLaunch<&Restarter::early>(core::PluginDefinition::kEarly);
        }

        void early(core::Kernel& kernel) {
            kernel.exit(kRestartStatus, kRestartReason);
        }
    };

    // The frames that the player plays in the test of its waits for the display.
    static constexpr int kPlayedFrames = 5;

    // Whether the platform has the next GPU device ready, which a page has only in a later turn of its event loop.
    static inline bool devicesReady = true;

    using DeviceMaker = std::function<std::unique_ptr<gpu::Device>(const gpu::DeviceOptions&)>;

    // The transactions of the window that each GPU device of the port got with its surface, in the order of the devices.
    static inline std::vector<const gpu::WindowTransactions*> handedTransactions;

    // The GPU devices of the API `port`, which the function makes for each app that the player starts.
    class PortDevices final : public gpu::Devices::Provider {
      public:
        explicit PortDevices(DeviceMaker make) noexcept : makeDevice(std::move(make)) {}

        [[nodiscard]] bool prepare(const gpu::DeviceOptions&) override {
            return devicesReady;
        }

        [[nodiscard]] std::unique_ptr<gpu::Device> create(const std::optional<gpu::Surface>& surface, const gpu::DeviceOptions& options) override {
            handedTransactions.push_back(surface ? surface->transactions : nullptr);
            return makeDevice(options);
        }

      private:
        DeviceMaker makeDevice;
    };

    // The owner of the GPU devices of the port, which lasts for the process of a test.
    static inline core::LifetimeSource& devices = *new core::LifetimeSource();

    // Creates the player for the command line on a port whose GPU devices the function makes, with what its runtime allows.
    static void create(std::span<char*> arguments, DeviceMaker make, const Player::Options& options = {}) {
        gpu::Devices::add(gpu::Api::Port, std::make_unique<PortDevices>(std::move(make)), devices.getLifetime());
        Player::create(static_cast<int>(arguments.size()), arguments.data(), options);
    }

    // The links of a platform that starts a process for every link, which cannot be listened for where the platform refuses them, as when the system refuses the channel that the links of later processes come through.
    class Links final : public platform::LinksProvider {
      public:
        explicit Links(bool refusing) noexcept : refuses(refusing) {}

        [[nodiscard]] bool forward(std::string_view, std::string_view) noexcept override {
            return false;
        }

        void listen(std::string_view) override {
            if (refuses) {
                throw std::runtime_error("The platform of the player tests refuses to listen for links.");
            }
        }

      private:
        bool refuses;
    };

    // A window whose drawable the test resizes, to a side without pixels too.
    class ResizedWindow final : public test::PlainWindow {
      public:
        void resize(std::int32_t value) noexcept {
            side = value;
        }

        [[nodiscard]] bool hasArea() noexcept override {
            return side > 0;
        }

        [[nodiscard]] GpuSurface getSurface() override {
            return {.kind = gpu::SurfaceKind::Port, .width = side, .height = side, .windowWidth = side, .windowHeight = side, .sampleCount = 1, .vsync = true};
        }

      private:
        std::int32_t side = kSide;
    };

    // A window that moves its native views in transactions, which take no frame of the test.
    class TransactionWindow final : public test::PlainWindow {
      public:
        class Transactions final : public gpu::WindowTransactions {
          public:
            [[nodiscard]] bool isAvailable() const override {
                return false;
            }

            void listen(Listener*) noexcept override {}

            [[nodiscard]] bool isCommitted() const noexcept override {
                return true;
            }

            void present(const Frame&) override {}

            [[nodiscard]] bool preparePlainPresent() override {
                return true;
            }
        };

        [[nodiscard]] const Transactions* getTransactions() const noexcept {
            return &transactions;
        }

        [[nodiscard]] GpuSurface getSurface() override {
            return ContractOutputs::write({.kind = gpu::SurfaceKind::Port, .size = {.width = kSide, .height = kSide, .windowWidth = kSide, .windowHeight = kSide}, .transactions = &transactions});
        }

      private:
        Transactions transactions;
    };

    // A platform with one screen, its window and the user data of its apps in a folder of the test.
    class Platform final {
      public:
        explicit Platform(std::filesystem::path data, std::shared_ptr<WindowProvider> shown = std::make_shared<test::PlainWindow>()) noexcept : userData(std::move(data)), window(std::move(shown)) {}

        // The system, the user data, the one screen and the window of the platform, which keeps the files of each app in a folder of its own under the folder of the test.
        void provide(RuntimePlugin& runtime) const {
            const std::filesystem::path folder = userData;
            const auto system = std::make_shared<SystemService>("player-test", [] { return SystemInfo{.os = SystemInfo::Os::Port}; }, [] { return false; }, [] { return false; }, [] { return false; });
            const auto data = std::make_shared<UserDataService>(UserDataService::Functions{.directory = [folder](std::string_view identifier) { return folder / std::string(identifier); }, .cacheDirectory = [folder](std::string_view identifier) { return folder / "cache" / std::string(identifier); }});
            const auto displays = std::make_shared<SystemDisplaysService>([] { return std::vector<Display>{{.id = "screen", .bounds = kScreen, .workArea = kScreen, .pixelDensity = 1.0F, .primary = true}}; }, [] { return std::string("screen"); }, [] { return kScreen; });
            runtime.provide(port::Provision::of(system));
            runtime.provide(port::Provision::of(data));
            runtime.provide(port::Provision::of(displays));
            runtime.provide(port::Provision::of(window));
        }

        static std::shared_ptr<io::Package> openBundledPackage() {
            throw std::runtime_error("The platform of the player tests ships no package.");
        }

      private:
        static constexpr math::Rect2D kScreen{0.0F, 0.0F, 64.0F, 64.0F};

        std::filesystem::path userData;
        std::shared_ptr<WindowProvider> window;
    };

    // Starts the process of the test with the services of the platform, as `Process::start` starts every process.
    [[nodiscard]] static bool start(const std::shared_ptr<Platform>& platform, bool refusingLinks) {
        // clang-format off
        const Process::Runtime runtime{.name = "tests", .provide = [&platform, refusingLinks](RuntimePlugin& plugin) {
            platform->provide(plugin);
            plugin.provide(port::Provision::of(std::make_shared<Links>(refusingLinks)));
        }, .openBundledPackage = &Platform::openBundledPackage};
        // clang-format on
        return !Process::start(runtime).has_value();
    }

    // Starts the process on the platform as the entry point of a platform does, and runs its early launch phase.
    [[nodiscard]] static bool startProcess(const std::shared_ptr<Platform>& platform, bool refusingLinks = false) {
        return start(platform, refusingLinks) && Player::launchProcess(core::Kernel::Phase::Early);
    }

    // Creates the player on a platform whose last step of the creation fails, and tells what the failure left behind.
    [[nodiscard]] static Outcome createOnFailingPlatform(const std::filesystem::path& userData) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!startProcess(platform, true)) {
            return Outcome::TestFailed;
        }

        std::string program = "haylen";
        std::array<char*, 1> arguments{program.data()};
        bool refused = false;
        try {
            Player::create(static_cast<int>(arguments.size()), arguments.data(), {});
        } catch (const std::runtime_error&) {
            refused = true;
        }

        if (!refused) {
            return Outcome::Created;
        }

        return Process::getCurrent().getPlayer() == nullptr ? Outcome::Clean : Outcome::PlayerKept;
    }

    // Plays a run of the player with the user data of its apps in a temporary folder, which goes once the run ended. The process of a death test tells its parent only its status, so a failure of the test in it, such as a folder that cannot go, ends it with a status of its own.
    [[nodiscard]] static Outcome runWithUserData(Outcome (*run)(const std::filesystem::path&)) {
        Outcome outcome = Outcome::Clean;
        {
            const test::TemporaryDirectory userData;
            outcome = run(userData.getPath());
        }

        return ::testing::Test::HasFailure() ? Outcome::TestFailed : outcome;
    }

    // Plays frames of an app that draws every frame, and tells whether the player waited for the display after each one.
    [[nodiscard]] static Outcome playFrames(const std::filesystem::path& userData) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!startProcess(platform)) {
            return Outcome::TestFailed;
        }

        const test::TemporaryDirectory folder;
        folder.write("haylen.json", R"({"name": "Display Waits"})");
        auto made = std::make_unique<gpu::NullDevice>();
        const gpu::NullDevice& device = *made;
        std::string program = "haylen";
        std::string package = folder.getPath().string();
        std::array<char*, 2> arguments{program.data(), package.data()};
        create(arguments, [&made](const gpu::DeviceOptions&) { return std::move(made); });
        Player::initialize();

        for (int frame = 0; frame < kPlayedFrames; ++frame) {
            Player::frame(1.0 / 60.0);
        }

        const bool waited = device.getPresentedWaits() == static_cast<std::uint64_t>(kPlayedFrames);
        Player::cleanup();
        return waited ? Outcome::Clean : Outcome::DisplayNotWaited;
    }

    // Plays an app whose "haylen.json" is the text, and tells whether the counter of C, the plugin that the program links in, started with its engine.
    [[nodiscard]] static std::optional<bool> startsTheLinkedPlugin(const std::filesystem::path& userData, const std::string& manifest) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!startProcess(platform)) {
            return std::nullopt;
        }

        const test::TemporaryDirectory folder;
        folder.write("haylen.json", manifest);
        std::string program = "haylen";
        std::string package = folder.getPath().string();
        std::array<char*, 2> arguments{program.data(), package.data()};
        bool started = false;
        // clang-format off
        test::LogListener listener([&started](core::Log::Level, std::string_view line) {
            if (line.find("The counter of C started.") != std::string_view::npos) {
                started = true;
            }
        });
        // clang-format on

        create(arguments, [](const gpu::DeviceOptions&) { return std::make_unique<gpu::NullDevice>(); });
        Player::initialize();
        Player::frame(1.0 / 60.0);
        const bool failed = startedEngines.size() != 1 || startedEngines.back()->getError() != nullptr;
        Player::cleanup();
        listener.stop();
        if (failed) {
            return std::nullopt;
        }

        return started;
    }

    // Plays an app, whose engine adds the plugin that the program links in after the built-ins.
    [[nodiscard]] static Outcome addAppPlugins(const std::filesystem::path& userData) {
        const std::optional<bool> started = startsTheLinkedPlugin(userData, R"({"name": "App Plugins"})");
        if (!started) {
            return Outcome::TestFailed;
        }

        return *started ? Outcome::Clean : Outcome::AppPluginsMissed;
    }

    // Plays an app whose "haylen.json" removes the plugin that the program links in, as it removes any plugin of its engine.
    [[nodiscard]] static Outcome removeAppPlugins(const std::filesystem::path& userData) {
        const std::optional<bool> started = startsTheLinkedPlugin(userData, R"({"name": "App Plugins", "engine": {"remove": ["c-counter"]}})");
        if (!started) {
            return Outcome::TestFailed;
        }

        return *started ? Outcome::AppPluginsMissed : Outcome::Clean;
    }

    // Runs the early phase of a process whose plugin ends it, as the entry point of the desktops does, and tells whether the process ends with the status of the plugin and its reason in the log.
    [[nodiscard]] static Outcome endEarly(const std::filesystem::path& userData) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!start(platform, false)) {
            return Outcome::TestFailed;
        }

        endsEarly = true;
        bool heard = false;
        // clang-format off
        test::LogListener listener([&heard](core::Log::Level, std::string_view line) {
            if (line.find(kRestartReason) != std::string_view::npos) {
                heard = true;
            }
        });
        // clang-format on

        const bool launched = Player::launchProcess(core::Kernel::Phase::Early);
        listener.stop();
        if (launched) {
            return Outcome::Launched;
        }

        return Player::getExitStatus() == kRestartStatus && heard && Player::getKernel().isLaunched(core::Kernel::Phase::Early) && !Player::getKernel().isLaunched(core::Kernel::Phase::Platform) ? Outcome::Clean : Outcome::TestFailed;
    }

    inline static bool endsEarly = false;

    // Starts an app for a hold of the engine while the platform reports no window, as a car display or a media service that a car connects to does, and tells whether the app started without a window for the reason of the hold, and kept that reason once a window came.
    [[nodiscard]] static Outcome startWithoutWindow(const std::filesystem::path& userData) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!startProcess(platform)) {
            return Outcome::TestFailed;
        }

        const test::TemporaryDirectory folder;
        folder.write("haylen.json", R"({"name": "Car Map"})");
        std::string program = "haylen";
        std::string package = folder.getPath().string();
        std::array<char*, 2> arguments{program.data(), package.data()};
        create(arguments, [](const gpu::DeviceOptions&) { return std::make_unique<gpu::NullDevice>(); });
        core::LifetimeSource car;
        Player::getKernel().getEngineHolds().hold("car", car.getLifetime());
        Player::handleEvent({.type = Event::Type::WindowDetached});
        Player::initialize();
        Player::frame(1.0 / 60.0);
        if (startedEngines.size() != 1) {
            Player::cleanup();
            return Outcome::WindowlessStartMissed;
        }

        // The app starts without a window and never hears that it lost one.
        core::Engine& engine = *startedEngines.back();
        const bool windowless = !startedWithWindow.back() && heardDetaches == 0 && !engine.isWindowAttached() && engine.getLaunchReason() == "car" && engine.getAppState() == core::Engine::AppState::Background;
        Player::handleEvent({.type = Event::Type::WindowAttached});
        Player::frame(1.0 / 60.0);
        const bool attached = engine.isWindowAttached() && engine.getLaunchReason() == "car" && engine.getAppState() == core::Engine::AppState::Active;
        Player::cleanup();
        return windowless && attached ? Outcome::Clean : Outcome::WindowlessStartMissed;
    }

    // Plays an app while a runtime hands it events through the contract, a key from another thread and one that Haylen does not know, and tells whether the key reached the input of the app at its next frame while the other one was refused.
    [[nodiscard]] static Outcome postEvents(const std::filesystem::path& userData) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!startProcess(platform)) {
            return Outcome::TestFailed;
        }

        const test::TemporaryDirectory folder;
        folder.write("haylen.json", R"({"name": "Keys"})");
        std::string program = "haylen";
        std::string package = folder.getPath().string();
        std::array<char*, 2> arguments{program.data(), package.data()};
        create(arguments, [](const gpu::DeviceOptions&) { return std::make_unique<gpu::NullDevice>(); });
        Player::initialize();
        Player::frame(1.0 / 60.0);
        if (startedEngines.size() != 1) {
            Player::cleanup();
            return Outcome::EventsLost;
        }

        const EventQueueClient queue = RuntimeServices::require<EventQueueClient>(Player::getKernel());
        std::thread runtime([&queue] { queue.post({.type = EventQueueClient::Type::KeyDown, .key = "space"}); });
        runtime.join();
        Player::frame(1.0 / 60.0);
        const bool heard = startedEngines.back()->getService<input::Input>().isKeyDown(input::Key::Space);

        bool refused = false;
        try {
            queue.handle({.type = EventQueueClient::Type::KeyDown, .key = "hyperspace"});
        } catch (const core::ContractError& error) {
            refused = error.getResult() == HAYLEN_RESULT_INVALID;
        }

        Player::cleanup();
        return heard && refused ? Outcome::Clean : Outcome::EventsLost;
    }

    // Plays an app on a window whose scale changes while native views reserve edges in the units of the window, and tells whether the engine read the edges in framebuffer pixels at the scale of each frame.
    [[nodiscard]] static Outcome reserveEdges(const std::filesystem::path& userData) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!startProcess(platform)) {
            return Outcome::TestFailed;
        }

        const test::TemporaryDirectory folder;
        folder.write("haylen.json", R"({"name": "Banner"})");
        test::ScaledWindow window;
        window.setScale(2.0F);
        Process::getCurrent().setWindow(&window);
        std::string program = "haylen";
        std::string package = folder.getPath().string();
        std::array<char*, 2> arguments{program.data(), package.data()};
        create(arguments, [](const gpu::DeviceOptions&) { return std::make_unique<gpu::NullDevice>(); });
        Player::initialize();
        Process::getCurrent().getNativeOverlays().reserveInsets("banner", {.bottom = 50.0F});
        Player::frame(1.0 / 60.0);
        const bool doubled = startedEngines.size() == 1 && startedEngines.back()->getReservedInsets() == math::Insets{.bottom = 100.0F};

        window.setScale(3.0F);
        Player::frame(1.0 / 60.0);
        const bool tripled = startedEngines.size() == 1 && startedEngines.back()->getReservedInsets() == math::Insets{.bottom = 150.0F};

        Process::getCurrent().getNativeOverlays().releaseInsets("banner");
        Player::cleanup();
        Process::getCurrent().setWindow(nullptr);
        return doubled && tripled ? Outcome::Clean : Outcome::EdgesMisplaced;
    }

    // Drives the player through `haylen.core.Embedding` as the runtime of a port does, and tells whether the embedder heard the app start, finish its frame and stop, and paused and resumed it.
    [[nodiscard]] static Outcome driveThroughTheContract(const std::filesystem::path& userData) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!start(platform, false)) {
            return Outcome::TestFailed;
        }

        const core::EmbeddingClient embedding = RuntimeServices::require<core::EmbeddingClient>(Player::getKernel());
        if (!embedding.launch(core::EmbeddingClient::Phase::Early)) {
            return Outcome::TestFailed;
        }

        std::vector<core::EmbeddingClient::ReportKind> heard;
        // clang-format off
        embedding.listen(core::ContractCallback::make<core::EmbeddingClient::Report>([&heard](const core::EmbeddingClient::Report& report) {
            heard.push_back(report.kind);
        }), {.owner = test::Owners::make(Player::getKernel())});
        // clang-format on

        const test::TemporaryDirectory folder;
        folder.write("haylen.json", R"({"name": "Embedded"})");
        gpu::Devices::add(gpu::Api::Port, std::make_unique<PortDevices>([](const gpu::DeviceOptions&) { return std::make_unique<gpu::NullDevice>(); }), devices.getLifetime());
        const std::string package = folder.getPath().string();
        const std::array<HaylenString, 2> arguments{core::ContractValues::toC("haylen"), core::ContractValues::toC(package)};
        embedding.create({.arguments = arguments});
        embedding.start();
        embedding.frame(1.0 / 60.0);
        embedding.suspend();
        const bool paused = Player::isPaused();
        embedding.resume();
        const bool resumed = !Player::isPaused();
        embedding.destroy();

        const std::vector<core::EmbeddingClient::ReportKind> expected{core::EmbeddingClient::ReportKind::Started, core::EmbeddingClient::ReportKind::FrameFinished, core::EmbeddingClient::ReportKind::Stopped};
        return heard == expected && paused && resumed ? Outcome::Clean : Outcome::ReportsMissed;
    }

    // Plays an app whose GPU device stops working twice within moments, and tells whether the app went on with the same engine on a new device after the first loss, with nothing that the player held or pressed meanwhile, and ended with the status 1 once that replacement stopped working too. Both devices get the transactions of the window, through which the native views keep moving with the frames.
    [[nodiscard]] static Outcome loseDevices(const std::filesystem::path& userData) {
        const auto window = std::make_shared<TransactionWindow>();
        const auto platform = std::make_shared<Platform>(userData, window);
        if (!startProcess(platform)) {
            return Outcome::TestFailed;
        }

        const test::TemporaryDirectory folder;
        folder.write("haylen.json", R"({"name": "Lost Devices"})");
        std::vector<gpu::NullDevice*> made;
        std::string program = "haylen";
        std::string package = folder.getPath().string();
        std::array<char*, 2> arguments{program.data(), package.data()};
        // clang-format off
        create(arguments, [&made](const gpu::DeviceOptions&) {
            auto device = std::make_unique<gpu::NullDevice>();
            made.push_back(device.get());
            return device;
        });
        // clang-format on
        Player::initialize();
        Player::frame(1.0 / 60.0);
        if (made.size() != 1) {
            Player::cleanup();
            return Outcome::DeviceNotReplaced;
        }

        std::vector<std::string_view> states;
        core::EventBus& events = startedEngines.back()->getEvents();
        events.on<core::Engine::AppBackground>([&states](const core::Engine::AppBackground&, core::EventBus::Event&) { states.emplace_back("background"); }, {.owner = listeners.getLifetime()});
        events.on<core::Engine::AppActive>([&states](const core::Engine::AppActive&, core::EventBus::Event&) { states.emplace_back("active"); }, {.owner = listeners.getLifetime()});
        // The key goes down before the loss and its release never arrives, and a button goes down over the picture that stands still.
        const input::Input& input = startedEngines.back()->getService<input::Input>();
        Player::handleEvent({.type = Event::Type::KeyDown, .key = input::Key::W});
        const bool held = input.isKeyDown(input::Key::W);
        made.back()->lose();
        devicesReady = false;
        Player::frame(1.0 / 60.0);
        Player::handleEvent({.type = Event::Type::MouseDown});
        Player::setPaused(true);
        devicesReady = true;
        Player::frame(1.0 / 60.0);
        Player::setPaused(false);
        Player::frame(1.0 / 60.0);
        const bool ordered = states == std::vector<std::string_view>{"background", "active"};
        const bool released = held && !input.isKeyDown(input::Key::W) && !input.isMouseDown(input::MouseButton::Left);
        const bool replaced = ordered && released && made.size() == 2 && startedEngines.size() == 1 && Player::getEngine() == startedEngines.back() && Player::isPlaying();

        made.back()->lose();
        Player::frame(1.0 / 60.0);
        const bool ended = made.size() == 2 && Player::getEngine() == nullptr && Player::getExitStatus() == 1;
        const bool handed = handedTransactions == std::vector<const gpu::WindowTransactions*>(2, window->getTransactions());
        Player::cleanup();
        return replaced && ended && handed ? Outcome::Clean : Outcome::DeviceNotReplaced;
    }

    // Plays an app whose GPU finishes no more frames without a word, and tells whether the app goes on with the same engine on a new device and says so in the log.
    [[nodiscard]] static Outcome silenceDevice(const std::filesystem::path& userData) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!startProcess(platform)) {
            return Outcome::TestFailed;
        }

        const test::TemporaryDirectory folder;
        folder.write("haylen.json", R"({"name": "Silent Device"})");
        std::vector<gpu::NullDevice*> made;
        std::string program = "haylen";
        std::string package = folder.getPath().string();
        std::array<char*, 2> arguments{program.data(), package.data()};
        // clang-format off
        create(arguments, [&made](const gpu::DeviceOptions&) {
            auto device = std::make_unique<gpu::NullDevice>();
            made.push_back(device.get());
            return device;
        });
        // clang-format on
        Player::initialize();
        Player::frame(1.0 / 60.0);
        if (made.size() != 1) {
            Player::cleanup();
            return Outcome::DeviceNotReplaced;
        }

        bool told = false;
        test::LogListener listener([&told](core::Log::Level, std::string_view line) { told = told || line.find("The app goes on") != std::string_view::npos; });
        const std::size_t kept = gpu::DeviceOwner::getKeptCount();
        made.back()->fallSilent();
        Player::frame(1.0 / 60.0);
        Player::frame(1.0 / 60.0);
        const bool replaced = told && made.size() == 2 && gpu::DeviceOwner::getKeptCount() == kept + 1 && startedEngines.size() == 1 && Player::getEngine() == startedEngines.back() && Player::isPlaying();
        Player::cleanup();
        return replaced ? Outcome::Clean : Outcome::DeviceNotReplaced;
    }

    // Starts an app again while the page that plays it pauses it and the platform has no GPU device ready yet, and tells whether it plays once the device is ready, and whether an app after it that no graphics API starts for ends with one failure in the log.
    [[nodiscard]] static Outcome restartPaused(const std::filesystem::path& userData) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!startProcess(platform)) {
            return Outcome::TestFailed;
        }

        const test::TemporaryDirectory folder;
        folder.write("haylen.json", R"({"name": "Paused App"})");
        bool broken = false;
        std::string program = "haylen";
        std::string package = folder.getPath().string();
        std::array<char*, 2> arguments{program.data(), package.data()};
        // clang-format off
        create(arguments, [&broken](const gpu::DeviceOptions&) {
            if (broken) {
                throw std::runtime_error("The GPU of the test makes no more devices.");
            }

            return std::make_unique<gpu::NullDevice>();
        });
        // clang-format on
        Player::initialize();
        Player::frame(1.0 / 60.0);
        Player::setPaused(true);
        devicesReady = false;
        Player::restart();
        Player::frame(1.0 / 60.0);
        const bool waited = startedEngines.size() == 1 && Player::getEngine() == nullptr;
        devicesReady = true;
        Player::frame(1.0 / 60.0);
        const bool started = startedEngines.size() == 2 && Player::isPlaying() && !Player::isPaused();

        broken = true;
        int failures = 0;
        // clang-format off
        const test::LogListener listener([&failures](core::Log::Level, std::string_view line) {
            failures += line.find(GraphicsStartup::kFailure) != std::string_view::npos ? 1 : 0;
        });
        // clang-format on
        Player::restart();
        Player::frame(1.0 / 60.0);
        Player::frame(1.0 / 60.0);
        const bool ended = Player::getEngine() == nullptr && failures == 1;
        Player::cleanup();
        return waited && started && ended ? Outcome::Clean : Outcome::NextAppMissed;
    }

    // Plays an app, and tells whether its GPU device keeps its pipelines in the cache folder of the app, under the version of the app.
    [[nodiscard]] static Outcome placePipelines(const std::filesystem::path& userData) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!startProcess(platform)) {
            return Outcome::TestFailed;
        }

        const test::TemporaryDirectory folder;
        folder.write("haylen.json", R"({"identifier": "com.haylen.app.pipelines", "version": "2.5.0", "build": 41})");
        std::optional<gpu::PipelineFile::Location> location;
        std::string program = "haylen";
        std::string package = folder.getPath().string();
        std::array<char*, 2> arguments{program.data(), package.data()};
        // clang-format off
        create(arguments, [&location](const gpu::DeviceOptions& options) {
            location = options.pipelineCache;
            return std::make_unique<gpu::NullDevice>();
        });
        // clang-format on
        Player::initialize();
        Player::cleanup();
        const bool placed = location && location->folder == userData / "cache" / "com.haylen.app.pipelines" / "pipelines" && location->build.starts_with("2.5.0 41 ");
        return placed ? Outcome::Clean : Outcome::PipelinesMisplaced;
    }

    // Plays an app while its GPU holds the frames, and tells whether the frames it held played and drew nothing and handed their seconds to the frame that played once the GPU let them go on.
    [[nodiscard]] static Outcome holdFrames(const std::filesystem::path& userData) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!startProcess(platform)) {
            return Outcome::TestFailed;
        }

        const test::TemporaryDirectory folder;
        folder.write("haylen.json", R"({"name": "Held Frames"})");
        gpu::NullDevice* device = nullptr;
        std::string program = "haylen";
        std::string package = folder.getPath().string();
        std::array<char*, 2> arguments{program.data(), package.data()};
        // clang-format off
        create(arguments, [&device](const gpu::DeviceOptions&) {
            auto made = std::make_unique<gpu::NullDevice>();
            device = made.get();
            return made;
        });
        // clang-format on
        Player::initialize();
        Player::frame(1.0 / 60.0);
        if (device == nullptr || startedEngines.size() != 1) {
            Player::cleanup();
            return Outcome::HeldTimeLost;
        }

        const core::FrameClock& clock = startedEngines.back()->getClock();
        const std::uint64_t played = clock.getFrameIndex();
        device->holdFrames(true);
        Player::frame(1.0 / 60.0);
        Player::frame(1.0 / 60.0);
        const bool held = clock.getFrameIndex() == played && !Player::isDrawing();

        device->holdFrames(false);
        Player::frame(1.0 / 60.0);
        const bool carried = clock.getFrameIndex() == played + 1 && std::abs(clock.getUnscaledDelta() - (3.0 / 60.0)) < 1.0e-9;
        Player::cleanup();
        return held && carried ? Outcome::Clean : Outcome::HeldTimeLost;
    }

    // Plays an app on a window whose drawable grows and then loses its pixels, and tells whether the device took the grown drawable and kept it while the window had no area.
    [[nodiscard]] static Outcome followSurface(const std::filesystem::path& userData) {
        const auto window = std::make_shared<ResizedWindow>();
        const auto platform = std::make_shared<Platform>(userData, window);
        if (!startProcess(platform)) {
            return Outcome::TestFailed;
        }

        const test::TemporaryDirectory folder;
        folder.write("haylen.json", R"({"name": "Resized"})");
        gpu::NullDevice* device = nullptr;
        std::string program = "haylen";
        std::string package = folder.getPath().string();
        std::array<char*, 2> arguments{program.data(), package.data()};
        // clang-format off
        create(arguments, [&device](const gpu::DeviceOptions&) {
            auto made = std::make_unique<gpu::NullDevice>();
            device = made.get();
            return made;
        });
        // clang-format on
        Player::initialize();
        Player::frame(1.0 / 60.0);
        if (device == nullptr) {
            Player::cleanup();
            return Outcome::SurfaceNotFollowed;
        }

        window->resize(kGrownSide);
        Player::handleEvent({.type = Event::Type::Resized});
        const bool grown = device->getSurfaceSize().width == kGrownSide && device->getSurfaceSize().height == kGrownSide;

        window->resize(0);
        Player::handleEvent({.type = Event::Type::Resized});
        Player::frame(1.0 / 60.0);
        const bool kept = device->getSurfaceSize().width == kGrownSide;
        Player::cleanup();
        return grown && kept ? Outcome::Clean : Outcome::SurfaceNotFollowed;
    }

    // The side in pixels that the window of the test of resizes grows to.
    static constexpr std::int32_t kGrownSide = 96;

    // Plays an app that launches a folder without files, and tells whether the launched app shows its failure and whether a page that runs its project again then plays the first app with nothing to return to.
    [[nodiscard]] static Outcome restartLauncher(const std::filesystem::path& userData) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!startProcess(platform)) {
            return Outcome::TestFailed;
        }

        const test::TemporaryDirectory launcher;
        launcher.write("haylen.json", R"({"name": "Launcher"})");
        const test::TemporaryDirectory launched;
        std::string program = "haylen";
        std::string package = launcher.getPath().string();
        std::array<char*, 2> arguments{program.data(), package.data()};
        create(arguments, [](const gpu::DeviceOptions&) { return std::make_unique<gpu::NullDevice>(); });
        Player::initialize();
        Player::frame(1.0 / 60.0);
        startedEngines.back()->requestLaunch({.package = launched.getPath()});
        Player::frame(1.0 / 60.0);
        Player::frame(1.0 / 60.0);
        const core::Engine* shown = Player::getEngine();
        const bool failed = Player::isPlaying() && shown->isLaunched() && shown->getError() != nullptr;

        Player::restart();
        Player::frame(1.0 / 60.0);
        const core::Engine* running = Player::getEngine();
        const bool returned = startedEngines.size() == 2 && running == startedEngines.back() && running->getConfig().name == "Launcher" && !running->isLaunched();
        Player::cleanup();
        return failed && returned ? Outcome::Clean : Outcome::LaunchedAppKept;
    }

    // Plays a file that is no zip file, and tells whether each restart shows why the package does not open until the file holds an app, which the next restart then plays.
    [[nodiscard]] static Outcome reopenPackage(const std::filesystem::path& userData) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!startProcess(platform)) {
            return Outcome::TestFailed;
        }

        const test::TemporaryDirectory folder;
        folder.write("app.zip", "No zip file starts like this.");
        const std::filesystem::path file = folder.getPath() / "app.zip";
        std::string program = "haylen";
        std::string package = file.string();
        std::array<char*, 2> arguments{program.data(), package.data()};
        create(arguments, [](const gpu::DeviceOptions&) { return std::make_unique<gpu::NullDevice>(); });
        Player::initialize();
        Player::frame(1.0 / 60.0);
        const bool refused = showsRefusedPackage("app.zip");

        Player::restart();
        Player::frame(1.0 / 60.0);
        const bool refusedAgain = showsRefusedPackage("app.zip");

        const std::string manifest = R"({"name": "Repaired"})";
        test::ZipArchives::write(file, {{.name = "haylen.json", .bytes = std::vector<std::uint8_t>(manifest.begin(), manifest.end())}});
        Player::restart();
        Player::frame(1.0 / 60.0);
        const core::Engine* running = Player::getEngine();
        const bool repaired = running->getError() == nullptr && running->getConfig().name == "Repaired";
        Player::cleanup();
        return refused && refusedAgain && repaired ? Outcome::Clean : Outcome::PackageNotReopened;
    }

    // Whether the app that plays shows that the package file of the name is damaged.
    [[nodiscard]] static bool showsRefusedPackage(std::string_view name) {
        const core::AppError* error = Player::getEngine()->getError();
        return error != nullptr && std::string_view(error->what()).find("\"" + std::string(name) + "\" is damaged") != std::string_view::npos;
    }

    // Plays an app whose files the embedder edits, as a page does, while it launched another app, and tells whether the next start of the first app plays the edited files and whether a file written while it plays reaches it.
    [[nodiscard]] static Outcome editFiles(const std::filesystem::path& userData) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!startProcess(platform)) {
            return Outcome::TestFailed;
        }

        const test::TemporaryDirectory first;
        first.write("haylen.json", R"({"name": "First"})");
        const test::TemporaryDirectory launched;
        launched.write("haylen.json", R"({"name": "Launched"})");
        std::string program = "haylen";
        std::string package = first.getPath().string();
        std::array<char*, 2> arguments{program.data(), package.data()};
        create(arguments, [](const gpu::DeviceOptions&) { return std::make_unique<gpu::NullDevice>(); }, {.overlaysEveryPackage = true});
        Player::initialize();
        Player::frame(1.0 / 60.0);
        startedEngines.back()->requestLaunch({.package = launched.getPath()});
        Player::frame(1.0 / 60.0);
        Player::frame(1.0 / 60.0);
        const bool launchedPlays = Player::getEngine()->getConfig().name == "Launched";

        Player::getOverlay().setFile("haylen.json", test::TestFiles::bytes(R"({"name": "Edited"})"));
        Player::restart();
        Player::frame(1.0 / 60.0);
        const core::Engine* running = Player::getEngine();
        const bool restarted = running->getConfig().name == "Edited" && !running->isLaunched();

        Player::getOverlay().setFile("content/note.txt", test::TestFiles::bytes("Written while it plays."));
        const bool reached = Player::getEngine()->getPackage().exists("content/note.txt");
        Player::cleanup();
        return launchedPlays && restarted && reached ? Outcome::Clean : Outcome::EditsMissed;
    }

    // Plays an app that launches another, and tells whether back stayed with the first app until it played its first frame, went to the system only from the root of the first app while it did not take back, and whether the launched app kept playing through presses of back, those of a back callback included.
    [[nodiscard]] static Outcome routeBacks(const std::filesystem::path& userData) {
        const auto platform = std::make_shared<Platform>(userData);
        if (!startProcess(platform)) {
            return Outcome::TestFailed;
        }

        const test::TemporaryDirectory launcher;
        launcher.write("haylen.json", R"({"name": "Launcher"})");
        const test::TemporaryDirectory launched;
        launched.write("haylen.json", R"({"name": "Launched"})");
        std::string program = "haylen";
        std::string package = launcher.getPath().string();
        std::array<char*, 2> arguments{program.data(), package.data()};
        create(arguments, [](const gpu::DeviceOptions&) { return std::make_unique<gpu::NullDevice>(); });
        Player::initialize();
        const bool startingKeeps = startedEngines.size() == 1 && !Player::isBackToSystem();
        Player::frame(1.0 / 60.0);
        if (startedEngines.size() != 1) {
            Player::cleanup();
            return Outcome::BackMisrouted;
        }

        core::Engine& root = *startedEngines.back();
        const bool rootLeaves = Player::isBackToSystem() && Player::routeBack(true) == Player::Back::System && Player::routeBack(false) == Player::Back::System;
        root.setBackLeavesApp(false);
        const bool rootKeeps = !Player::isBackToSystem() && Player::routeBack(true) == Player::Back::App && Player::routeBack(false) == Player::Back::App;
        root.setBackLeavesApp(true);

        root.requestLaunch({.package = launched.getPath()});
        Player::frame(1.0 / 60.0);
        Player::frame(1.0 / 60.0);
        const bool launchedKeeps = startedEngines.size() == 2 && !Player::isBackToSystem() && Player::routeBack(true) == Player::Back::App && Player::routeBack(false) == Player::Back::App;

        Player::postBack();
        for (int frame = 0; frame < kPlayedFrames; ++frame) {
            Player::frame(1.0 / 60.0);
        }

        const bool stillPlaying = startedEngines.size() == 2 && startedEngines.back()->isRunning();
        Player::cleanup();
        if (!startingKeeps) {
            return Outcome::BackLeftStartingApp;
        }

        if (!rootLeaves || !rootKeeps || !launchedKeeps) {
            return Outcome::BackMisrouted;
        }

        return stillPlaying ? Outcome::Clean : Outcome::BackLeftLaunchedApp;
    }
};

// A runtime of a port hands the app its events through the contract from any thread, as the runtimes of the engine hand them to the player directly.
TEST_F(PlayerTest, HandsTheAppTheEventsThatARuntimePostsThroughTheContract) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(postEvents))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// Every engine adds the plugins of the contract that the program links in after the built-ins, which the section "engine" of "haylen.json" removes like any plugin.
TEST_F(PlayerTest, AddsThePluginsThatTheProgramLinksIn) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(addAppPlugins))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(removeAppPlugins))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// A player whose creation fails lets go of everything it made, so the process ends without a player to clean up.
TEST_F(PlayerTest, LeavesNothingOfAPlayerWhoseCreationFailed) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(createOnFailingPlatform))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// Native views reserve edges in the units that the system gives the window, which the engine reads in framebuffer pixels at the scale that the window has in each frame.
TEST_F(PlayerTest, ReadsTheEdgesThatNativeOverlaysReserveAtTheScaleOfTheWindow) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(reserveEdges))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// A single press of back never ends a launched app, which hears it as escape and leaves only through the hold of the player, while back stays with an app that starts until its first frame decided whether it takes back and leaves the first app from its root as the platform asks.
TEST_F(PlayerTest, KeepsALaunchedAppThroughEveryPressOfBack) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(routeBacks))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// An embedder that drives the player through the contract, as the runtime of a port does, hears every app start, finish its frames and stop, and pauses and resumes it.
TEST_F(PlayerTest, PlaysAnAppThatTheEmbedderDrivesThroughTheContract) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(driveThroughTheContract))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// A launched folder without files fails like any package that cannot play, and what runs the project of the process again, such as a page, plays its first app instead of the one that it launched.
TEST_F(PlayerTest, PlaysTheFirstAppAgainWhateverAppItLaunched) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(restartLauncher))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// The files that a page writes belong to the first app of the process, whatever app plays, and reach it both at its next start and while it plays.
TEST_F(PlayerTest, PlaysTheFilesThatAnEmbedderWroteBehindALaunchedApp) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(editFiles))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// A person who repairs a package that did not open restarts the app from its error screen, which tells the same reason until the package opens.
TEST_F(PlayerTest, OpensThePackageThatDidNotOpenAgainWithEveryRestart) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(reopenPackage))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// A GPU device that stops working gives way to a replacement at the start of the next frame, on which the app goes on with its state and hears what it missed in its order, and a replacement that stops working within moments ends the app with the status 1.
TEST_F(PlayerTest, GoesOnWithTheAppOnTheReplacementOfALostDevice) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(loseDevices))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// A GPU that hung may finish no more frames and never tell, and the app still goes on with a new device instead of waiting for good.
TEST_F(PlayerTest, GoesOnWithANewDeviceOnceTheGpuFinishesNoMoreFrames) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(silenceDevice))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// A page pauses the app that plays, not the one that takes its place, which starts as soon as the platform has its GPU device, and an app that no graphics API starts for fails once.
TEST_F(PlayerTest, StartsTheNextAppAfterAPausedOneAndFailsOnceWithoutAGraphicsApi) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(restartPaused))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// The pipelines that a device compiled are data of the app that the system may delete, and an app that was updated never reads those of its earlier build.
TEST_F(PlayerTest, KeepsThePipelinesOfAnAppInItsCacheFolder) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(placePipelines))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// A frame that the GPU cannot take yet plays nothing, and the next frame that plays takes its seconds, so the app keeps the time of the refreshes it skipped.
TEST_F(PlayerTest, HandsTheSecondsOfTheFramesThatTheGpuHeldToTheNextFrame) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(holdFrames))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// The swapchain follows the drawable of the window as it resizes, and keeps the last size with pixels while the window has none.
TEST_F(PlayerTest, ResizesTheDeviceToTheSurfaceOfTheWindow) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(followSurface))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// Every platform reads the events of a frame after the frame before it returned, so each frame that presented ends with a wait for the display, and input reaches the screen as soon as the display allows.
TEST_F(PlayerTest, WaitsForTheDisplayAfterEveryFrameThatPresented) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(playFrames))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// A plugin of the process that ends the process while it launches ends it before the first app with its status, and its reason reaches the log.
TEST_F(PlayerTest, EndsTheProcessThatAPluginOfTheProcessEndsWhileItLaunches) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(endEarly))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

// A hold of the process starts an app without a window, which reads the reason of the hold as the reason it started and keeps running once a window comes.
TEST_F(PlayerTest, StartsAnAppWithoutAWindowForAHoldOfTheEngine) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(std::exit(static_cast<int>(runWithUserData(startWithoutWindow))), ::testing::ExitedWithCode(static_cast<int>(Outcome::Clean)), "");
}

} // namespace haylen::platform

// The player of these tests makes the app of a test application, as an app makes its own, which records the engine of each app it starts.
std::unique_ptr<haylen::core::Application> haylen::core::Application::create() {
    return std::make_unique<haylen::test::TestApplication>([](Engine& engine) { haylen::platform::PlayerTest::recordStart(engine); });
}

void haylen::core::Application::configureProcess(haylen::core::PluginSet& set) {
    haylen::platform::PlayerTest::addProcessPlugins(set);
}

// The program links in the counter of C as the plugin of its apps, as the generated project of an app links in the plugins of its native libraries.
std::span<const haylen::core::AppPlugins::Entry> haylen::core::AppPlugins::getEntries() {
    static constexpr std::array<Entry, 1> kEntries{Entry{.id = "c-counter", .entry = &haylen_plugin_c_counter}};
    return kEntries;
}

// The program links no native library into its apps, whose tests load the test library at run time.
void haylen::platform::AppNativeLibraries::add(haylen::platform::NativeLibraries&) {}
