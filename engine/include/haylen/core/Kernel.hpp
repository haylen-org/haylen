#pragma once

#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/AppPlugins.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

class Application;
class Applications;
class BackgroundTasks;
class EngineHolds;
class LifetimesService;
class PluginScope;
class PluginSet;
class ServiceRegistry;

// The kernel of the process, which every engine of the process stands on: the names, the log, the accounting of memory, the plugins of the process with their services, and the events that those plugins publish for the engine of the window that runs. The platform runtime configures it with the plugins of the process and runs its launch phases at the points of the platform that they name, so the plugins of the process start once and outlive every engine.
class Kernel final {
  public:
    // The launch phases in the order they run: before anything else, once the application object of the platform exists, and right before the first engine.
    enum class Phase : std::uint8_t {
        Early,
        Platform,
        Ready,
    };

    // The end of the process that a plugin of the process asked for while the process launched.
    struct Exit {
        int status = 0;
        std::string reason;
    };

    // What the program of the process gives the process and the engines of its apps, which the player and the embedded apps follow alike: the application of its apps of the kinds `lua` and `cpp`, the optional built-in plugins that it links, which every engine adds at their places among the built-ins, the plugins of the contract of the process scope, which join the plugins of the process after the plugin of the runtime, and those of the engine scope, which every engine adds after the built-ins, each of them those that the executable links in and then those of the libraries that the player loaded, and whether the frames of its apps may halt, such as at a breakpoint of the Lua debugger, which a page never lets them do.
    struct Program {
        std::function<std::unique_ptr<Application>()> createApplication{};
        std::vector<AppPlugins::BuiltIn> builtIns{};
        std::vector<AppPlugins::Entry> processPlugins;
        std::vector<AppPlugins::Entry> appPlugins{};
        bool framesHalt = false;
    };

    static constexpr std::string_view kService = "haylen.core.Kernel";

    Kernel();
    ~Kernel();
    Kernel(const Kernel&) = delete;
    Kernel& operator=(const Kernel&) = delete;

    // Names why the system forbids an app to end itself, so `haylen.core.Process.exit` answers `unsupported` with the sentence.
    void refuseExit(std::string reason);

    // Takes the plugins of the process, which the first launch phase starts. Throws `PluginSet::Error` for a set that cannot start.
    void configure(PluginSet set);

    // Runs every launch phase up to this one that has not run, the first one after the plugins of the process started, until a plugin asks to end the process.
    void launch(Phase phase);

    [[nodiscard]] bool isLaunched(Phase phase) const noexcept;

    // Ends the process once the launch hook or the start of the plugin of the process that asks returns, with the status and the reason that the log keeps. Throws `ContractError` with `HAYLEN_RESULT_UNSUPPORTED` where the system forbids it and with `HAYLEN_RESULT_INVALID` once the process launched.
    void exit(int status, std::string_view reason);
    [[nodiscard]] const std::optional<Exit>& getExit() const noexcept;

    // The holds that keep the engine of the process running, also without a window, which `haylen.core.Process.holdEngine` makes.
    [[nodiscard]] EngineHolds& getEngineHolds() noexcept;

    // The kinds of apps that the language runtimes of the process added, whose applications the player makes for their apps.
    [[nodiscard]] Applications& getApplications() noexcept;

    // The tasks that the system runs the app for in the background, which `haylen.core.BackgroundTasks` starts and which hold the engine.
    [[nodiscard]] BackgroundTasks& getBackgroundTasks() noexcept;

    // Stops the plugins of the process in reverse order and then ends the lifetime of the process, where the platform reports the end of the process, once the last engine ended.
    void shutdown() noexcept;

    // The lifetime of the process, which ends in `shutdown`, so a part of an engine that keeps something for the process, such as the threads of a library, lets go of it there and not with its engine. The system may end a process without telling it, such as an app of a phone, and then the lifetime never ends.
    [[nodiscard]] Lifetime getLifetime() const noexcept;

    // The owner of the contract that ends with the lifetime of the process, for what a part of the platform registers once and keeps for the process.
    [[nodiscard]] HaylenOwner getOwner();

    // Queues an event for the engine of the window that runs, or for the next one, from any thread, which no embedded app takes. The type registry of that engine knows the type, which the plugin of the process registers in the start of its part of the engine.
    template <typename T> void publish(T value) {
        post([value = std::move(value)](EventBus& events) { events.emit(value); });
    }

    // Delivers the events that the plugins of the process published since the last call, on the frame thread of the engine of the window that runs, and returns whether there were any. Every event reaches its listeners, also after one whose listener failed, whose exception goes to the report.
    bool deliver(EventBus& events, FunctionRef<void(const std::exception&)> report);

    [[nodiscard]] const HaylenKernel& getInterface() const noexcept;
    [[nodiscard]] bool provides(std::string_view service) const;
    [[nodiscard]] std::vector<std::string_view> getConfigSections() const;
    [[nodiscard]] ServiceRegistry& getServices() noexcept;

    // The program of the process, which the runtime of the platform describes before the first engine.
    [[nodiscard]] Program& getProgram() noexcept;

    // The owners of the process, which the services of the kernel and of every engine turn into the lifetimes of their registrations.
    [[nodiscard]] LifetimesService& getLifetimes() noexcept;

    // The plugins of the process that started, whose parts of the engine every engine starts with its own plugins.
    [[nodiscard]] PluginScope* getScope() noexcept;

  private:
    struct State;

    static void reportCheck(std::string_view message);
    static void stopPlugins(PluginScope& scope) noexcept;
    void post(std::function<void(EventBus&)> delivery);

    std::unique_ptr<State> state;
};

} // namespace haylen::core
