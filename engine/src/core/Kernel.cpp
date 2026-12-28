#include "haylen/core/Kernel.hpp"

#include <array>
#include <exception>
#include <format>
#include <functional>
#include <mutex>
#include <utility>

#include "content/KeyProvidersService.hpp"
#include "content/StoresService.hpp"
#include "core/kernel/ApplicationsService.hpp"
#include "core/kernel/BackgroundTasksService.hpp"
#include "core/kernel/LaunchPhaseNames.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "core/kernel/LogService.hpp"
#include "core/kernel/MemoryService.hpp"
#include "core/kernel/PluginParametersService.hpp"
#include "core/kernel/PluginScope.hpp"
#include "core/kernel/PluginsService.hpp"
#include "core/kernel/ProcessService.hpp"
#include "core/kernel/ServiceRegistry.hpp"
#include "gpu/DeviceRequestsService.hpp"
#include "haylen/content/KeyProvidersClient.hpp"
#include "haylen/content/StoresClient.hpp"
#include "haylen/core/Applications.hpp"
#include "haylen/core/ApplicationsClient.hpp"
#include "haylen/core/BackgroundTasks.hpp"
#include "haylen/core/BackgroundTasksClient.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EngineHolds.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/LogClient.hpp"
#include "haylen/core/MemoryClient.hpp"
#include "haylen/core/PluginParametersClient.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/PluginsClient.hpp"
#include "haylen/core/ProcessClient.hpp"
#include "haylen/gpu/DeviceRequestsClient.hpp"

namespace haylen::core {

struct Kernel::State {
    explicit State(Kernel& kernel) : lifetimes(toFrame(kernel)), log(lifetimes, toFrame(kernel)), process(kernel, lifetimes), keyProviders(lifetimes), stores(lifetimes), deviceRequests(lifetimes) {}

    // A callback of the contract that fails where no caller hears it, such as a sink of the log or the end of an owner, reaches the frame thread of the engine that runs as the failure of a delivery of the process.
    [[nodiscard]] static std::function<void(std::exception_ptr)> toFrame(Kernel& kernel) {
        // clang-format off
        return [&kernel](std::exception_ptr failure) {
            kernel.post([failure](EventBus&) { std::rethrow_exception(failure); });
        };
        // clang-format on
    }

    LifetimeSource lifetime;
    HaylenOwner owner = 0;
    ServiceRegistry services;
    LifetimesService lifetimes;

    // The plugins of the process, which are released after every service below let go of what they added, while an owner that a plugin still holds can end.
    std::optional<PluginSet> pluginSet;
    LogService log;
    MemoryService memory;
    PluginsService plugins;
    ProcessService process;
    EngineHolds engineHolds;
    BackgroundTasks backgroundTasks{engineHolds};
    BackgroundTasksService backgroundTasksService{backgroundTasks, lifetimes};
    Applications applications;
    std::unique_ptr<PluginScope> scope;
    Program program;
    PluginParametersService pluginParameters{program};

    // The providers of content keys leave before the plugins of the process go, so the engine releases each one while its plugin still holds it.
    content::KeyProvidersService keyProviders;
    content::StoresService stores;

    // The requesters of the GPU device leave before the plugins of the process go, so the engine releases each one while its plugin still holds it.
    gpu::DeviceRequestsService deviceRequests;

    // The kinds of apps of the language runtimes leave before the plugins of the process go, so no app of a runtime that stopped starts.
    ApplicationsService applicationsService{applications, lifetimes};
    std::array<bool, 3> launched{};
    bool launching = false;
    std::string refusal;
    std::optional<Exit> exit;
    std::mutex mutex;
    std::vector<std::function<void(EventBus&)>> published;
};

// A refused call of a function without errors reaches the log, and a debug build of the engine also checks the thread of every call that crosses the contract into its providers.
Kernel::Kernel() : state(std::make_unique<State>(*this)) {
    ContractChecks::setReporter(&Kernel::reportCheck);
#if !defined(NDEBUG)
    ContractChecks::setThreadCheck(true);
#endif

    ServiceRegistry& services = state->services;
    services.set(kService, {nullptr, this});
    services.set(LifetimesClient::kName, state->lifetimes.getObject());
    services.set(LogClient::kName, state->log.getObject());
    services.set(MemoryClient::kName, state->memory.getObject());
    services.set(PluginsClient::kName, state->plugins.getObject());
    services.set(ProcessClient::kName, state->process.getObject());
    services.set(PluginParametersClient::kName, state->pluginParameters.getObject());
    services.set(BackgroundTasksClient::kName, state->backgroundTasksService.getObject());
    services.set(content::KeyProvidersClient::kName, state->keyProviders.getObject());
    services.set(content::StoresClient::kName, state->stores.getObject());
    services.set(gpu::DeviceRequestsClient::kName, state->deviceRequests.getObject());
    services.set(ApplicationsClient::kName, state->applicationsService.getObject());
}

Kernel::~Kernel() {
    shutdown();
}

void Kernel::refuseExit(std::string reason) {
    state->refusal = std::move(reason);
}

void Kernel::configure(PluginSet set) {
    if (state->scope != nullptr) {
        throw std::logic_error("The plugins of the process are set once, before the process launches.");
    }

    set.check(PluginDefinition::Scope::Process);
    state->pluginSet.emplace(std::move(set));
    state->scope = std::make_unique<PluginScope>(*state->pluginSet, state->services, nullptr);
    state->plugins.setScope(state->scope.get());
}

// The plugins of the process start with the first phase, and each phase runs once, after the phases before it.
void Kernel::launch(Phase phase) {
    if (state->scope == nullptr) {
        configure(PluginSet(*this));
    }

    static constexpr auto kPhases = LaunchPhaseNames::values();
    state->launching = true;
    try {
        if (!state->launched[0]) {
            for (PluginScope::Member& member : state->scope->getMembers()) {
                if (!state->exit) {
                    state->scope->startProcess(member);
                }
            }
        }

        for (std::size_t index = 0; index <= static_cast<std::size_t>(phase) && !state->exit; ++index) {
            if (!std::exchange(state->launched[index], true)) {
                state->scope->runLaunch(kPhases[index], state->exit);
            }
        }
    } catch (...) {
        state->launching = false;
        throw;
    }

    state->launching = false;
}

bool Kernel::isLaunched(Phase phase) const noexcept {
    return state->launched[static_cast<std::size_t>(phase)];
}

void Kernel::exit(int status, std::string_view reason) {
    if (!state->refusal.empty()) {
        throw ContractError(HAYLEN_RESULT_UNSUPPORTED, state->refusal);
    }

    if (!state->launching) {
        throw ContractError(HAYLEN_RESULT_INVALID, "A plugin of the process ends the process only while the process launches, before its first engine.");
    }

    Log::info("A plugin of the process ends the process with the status {}. {}", status, reason);
    state->exit = Exit{.status = status, .reason = std::string(reason)};
}

const std::optional<Kernel::Exit>& Kernel::getExit() const noexcept {
    return state->exit;
}

EngineHolds& Kernel::getEngineHolds() noexcept {
    return state->engineHolds;
}

Applications& Kernel::getApplications() noexcept {
    return state->applications;
}

BackgroundTasks& Kernel::getBackgroundTasks() noexcept {
    return state->backgroundTasks;
}

// The parts of the engines that keep something for the process let go of it last, since a plugin of the process may use it until it stops.
void Kernel::shutdown() noexcept {
    if (state->scope != nullptr) {
        stopPlugins(*state->scope);
    }

    state->lifetime.end();
}

// A plugin that fails to stop still lets the plugins before it stop, and its failure reaches the log, since the process ends.
void Kernel::stopPlugins(PluginScope& scope) noexcept {
    std::vector<PluginScope::Member>& members = scope.getMembers();
    for (auto member = members.rbegin(); member != members.rend(); ++member) {
        if (!member->isStarted()) {
            continue;
        }

        try {
            scope.stopProcess(*member);
        } catch (const std::exception& exception) {
            Log::error("The plugin \"{}\" of the process failed to stop. {}", member->getId(), ExceptionText::describe(exception));
        } catch (...) {
            Log::error("The plugin \"{}\" of the process failed to stop.", member->getId());
        }
    }
}

Lifetime Kernel::getLifetime() const noexcept {
    return state->lifetime.getLifetime();
}

HaylenOwner Kernel::getOwner() {
    if (state->owner == 0) {
        state->owner = state->lifetimes.follow(getLifetime());
    }

    return state->owner;
}

void Kernel::reportCheck(std::string_view message) {
    Log::error("{}", message);
}

void Kernel::post(std::function<void(EventBus&)> delivery) {
    const std::scoped_lock lock(state->mutex);
    state->published.push_back(std::move(delivery));
}

// The events of one delivery move out under the lock and reach the bus outside of it, so a listener that publishes again queues for the next frame.
bool Kernel::deliver(EventBus& events, FunctionRef<void(const std::exception&)> report) {
    std::vector<std::function<void(EventBus&)>> delivering;
    {
        const std::scoped_lock lock(state->mutex);
        delivering.swap(state->published);
    }

    for (const std::function<void(EventBus&)>& delivery : delivering) {
        try {
            delivery(events);
        } catch (const std::exception& exception) {
            report(exception);
        }
    }

    return !delivering.empty();
}

const HaylenKernel& Kernel::getInterface() const noexcept {
    return state->services.getInterface();
}

bool Kernel::provides(std::string_view service) const {
    return state->services.find(service).has_value();
}

std::vector<std::string_view> Kernel::getConfigSections() const {
    return state->scope == nullptr ? std::vector<std::string_view>{} : state->scope->getConfigSections();
}

ServiceRegistry& Kernel::getServices() noexcept {
    return state->services;
}

Kernel::Program& Kernel::getProgram() noexcept {
    return state->program;
}

LifetimesService& Kernel::getLifetimes() noexcept {
    return state->lifetimes;
}

PluginScope* Kernel::getScope() noexcept {
    return state->scope.get();
}

} // namespace haylen::core
