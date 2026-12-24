#include "{{NAME}}Process.hpp"

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"

#include "{{NAME}}Contract.hpp"

#include <memory>

extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_{{SYMBOL}}_process(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return {{SYMBOL}}_plugin::{{NAME}}Process::define(definition);
}

namespace {{SYMBOL}}_plugin {

// The log of the engine belongs to the kernel of the process, so the process part reaches it before any engine exists.
HaylenResult {{NAME}}Process::define(HaylenPluginDefinition* definition) {
    auto plugin = std::make_unique<{{NAME}}Process>();
    plugin->requirements[0] = {.service = {{NAME}}Contract::text(HAYLEN_CORE_LOG_SERVICE), .flags = 0, .resolved = &plugin->log};

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_PROCESS;
    definition->id = {{NAME}}Contract::text({{NAME}}Contract::kId);
    definition->name = {{NAME}}Contract::text("{{TITLE}}");
    definition->version = {{NAME}}Contract::text("1.0.0");
    definition->requirements = plugin->requirements.data();
    definition->requirementCount = plugin->requirements.size();
    definition->startProcess = &{{NAME}}Process::startProcess;
    definition->release = &{{NAME}}Process::release;
    definition->self = plugin.release();
    return HAYLEN_RESULT_OK;
}

HaylenResult {{NAME}}Process::startProcess(void* self, const HaylenKernel*, HaylenError* error) {
    const auto* plugin = static_cast<const {{NAME}}Process*>(self);
    return {{NAME}}Contract::write(plugin->log, "The process part of {{TITLE}} started once for the process.", error);
}

void {{NAME}}Process::release(void* self) {
    const std::unique_ptr<{{NAME}}Process> plugin(static_cast<{{NAME}}Process*>(self));
}

} // namespace {{SYMBOL}}_plugin
