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

    definition.hookLaunch<&RuntimePlugin::follow>(core::PluginDefinition::kPlatform);
}

void RuntimePlugin::provide(port::Provision provision) {
    provisions.push_back(std::move(provision));
}

bool RuntimePlugin::provides(std::string_view service) const noexcept {
    return std::ranges::any_of(provisions, [service](const port::Provision& provision) { return provision.service == service; });
}

void RuntimePlugin::follow(core::Kernel&) {
    if (following.start) {
        following.start();
    }

    followed = true;
}

// A process that ends before its platform phase never followed the system, so it stops nothing.
void RuntimePlugin::stopProcess(core::Kernel&) {
    if (std::exchange(followed, false) && following.stop) {
        following.stop();
    }
}

} // namespace haylen::platform
