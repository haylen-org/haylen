#include "runtime/RuntimePlugin.hpp"

#include <algorithm>
#include <format>
#include <ranges>
#include <utility>

namespace haylen::platform {

RuntimePlugin::RuntimePlugin(std::string_view runtime, RuntimeCapabilities& kept, core::LifetimesClient process) : id(std::format("haylen.platform.{}", runtime)), capabilities(kept), lifetimes(process) {}

void RuntimePlugin::define(core::PluginDefinition& definition) {
    definition.setId(id);
    definition.setName("Platform runtime");
    definition.setScope(core::PluginDefinition::Scope::Process);
    for (const port::Provision& provision : provisions) {
        definition.provide(provision.service, provision.object);
    }

    definition.hookLaunch<&RuntimePlugin::launchPlatform>(core::PluginDefinition::kPlatform);
}

void RuntimePlugin::provide(port::Provision provision) {
    provisions.push_back(std::move(provision));
}

void RuntimePlugin::addObserver(std::unique_ptr<SystemObserver> observer) {
    observers.push_back(std::move(observer));
}

bool RuntimePlugin::provides(std::string_view service) const noexcept {
    return std::ranges::any_of(provisions, [service](const port::Provision& provision) { return provision.service == service; });
}

void RuntimePlugin::launchPlatform(core::Kernel&) {
    for (const std::unique_ptr<SystemObserver>& observer : observers) {
        observer->observe();
    }

    if (phases.launch) {
        phases.launch();
    }

    launched = true;
}

// A process that ends before its platform phase launched nothing, so it ends nothing.
void RuntimePlugin::stopProcess(core::Kernel&) {
    if (!std::exchange(launched, false)) {
        return;
    }

    if (phases.end) {
        phases.end();
    }

    for (const std::unique_ptr<SystemObserver>& observer : std::views::reverse(observers)) {
        observer->stop();
    }
}

} // namespace haylen::platform
