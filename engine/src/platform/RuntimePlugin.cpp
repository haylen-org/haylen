#include "platform/RuntimePlugin.hpp"

#include <format>

namespace haylen::platform {

RuntimePlugin::RuntimePlugin(std::string_view runtime) : id(std::format("haylen.platform.{}", runtime)) {}

void RuntimePlugin::define(core::PluginDefinition& definition) {
    definition.setId(id);
    definition.setName("Platform runtime");
    definition.setScope(core::PluginDefinition::Scope::Process);
    for (const Provision& provision : provisions) {
        definition.provide(provision.service, provision.object);
    }
}

} // namespace haylen::platform
