#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/core/Application.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/port/Services.hpp"
#include "platform/EmbeddingService.hpp"
#include "platform/EventQueueService.hpp"
#include "platform/NativeRepliesService.hpp"
#include "platform/NativeViews.hpp"
#include "platform/RuntimePlugin.hpp"
#include "platform/Services.hpp"
#include "platform/SystemStateService.hpp"

namespace haylen::platform {

class Player;

// The process that plays apps, which holds what outlives every app of the process: the services of the platform, what the system reported, the events that other threads post, the native views of plugins, the kernel with the plugin of the runtime and the player. The entry file of each platform folder and every port start it first, and one process lives at a time, so its parts reach it through `getCurrent`. The process of an executable lives until the process exits, since other threads may still use it then.
class Process final {
  public:
    // What the entry file tells of its runtime: the name of its plugin `haylen.platform.<name>`, the functions that add the services of its capabilities to that plugin before the services of the platform exist, and the function that creates the services of its platform, whose provisions the plugin provides too. The application of every app and the plugins of the process come from the functions that the executable defines, unless the runtime names others, such as a test that plays an application of its own.
    struct Runtime {
        std::string_view name;
        std::vector<void (*)(RuntimePlugin& runtime)> capabilities;
        std::function<port::Services()> createServices;
        std::function<std::unique_ptr<core::Application>()> createApplication = &core::Application::create;
        std::function<void(core::PluginSet& set)> configureProcess = &core::Application::configureProcess;
    };

    // Starts the process with the plugin of the runtime, the services of its capabilities and the services of its platform, which the first launch phase starts, and provides the player as `haylen.core.Embedding`. Throws `std::logic_error` while another process lives, and `std::invalid_argument` as `Services::install` describes.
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

    // Makes the application of the next app that the player starts.
    [[nodiscard]] std::unique_ptr<core::Application> createApplication() const {
        return applications();
    }

    // Adds the plugins of the process after the plugin of the runtime.
    void configureProcess(core::PluginSet& set) const {
        processPlugins(set);
    }

    // The services of the platform as the player reaches them.
    [[nodiscard]] Services& getServices() noexcept {
        return services;
    }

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

    // What the native parts of plugins answer, which the plugin of the runtime provides as `haylen.platform.NativeReplies`.
    [[nodiscard]] NativeRepliesService& getNativeReplies() noexcept {
        return nativeReplies;
    }

    // The native views of plugins over the app, which the platform services update from any thread, so a reservation or a cover outlives the apps that restart under it.
    [[nodiscard]] NativeViews& getNativeViews() noexcept {
        return nativeViews;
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

    // The services outlive the kernel, whose plugins provide them until they stop.
    Services services;
    SystemStateService systemState;
    EventQueueService eventQueue;
    EmbeddingService embedding;
    NativeRepliesService nativeReplies;
    NativeViews nativeViews;
    core::Kernel kernel;
    std::unique_ptr<core::Plugin> runtimePlugin;
    std::function<std::unique_ptr<core::Application>()> applications;
    std::function<void(core::PluginSet& set)> processPlugins;
    std::unique_ptr<Player> player;
    std::mutex postedMutex;
    std::vector<Event> posted;
    int backPresses = 0;
    int exitStatus = 0;
    bool ended = false;
    bool launchForwarded = false;
};

} // namespace haylen::platform
