#include "NativeDemoProcess.hpp"

#include <haylen/contract/c/HaylenContractVersion.h>

#include "Contract.hpp"

extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_native_demo_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static_cast<void>(kernel);
    return native_demo::NativeDemoProcess::define(definition);
}

namespace native_demo {

const NativeDemoProcess::EnginesTable NativeDemoProcess::kEnginesTable{&NativeDemoProcess::countStart};

HaylenResult NativeDemoProcess::define(HaylenPluginDefinition* definition) {
    NativeDemoProcess& instance = getInstance();
    instance.provisions = {};
    instance.provisions[0].service = Contract::text(kEngines);
    instance.provisions[0].object = {&kEnginesTable, &instance};

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_PROCESS;
    definition->id = Contract::text("native-demo");
    definition->name = Contract::text("Native Demo");
    definition->version = Contract::text("1.0.0");
    definition->provisions = instance.provisions.data();
    definition->provisionCount = instance.provisions.size();
    definition->self = &instance;
    definition->startProcess = &NativeDemoProcess::startProcess;
    return HAYLEN_RESULT_OK;
}

NativeDemoProcess& NativeDemoProcess::getInstance() {
    static auto* instance = new NativeDemoProcess();
    return *instance;
}

// The count starts with the process, so a process that the system ended and started again counts from the first engine.
HaylenResult NativeDemoProcess::startProcess(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static_cast<void>(kernel);
    static_cast<void>(error);
    static_cast<NativeDemoProcess*>(self)->starts = 0;
    return HAYLEN_RESULT_OK;
}

std::uint32_t NativeDemoProcess::countStart(void* self) {
    auto* plugin = static_cast<NativeDemoProcess*>(self);
    return ++plugin->starts;
}

} // namespace native_demo
