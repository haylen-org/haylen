#include "platform/RuntimePlugin.hpp"

#include <algorithm>
#include <format>
#include <utility>

namespace haylen::platform {

RuntimePlugin::RuntimePlugin(std::string_view runtime) : id(std::format("haylen.platform.{}", runtime)) {}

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

bool RuntimePlugin::provides(std::string_view service) const noexcept {
    return std::ranges::any_of(provisions, [service](const port::Provision& provision) { return provision.service == service; });
}

void RuntimePlugin::launchPlatform(core::Kernel&) {
    if (phases.launch) {
        phases.launch();
    }

    launched = true;
}

// A process that ends before its platform phase launched nothing, so it ends nothing.
void RuntimePlugin::stopProcess(core::Kernel&) {
    if (std::exchange(launched, false) && phases.end) {
        phases.end();
    }
}

} // namespace haylen::platform
