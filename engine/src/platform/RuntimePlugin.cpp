#include "platform/RuntimePlugin.hpp"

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
}

void RuntimePlugin::provide(port::Provision provision) {
    provisions.push_back(std::move(provision));
}

} // namespace haylen::platform
