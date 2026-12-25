#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/port/Provision.hpp"
#include "runtime/RuntimeCapabilities.hpp"
#include "runtime/SystemObserver.hpp"

namespace haylen::platform {

// The plugin of the process `haylen.platform.<runtime>`, through which the runtime of a platform provides the `haylen.platform` services of the capabilities that it has, such as the reports of native crashes. A capability that the runtime lacks has no provider, so its client answers `unsupported` with the sentence of its description. As the provider of `haylen.platform.System`, it follows the system through its observers from the launch phase `haylen.launch.platform`, once the platform can tell its theme, its battery and its languages, until the process stops.
class RuntimePlugin final : public core::Plugin {
  public:
    // The work of the runtime in the launch phase `haylen.launch.platform`, such as following the system that it reports through `haylen.platform.SystemState`, and at the end of a process that reached that phase, such as releasing what the platform holds for the process.
    struct Phases {
        std::function<void()> launch;
        std::function<void()> end;
    };

    // Keeps the instances of the capabilities of the runtime in those of its process, whose lifetimes it hands the services.
    RuntimePlugin(std::string_view runtime, RuntimeCapabilities& capabilities, core::LifetimesClient lifetimes);

    void define(core::PluginDefinition& definition) override;
    void stopProcess(core::Kernel& kernel) override;

    void provide(port::Provision provision);

    // Provides the service of a provider of the contract that lives as long as the process by itself.
    template <typename T> void provide(T& provider) {
        provide(port::Provision{.service = decltype(provider.getClient())::kName, .object = provider.getObject(), .provider = nullptr});
    }

    [[nodiscard]] bool provides(std::string_view service) const noexcept;

    // The lifetimes of the process, through which a registry that the runtime provides ends the entries of an owner. A runtime provides its services while the process starts, before `Process::getCurrent` finds it, so it takes them from here.
    [[nodiscard]] core::LifetimesClient getLifetimes() const noexcept {
        return lifetimes;
    }

    // Keeps the instance of a capability for the process, which the calls of the system without a data pointer reach through `Process::getCapabilities`.
    template <typename T> void addCapability(std::shared_ptr<T> capability) {
        capabilities.add(std::move(capability));
    }

    void setPhases(Phases value) {
        phases = std::move(value);
    }

    // Keeps an observer of a report of the system for the process. The observers observe in the order they were added, before the work of the launch phase, and stop in the reverse order, after the work of the end of the process.
    void addObserver(std::unique_ptr<SystemObserver> observer);

  private:
    void launchPlatform(core::Kernel& kernel);

    std::string id;
    RuntimeCapabilities& capabilities;
    core::LifetimesClient lifetimes;
    std::vector<port::Provision> provisions;
    std::vector<std::unique_ptr<SystemObserver>> observers;
    Phases phases;
    bool launched = false;
};

} // namespace haylen::platform
