#pragma once

#include <atomic>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/DevicesService.hpp"
#include "haylen/core/AppPlugins.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "haylen/platform/native/AppNativeLibraries.hpp"
#include "haylen/platform/native/NativeLibraries.hpp"
#include "platform/BridgeHandlersService.hpp"
#include "platform/ConsoleRelay.hpp"
#include "platform/CoversService.hpp"
#include "platform/DataViewsService.hpp"
#include "platform/NativeOverlays.hpp"
#include "platform/NativeRepliesService.hpp"
#include "platform/ProvidedDisplays.hpp"
#include "platform/ScreenOpenersService.hpp"
#include "platform/StreamsService.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/EmbeddingService.hpp"
#include "runtime/EventQueueService.hpp"
#include "runtime/FrameDriverService.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/NoticesService.hpp"
#include "runtime/RuntimeCapabilities.hpp"
#include "runtime/RuntimePlugin.hpp"
#include "runtime/native/PluginLibraries.hpp"

namespace haylen::io {
class Package;
}

namespace haylen::platform {

class Player;

// The process that plays apps, which holds what outlives every app of the process: what the system reported, the events that other threads post, the native views of plugins, the kernel with the plugin of the runtime and the player. The entry file of each platform folder and every port start it first, and one process lives at a time, so its parts reach it through `getCurrent`. The process of an executable lives until the process exits, since other threads may still use it then.
class Process final {
  public:
    // What the entry file tells of its runtime: the name of its plugin `haylen.platform.<name>`, the function that provides the services of its capabilities on that plugin, with the system, the folders of user data and the displays that every platform provides, and hands it how the runtime follows the system, and the function that opens the package that ships with the app. The application of every app, the plugins of the contract and the native libraries that the app links in and the plugins of the process come from the functions that the executable defines, unless the runtime names others, such as a test that plays an application of its own.
    struct Runtime {
        std::string_view name;
        std::function<void(RuntimePlugin& runtime)> provide;

        // Opens the package that ships with the app, which plays when the command line names none, with the local content store of a protected release apart from the user data and in a place the system does not back up. Throws `std::runtime_error` with a sentence that says where it looked.
        std::function<std::shared_ptr<io::Package>()> openBundledPackage;

        // Opens the folder `licenses` of the product with the notices of what the app ships, which a worker calls when the app reads them first. A runtime without it provides `haylen.platform.Notices` itself, such as the one of the web, which downloads the files, or leaves the app without its licenses. Throws `std::runtime_error` with a sentence that says what is missing.
        std::function<std::shared_ptr<io::Package>()> openNotices{};

        std::function<std::unique_ptr<core::Application>()> createApplication = &core::Application::create;
        std::function<void(core::PluginSet& set)> configureProcess = &core::Application::configureProcess;
        std::function<std::span<const core::AppPlugins::BuiltIn>()> builtIns = &core::AppPlugins::getBuiltIns;
        std::function<std::span<const core::AppPlugins::Entry>()> appPlugins = &core::AppPlugins::getEntries;
        std::function<void(NativeLibraries& libraries)> nativeLibraries = &AppNativeLibraries::add;

        // Why an engine starts for the window of the runtime, which scripts read as `haylen.launchReason()`, such as `server` for a window that no person sees.
        std::string_view windowLaunchReason = core::Engine::kWindowLaunchReason;

        // Picks the frames per second that the runtime plays for the rate that the app asks for, where an app that asks for 0 leaves it to the runtime, such as the ticks of a dedicated server. A runtime without it plays the rate that the app asks for.
        std::function<int(int asked)> pickFrameRate{};

        // What tells the moment of the input of the app, for a runtime whose frames do not follow the time that passes.
        InputClock::Source inputClock = &InputClock::now;

        // Which product of the app the process runs, which scripts read as `haylen.appVariant()`, such as the App Clip that an iOS bundle declares with its key `NSAppClip`.
        core::Engine::AppVariant appVariant = core::Engine::AppVariant::App;
    };

    // Starts the process with the plugin of the runtime and the services of its capabilities, which the first launch phase starts, and provides the player as `haylen.core.Embedding`. Throws `std::logic_error` while another process lives, and `std::invalid_argument` when the runtime provides no system, folders of user data or displays, or opens no bundled package.
    explicit Process(const Runtime& runtime);

    // Ends the player and the plugins of the process, and lets the next process start.
    ~Process();

    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;
    Process(Process&&) = delete;
    Process& operator=(Process&&) = delete;

    // Checks the instructions of the processor and starts the process of the executable, which lives until the process exits. Returns the sentence that names the instructions that the processor lacks, which the entry shows the person the way its platform shows a failure before any window, and then ends the process with the status 1.
    [[nodiscard]] static std::optional<std::string_view> start(const Runtime& runtime);

    // The process that lives. Throws `std::logic_error` before a process started.
    [[nodiscard]] static Process& getCurrent();

    // The kernel of the process, which every app of the process stands on.
    [[nodiscard]] core::Kernel& getKernel() noexcept {
        return kernel;
    }

    // Hands over the plugin of the runtime, which joins the plugins of the process first, as the first launch phase configures them.
    [[nodiscard]] std::unique_ptr<core::Plugin> takeRuntime() noexcept {
        return std::move(runtimePlugin);
    }

    // Why an engine starts for the window of the runtime.
    [[nodiscard]] std::string_view getWindowLaunchReason() const noexcept {
        return windowLaunchReason;
    }

    [[nodiscard]] const InputClock::Source& getInputClock() const noexcept {
        return inputClock;
    }

    // The frames per second that the runtime plays for the rate that the app asks for.
    [[nodiscard]] int pickFrameRate(int asked) const {
        return framePicker ? framePicker(asked) : asked;
    }

    // Which product of the app the process runs.
    [[nodiscard]] core::Engine::AppVariant getAppVariant() const noexcept {
        return appVariant;
    }

    // Loads the libraries of the plugins of the app that the list names, which the program of the kernel gives the process or every engine of the process, by their scope, after the plugins that the executable links in. The player loads them before the first launch phase, which starts the plugins of the process. Throws `std::runtime_error` as `PluginLibraries::load` does.
    void loadPluginLibraries(const std::filesystem::path& list);

    // Loads the libraries of the plugins of the engine scope that the list names for the next app that the player loads, in place of those of the engine scope that a list named before, such as the plugins of a project of a web editor, while the app that plays keeps its own. Throws as `loadPluginLibraries` does and then changes nothing.
    void stagePluginLibraries(const std::filesystem::path& list);

    // Gives the engines that start from now on the plugins of the last `stagePluginLibraries`, if any, which the player calls before it adds the plugins of an app.
    void adoptPluginLibraries();

    // Adds the plugins of the process after the plugin of the runtime: the plugins of the contract of the process scope that the program links in or the player loaded, with the services that `haylen.json` chooses them for, and then those of `Application::configureProcess`.
    void configureProcess(core::PluginSet& set);

    // Opens the package that ships with the app, as the runtime describes.
    [[nodiscard]] std::shared_ptr<io::Package> openBundledPackage() const {
        return bundledPackage();
    }

    // Reads the notices of the app from a folder in place of the one of the product, which the player gets as `--licenses`. A runtime that downloads its notices keeps its own.
    void setNoticesFolder(const std::filesystem::path& folder);

    // What the system of the process reported, which the plugin of the runtime provides as `haylen.platform.SystemState` and which the runtime reports into from any thread.
    [[nodiscard]] SystemStateService& getSystemState() noexcept {
        return systemState;
    }

    // The events that a runtime posts through the contract, which the plugin of the runtime provides as `haylen.platform.EventQueue`.
    [[nodiscard]] EventQueueService& getEventQueue() noexcept {
        return eventQueue;
    }

    // The player of the process as `haylen.core.Embedding`, which the kernel provides from the start of the process, before the plugins of the process start, so a runtime launches them through it.
    [[nodiscard]] EmbeddingService& getEmbedding() noexcept {
        return embedding;
    }

    // The driver that decides when the frames of the app start, as the plugins of the process wrap it, which the runtime asks at every frame that the platform offers. The plugin of the runtime provides the driver of the engine as `haylen.platform.FrameDriver`. Throws `std::logic_error` before the plugins of the process started.
    [[nodiscard]] FrameDriverClient getFrameDriver();

    // What the native parts of plugins answer, which the plugin of the runtime provides as `haylen.platform.NativeReplies`.
    [[nodiscard]] NativeRepliesService& getNativeReplies() noexcept {
        return nativeReplies;
    }

    // The console requests of the development server and the web page, which wait for the engine that runs.
    [[nodiscard]] ConsoleRelay& getConsoleRelay() noexcept {
        return consoleRelay;
    }

    // The handlers of the calls of apps and the openers of the screens of plugins that plugins add through the contract, which the plugin of the runtime provides as `haylen.platform.BridgeHandlers` and `haylen.platform.ScreenOpeners`.
    [[nodiscard]] BridgeHandlersService& getBridgeHandlers() noexcept {
        return bridgeHandlers;
    }
    [[nodiscard]] ScreenOpenersService& getScreenOpeners() noexcept {
        return screenOpeners;
    }

    // The native libraries that the app links in and those that its apps loaded, which stay loaded for the rest of the process.
    [[nodiscard]] NativeLibraries& getNativeLibraries() noexcept {
        return nativeLibraries;
    }

    // The video and audio streams that the native parts of plugins open, which outlive the apps that restart in the process.
    [[nodiscard]] PluginStreams& getPluginStreams() noexcept {
        return pluginStreams;
    }

    // The displays that plugins provide, which last for the whole process.
    [[nodiscard]] ProvidedDisplays& getProvidedDisplays() noexcept {
        return providedDisplays;
    }

    // The instances of the capabilities of the runtime, which the calls of the system without a data pointer reach.
    [[nodiscard]] const RuntimeCapabilities& getCapabilities() const noexcept {
        return capabilities;
    }

    // The window of the platform layer, which it installs before the system creates it and removes once it closed, and which services on other threads read.
    [[nodiscard]] NativeWindow* getWindow() const noexcept {
        return window.load();
    }
    void setWindow(NativeWindow* value) noexcept {
        window.store(value);
    }

    // The native views of plugins over the app, which the platform services update from any thread, so a reservation or a cover outlives the apps that restart under it.
    [[nodiscard]] NativeOverlays& getNativeOverlays() noexcept {
        return nativeOverlays;
    }

    // The player of the process, which the runtime creates once its window can open and which ends with the window.
    [[nodiscard]] Player* getPlayer() const noexcept {
        return player.get();
    }
    void setPlayer(std::unique_ptr<Player> value) noexcept;

    // Queues an event of the window or the platform, or a press of the back button of the platform, from any thread or from inside a call of the engine. The player hands them to the app at the start of its next frame.
    void postEvent(Event event);
    void postBack();
    [[nodiscard]] std::vector<Event> takePostedEvents();
    [[nodiscard]] int takeBackPresses();

    // The status that the process exits with: the status the last app quit with, or the one of a plugin of the process that ended it.
    [[nodiscard]] int getExitStatus() const noexcept {
        return exitStatus;
    }
    void setExitStatus(int value) noexcept {
        exitStatus = value;
    }

    // Whether the process ended before its first app, because a plugin of the process asked for it or could not start.
    [[nodiscard]] bool isEnded() const noexcept {
        return ended;
    }
    void end(int status) noexcept {
        exitStatus = status;
        ended = true;
    }

    // Whether the link that launched the process went to the instance of the app that runs already, so this process plays nothing.
    [[nodiscard]] bool isLaunchForwarded() const noexcept {
        return launchForwarded;
    }
    void setLaunchForwarded() noexcept {
        launchForwarded = true;
    }

  private:
    static Process* current;

    static void checkRequired(const RuntimePlugin& runtime);
    void addPlugins(std::span<const core::AppPlugins::Entry> plugins);

    // The services and the capabilities outlive the kernel, whose plugins provide them until they stop.
    RuntimeCapabilities capabilities;
    SystemStateService systemState;
    EventQueueService eventQueue;
    EmbeddingService embedding;
    FrameDriverService frameDriver;
    ConsoleRelay consoleRelay;
    NativeLibraries nativeLibraries;
    PluginStreams pluginStreams;
    ProvidedDisplays providedDisplays;
    NativeOverlays nativeOverlays{&NativeWindow::getScale};
    StreamsService streams{pluginStreams};
    CoversService covers{nativeOverlays};
    DataViewsService dataViews;
    std::optional<NoticesService> notices;
    core::Kernel kernel;

    // The registries end their entries through the owners of the kernel, so they go before the kernel, once its shutdown ended the owners.
    NativeRepliesService nativeReplies{core::Owners(kernel)};
    BridgeHandlersService bridgeHandlers;
    ScreenOpenersService screenOpeners;
    gpu::DevicesService devices{core::Owners(kernel)};
    std::unique_ptr<core::Plugin> runtimePlugin;
    std::function<std::shared_ptr<io::Package>()> bundledPackage;
    std::function<void(core::PluginSet& set)> processPlugins;
    std::string windowLaunchReason;
    std::function<int(int asked)> framePicker;
    InputClock::Source inputClock;
    core::Engine::AppVariant appVariant;
    PluginLibraries pluginLibraries;

    // How many plugins of the engine scope the executable links in, which stay in front of those of the libraries.
    std::size_t linkedAppPlugins = 0;
    std::optional<std::vector<core::AppPlugins::Entry>> stagedPlugins;
    std::unique_ptr<Player> player;
    std::atomic<NativeWindow*> window = nullptr;
    std::mutex postedMutex;
    std::vector<Event> posted;
    int backPresses = 0;
    int exitStatus = 0;
    bool ended = false;
    bool launchForwarded = false;
};

} // namespace haylen::platform
