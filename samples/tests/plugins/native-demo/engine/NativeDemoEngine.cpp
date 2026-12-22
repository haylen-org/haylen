#include "NativeDemoEngine.hpp"

#include <cstdint>
#include <span>

#include <haylen/contract/c/HaylenNet.h>

#include "Contract.hpp"

// The entry of the plugin, which the generated project of the app lists and the players find in the library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_native_demo(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static_cast<void>(kernel);
    return native_demo::NativeDemoEngine::define(definition);
}

namespace native_demo {

const HaylenCoreTypeAccessorsTable NativeDemoEngine::kAccessors{nullptr, nullptr, nullptr, &NativeDemoEngine::isValid};
const HaylenPlatformBridgeHandlerTable NativeDemoEngine::kHandlerTable{&NativeDemoEngine::handleCall, &NativeDemoEngine::cancelCall};

HaylenResult NativeDemoEngine::define(HaylenPluginDefinition* definition) {
    NativeDemoEngine& instance = getInstance();
    instance.requirements = {};
    instance.requirements[0].service = Contract::text(HAYLEN_NET_TRANSPORTS_SERVICE);
    instance.requirements[0].resolved = &instance.transports;
    instance.requirements[1].service = Contract::text(HAYLEN_NET_MATCHMAKERS_SERVICE);
    instance.requirements[1].resolved = &instance.matchmakers;
    instance.services.require(std::span(instance.requirements).subspan<2>());

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = Contract::text("native-demo");
    definition->name = Contract::text("Native Demo");
    definition->version = Contract::text("1.0.0");
    definition->requirements = instance.requirements.data();
    definition->requirementCount = instance.requirements.size();
    definition->self = &instance;
    definition->start = &NativeDemoEngine::start;
    definition->stop = &NativeDemoEngine::stop;
    return HAYLEN_RESULT_OK;
}

NativeDemoEngine& NativeDemoEngine::getInstance() {
    static auto* instance = new NativeDemoEngine();
    return *instance;
}

HaylenResult NativeDemoEngine::start(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static_cast<void>(kernel);
    auto* plugin = static_cast<NativeDemoEngine*>(self);
    const HaylenResult typed = plugin->addType(error);
    if (typed != HAYLEN_RESULT_OK) {
        return typed;
    }

    const HaylenResult networked = plugin->addNetwork(error);
    if (networked != HAYLEN_RESULT_OK) {
        return networked;
    }

    const HaylenResult started = plugin->services.start(error);
    if (started != HAYLEN_RESULT_OK) {
        return started;
    }

    const HaylenResult handled = plugin->addHandler(error);
    if (handled != HAYLEN_RESULT_OK) {
        return handled;
    }

    return plugin->desktop.start(error);
}

void NativeDemoEngine::stop(void* self) {
    static_cast<NativeDemoEngine*>(self)->services.stop();
}

bool NativeDemoEngine::isValid(void* self, HaylenInstance target) {
    static_cast<void>(self);
    static_cast<void>(target);
    return true;
}

HaylenResult NativeDemoEngine::addType(HaylenError* error) const {
    const HaylenObject types = services.getTypes();
    const auto* table = static_cast<const HaylenCoreTypesTable*>(types.table);
    HaylenCoreTypesDefinition type{};
    type.header.type = HAYLEN_CORE_TYPES_DEFINITION_TYPE;
    type.name = Contract::text("native-demo.Engine");
    type.category = HAYLEN_CORE_TYPES_CATEGORY_OBJECT;
    const HaylenObject accessors{&kAccessors, nullptr};
    std::uint32_t id = 0;
    return table->add(types.self, &type, accessors, &id, error);
}

// Both take no owner, so they stay until the network of the engine stops.
HaylenResult NativeDemoEngine::addNetwork(HaylenError* error) {
    HaylenHandle handle = 0;
    const auto* transportTable = static_cast<const HaylenNetTransportsTable*>(transports.table);
    const HaylenResult transported = transportTable->add(transports.self, Contract::text("native-demo.Loopback"), loopback.getObject(), 0, &handle, error);
    if (transported != HAYLEN_RESULT_OK) {
        return transported;
    }

    const auto* matchmakerTable = static_cast<const HaylenNetMatchmakersTable*>(matchmakers.table);
    return matchmakerTable->add(matchmakers.self, Contract::text("native-demo.Lobbies"), lobbies.getObject(), 0, &handle, error);
}

// The handlers of the engine answer before the native parts of the platform, so the part answers this method on every platform.
HaylenResult NativeDemoEngine::addHandler(HaylenError* error) {
    const NativeDemoServices::Parts parts{.handler = {&kHandlerTable, this}, .opener = {}};
    return services.add(kMethods, {}, parts, error);
}

HaylenResult NativeDemoEngine::handleCall(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) {
    static_cast<void>(error);
    static_cast<NativeDemoEngine*>(self)->services.resolve(call->id, true, R"({"part": "engine", "language": "C++"})");
    return HAYLEN_RESULT_OK;
}

// The call answers as it arrives, so no cancel reaches it in time to matter.
void NativeDemoEngine::cancelCall(void* self, std::uint64_t id) {
    static_cast<void>(self);
    static_cast<void>(id);
}

} // namespace native_demo
