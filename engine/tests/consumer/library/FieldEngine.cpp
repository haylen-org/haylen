#include "FieldEngine.hpp"

#include <memory>
#include <utility>

#include "haylen/2d/navigation/Backends2DClient.hpp"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/LifetimesClient.hpp"

extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_consumer_field(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return consumer_field_plugin::FieldEngine::define(definition);
}

namespace consumer_field_plugin {

using haylen::core::ContractValues;
using haylen::core::LifetimesClient;
using haylen::navigation2d::Backends2DClient;

HaylenResult FieldEngine::define(HaylenPluginDefinition* definition) {
    auto plugin = std::make_unique<FieldEngine>();
    plugin->requirements = {{
        {.service = ContractValues::toC(LifetimesClient::kName), .flags = 0, .resolved = &plugin->lifetimes},
        {.service = ContractValues::toC(Backends2DClient::kName), .flags = 0, .resolved = &plugin->backends},
    }};

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = ContractValues::toC("consumer-field");
    definition->name = ContractValues::toC("Consumer field");
    definition->version = ContractValues::toC("1.0.0");
    definition->requirements = plugin->requirements.data();
    definition->requirementCount = plugin->requirements.size();
    definition->start = &FieldEngine::start;
    definition->stop = &FieldEngine::stop;
    definition->release = &FieldEngine::release;
    definition->self = plugin.release();
    return HAYLEN_RESULT_OK;
}

HaylenResult FieldEngine::start(void* self, const HaylenKernel*, HaylenError* error) {
    // clang-format off
    return haylen::core::ContractGuard::run(error, [self] {
        auto* plugin = static_cast<FieldEngine*>(self);
        plugin->owner = LifetimesClient(plugin->lifetimes).create({});
        static_cast<void>(Backends2DClient(plugin->backends).add(plugin->backend.getClient(), plugin->owner));
    });
    // clang-format on
}

// The end of the owner takes the backend out of the engine.
void FieldEngine::stop(void* self) {
    auto* plugin = static_cast<FieldEngine*>(self);
    if (plugin->owner != 0) {
        LifetimesClient(plugin->lifetimes).end(std::exchange(plugin->owner, 0));
    }
}

// The engine stops only a plugin that started, so the owner that a failed start left ends here.
void FieldEngine::release(void* self) {
    stop(self);
    const std::unique_ptr<FieldEngine> plugin(static_cast<FieldEngine*>(self));
}

} // namespace consumer_field_plugin
