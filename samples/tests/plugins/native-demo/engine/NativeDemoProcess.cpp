#include "NativeDemoProcess.hpp"

#include <memory>

#include <haylen/contract/c/HaylenContractVersion.h>
#include <haylen/contract/c/HaylenPlatform.h>

#include "Contract.hpp"

extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_native_demo_process(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return native_demo_plugin::NativeDemoProcess::define(definition);
}

namespace native_demo_plugin {

const NativeDemoProcess::EnginesTable NativeDemoProcess::kEnginesTable{&NativeDemoProcess::countStart, &NativeDemoProcess::getMemory};

// The screen that shows ends through the native replies of the platform, so the part names them and stops before them.
HaylenResult NativeDemoProcess::define(HaylenPluginDefinition* definition) {
    auto part = std::make_unique<NativeDemoProcess>();
    part->provisions[0].service = Contract::text(kEngines);
    part->provisions[0].object = {&kEnginesTable, part.get()};
    part->requirements[0] = {.service = Contract::text(HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE), .flags = 0, .resolved = &part->replies};

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_PROCESS;
    definition->id = Contract::text("native-demo");
    definition->name = Contract::text("Native Demo");
    definition->version = Contract::text("1.0.0");
    definition->provisions = part->provisions.data();
    definition->provisionCount = part->provisions.size();
    definition->requirements = part->requirements.data();
    definition->requirementCount = part->requirements.size();
    definition->stopProcess = &NativeDemoProcess::stopProcess;
    definition->release = &NativeDemoProcess::release;
    definition->self = part.release();
    return HAYLEN_RESULT_OK;
}

void NativeDemoProcess::stopProcess(void* self) {
    static_cast<NativeDemoProcess*>(self)->memory.screen.close();
}

void NativeDemoProcess::release(void* self) {
    const std::unique_ptr<NativeDemoProcess> part(static_cast<NativeDemoProcess*>(self));
}

std::uint32_t NativeDemoProcess::countStart(void* self) {
    auto* part = static_cast<NativeDemoProcess*>(self);
    return ++part->starts;
}

NativeDemoMemory* NativeDemoProcess::getMemory(void* self) {
    return &static_cast<NativeDemoProcess*>(self)->memory;
}

} // namespace native_demo_plugin
