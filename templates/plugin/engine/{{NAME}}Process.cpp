#include "{{NAME}}Process.hpp"

#include "haylen/contract/c/HaylenCore.h"

#include "{{NAME}}Contract.hpp"

extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_{{SYMBOL}}_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static_cast<void>(kernel);
    return {{SYMBOL}}::{{NAME}}Process::define(definition);
}

namespace {{SYMBOL}} {

{{NAME}}Process {{NAME}}Process::instance;

// The log of the engine belongs to the kernel of the process, so the process part reaches it before any engine exists.
HaylenResult {{NAME}}Process::define(HaylenPluginDefinition* definition) {
    instance.requirements = {};
    instance.requirements[0] = {.service = {{NAME}}Contract::text(HAYLEN_CORE_LOG_SERVICE), .flags = 0, .resolved = &instance.log};

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_PROCESS;
    definition->id = {{NAME}}Contract::text({{NAME}}Contract::kId);
    definition->name = {{NAME}}Contract::text("{{TITLE}}");
    definition->version = {{NAME}}Contract::text("1.0.0");
    definition->requirements = instance.requirements.data();
    definition->requirementCount = instance.requirements.size();
    definition->self = &instance;
    definition->startProcess = &{{NAME}}Process::startProcess;
    return HAYLEN_RESULT_OK;
}

HaylenResult {{NAME}}Process::startProcess(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static_cast<void>(kernel);
    const auto* plugin = static_cast<const {{NAME}}Process*>(self);
    return {{NAME}}Contract::write(plugin->log, "The process part of {{TITLE}} started once for the process.", error);
}

} // namespace {{SYMBOL}}
