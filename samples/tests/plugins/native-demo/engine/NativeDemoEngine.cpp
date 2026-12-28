#include "NativeDemoEngine.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include <haylen/contract/c/HaylenContractVersion.h>
#include <haylen/contract/c/HaylenNet.h>
#include <haylen/contract/c/HaylenStorage.h>
#include <haylen/contract/c/HaylenXr.h>
#include <nlohmann/json.hpp>

#include "Contract.hpp"

// The entry of the plugin, which the generated project of the app lists and the players find in the library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_native_demo(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return native_demo_plugin::NativeDemoEngine::define(definition);
}

namespace native_demo_plugin {

const HaylenCoreTypeAccessorsTable NativeDemoEngine::kAccessors{nullptr, nullptr, nullptr, &NativeDemoEngine::isValid};
const HaylenPlatformBridgeHandlerTable NativeDemoEngine::kHandlerTable{&NativeDemoEngine::handleCall, &NativeDemoEngine::cancelCall};

HaylenResult NativeDemoEngine::define(HaylenPluginDefinition* definition) {
    auto part = std::make_unique<NativeDemoEngine>();
    part->requirements[0].service = Contract::text(HAYLEN_NET_TRANSPORTS_SERVICE);
    part->requirements[0].resolved = &part->transports;
    part->requirements[1].service = Contract::text(HAYLEN_NET_MATCHMAKERS_SERVICE);
    part->requirements[1].resolved = &part->matchmakers;
    part->requirements[2].service = Contract::text(HAYLEN_PLATFORM_WINDOW_SERVICE);
    part->requirements[2].resolved = &part->window;
    part->requirements[3].service = Contract::text(HAYLEN_XR_RUNTIMES_SERVICE);
    part->requirements[3].flags = HAYLEN_REQUIREMENT_OPTIONAL;
    part->requirements[3].resolved = &part->xrRuntimes;
    part->requirements[4].service = Contract::text(NativeDemoProcess::kEngines);
    part->requirements[4].resolved = &part->engines;
    part->requirements[5].service = Contract::text(HAYLEN_STORAGE_SAVE_BACKENDS_SERVICE);
    part->requirements[5].resolved = &part->saveBackends;
    part->services.require(std::span(part->requirements).subspan<6>());

    // The runtime of augmented reality moves its sessions before the XR plugin reads them in the same frame.
    part->arHook.stage = Contract::text("haylen.stage.platform");
    part->arHook.before = {.items = kBeforeXr.data(), .count = kBeforeXr.size()};
    part->arHook.run = &NativeDemoEngine::followRuntime;

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = Contract::text("native-demo");
    definition->name = Contract::text("Native Demo");
    definition->version = Contract::text("1.0.0");
    definition->requirements = part->requirements.data();
    definition->requirementCount = part->requirements.size();
    definition->stages = &part->arHook;
    definition->stageCount = 1;
    definition->start = &NativeDemoEngine::start;
    definition->stop = &NativeDemoEngine::stop;
    definition->release = &NativeDemoEngine::release;
    definition->self = part.release();
    return HAYLEN_RESULT_OK;
}

HaylenResult NativeDemoEngine::start(void* self, const HaylenKernel*, HaylenError* error) {
    auto* plugin = static_cast<NativeDemoEngine*>(self);
    const auto* engines = static_cast<const NativeDemoProcess::EnginesTable*>(plugin->engines.table);
    plugin->engine = engines->countStart(plugin->engines.self);

    const HaylenResult typed = plugin->addType(error);
    if (typed != HAYLEN_RESULT_OK) {
        return typed;
    }

    const HaylenResult started = plugin->services.start(error);
    if (started != HAYLEN_RESULT_OK) {
        return started;
    }

    const HaylenResult networked = plugin->addNetwork(error);
    if (networked != HAYLEN_RESULT_OK) {
        return networked;
    }

    const HaylenResult saved = plugin->addSaves(error);
    if (saved != HAYLEN_RESULT_OK) {
        return saved;
    }

    const HaylenResult handled = plugin->addHandler(error);
    if (handled != HAYLEN_RESULT_OK) {
        return handled;
    }

    return plugin->desktop.start(*engines->getMemory(plugin->engines.self), error);
}

// The threads of the part end first, since they still answer calls and send events, and the end of the owner of the part then removes the runtime of augmented reality with everything else the part added.
void NativeDemoEngine::stop(void* self) {
    auto* plugin = static_cast<NativeDemoEngine*>(self);
    plugin->desktop.stop();
    plugin->arHandle = 0;
    plugin->services.stop();
}

// The engine stops only a part that started, so what a failed start left ends here.
void NativeDemoEngine::release(void* self) {
    stop(self);
    const std::unique_ptr<NativeDemoEngine> part(static_cast<NativeDemoEngine*>(self));
}

bool NativeDemoEngine::isValid(void*, HaylenInstance) {
    return true;
}

HaylenResult NativeDemoEngine::followRuntime(void* self, const HaylenStageContext* context, HaylenError* error) {
    // clang-format off
    return Contract::guard(error, [&] {
        static_cast<NativeDemoEngine*>(self)->ar.update(context->delta);
        return HAYLEN_RESULT_OK;
    });
    // clang-format on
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

// Both stay until the engine stops the part, which ends its owner.
HaylenResult NativeDemoEngine::addNetwork(HaylenError* error) {
    HaylenHandle handle = 0;
    const auto* transportTable = static_cast<const HaylenNetTransportsTable*>(transports.table);
    const HaylenResult transported = transportTable->add(transports.self, Contract::text("native-demo.Loopback"), loopback.getObject(), services.getOwner(), &handle, error);
    if (transported != HAYLEN_RESULT_OK) {
        return transported;
    }

    const auto* matchmakerTable = static_cast<const HaylenNetMatchmakersTable*>(matchmakers.table);
    return matchmakerTable->add(matchmakers.self, Contract::text("native-demo.Lobbies"), lobbies.getObject(), services.getOwner(), &handle, error);
}

// The backend stays until the engine stops the part, as the network does.
HaylenResult NativeDemoEngine::addSaves(HaylenError* error) {
    HaylenHandle handle = 0;
    const auto* table = static_cast<const HaylenStorageSaveBackendsTable*>(saveBackends.table);
    return table->add(saveBackends.self, Contract::text("native-demo.Saves"), saves.getObject(), services.getOwner(), &handle, error);
}

// The handlers of the engine answer before the native parts of the platform, so the part answers this method on every platform.
HaylenResult NativeDemoEngine::addHandler(HaylenError* error) {
    const NativeDemoServices::Parts parts{.handler = {&kHandlerTable, this}, .opener = {}};
    return services.add(kMethods, {}, parts, error);
}

HaylenResult NativeDemoEngine::handleCall(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) {
    // clang-format off
    return Contract::guard(error, [&] {
        static_cast<NativeDemoEngine*>(self)->answer(*call);
        return HAYLEN_RESULT_OK;
    });
    // clang-format on
}

void NativeDemoEngine::answer(const HaylenPlatformNativeCallsCall& call) {
    const std::string_view method = Contract::view(call.method);
    if (method == "native-demo.addArRuntime") {
        addArRuntime(call.id);
    } else if (method == "native-demo.removeArRuntime") {
        removeArRuntime(call.id);
    } else if (method == "native-demo.windowHandles") {
        services.resolve(call.id, true, describeWindow());
    } else {
        const nlohmann::json info{{"part", "engine"}, {"language", "C++"}, {"engine", engine}};
        services.resolve(call.id, true, info.dump());
    }
}

std::string NativeDemoEngine::describeWindow() const {
    const HaylenPlatformNativeHandlesHandles native = services.getWindow();
    const std::array<std::pair<std::string_view, bool>, 8> held{{
        {"window", native.window != 0},
        {"view", native.view != 0},
        {"viewController", native.viewController != 0},
        {"scene", native.scene != 0},
        {"activity", native.activity != 0},
        {"javaVm", native.javaVm != 0},
        {"display", native.display != 0},
        {"canvas", native.canvas.size != 0},
    }};
    nlohmann::json handles = nlohmann::json::array();
    for (const auto& [name, present] : held) {
        if (present) {
            handles.push_back(name);
        }
    }

    const nlohmann::json described{{"system", kWindowSystems[native.system]}, {"handles", handles}, {"frameOnMain", native.frameOnMain}};
    return described.dump();
}

// The call answers as it arrives, so no cancel reaches it in time to matter.
void NativeDemoEngine::cancelCall(void*, std::uint64_t) {}

// The runtime comes first while the app holds it, so the sessions of augmented reality that the app opens meanwhile run in the room of the demo, and an app that removes the XR plugin hears that the runtime is not available.
void NativeDemoEngine::addArRuntime(std::uint64_t call) {
    if (xrRuntimes.table == nullptr) {
        services.resolve(call, false, R"({"message": "The app removed the XR plugin of the engine, so the Native Demo plugin adds no runtime of XR.", "code": "unsupported", "data": {"language": "C++"}})");
        return;
    }

    if (arHandle == 0) {
        std::string message;
        HaylenError error = Contract::into(message);
        const auto* table = static_cast<const HaylenXrRuntimesTable*>(xrRuntimes.table);
        if (table->add(xrRuntimes.self, ar.getObject(), services.getOwner(), &arHandle, &error) != HAYLEN_RESULT_OK) {
            failCall(call, message);
            return;
        }
    }

    services.resolve(call, true, R"({"runtime": "nativeDemo", "language": "C++"})");
}

void NativeDemoEngine::removeArRuntime(std::uint64_t call) {
    if (arHandle != 0) {
        std::string message;
        HaylenError error = Contract::into(message);
        if (static_cast<const HaylenXrRuntimesTable*>(xrRuntimes.table)->remove(xrRuntimes.self, std::exchange(arHandle, 0), &error) != HAYLEN_RESULT_OK) {
            failCall(call, message);
            return;
        }
    }

    services.resolve(call, true, "null");
}

void NativeDemoEngine::failCall(std::uint64_t call, std::string_view message) const {
    const nlohmann::json failure{{"message", message}, {"code", "failed"}, {"data", {{"language", "C++"}}}};
    services.resolve(call, false, failure.dump());
}

} // namespace native_demo_plugin
