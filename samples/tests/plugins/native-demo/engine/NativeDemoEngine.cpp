#include "NativeDemoEngine.hpp"

#include <cstdint>
#include <cstring>

#if defined(_WIN32)
#define NATIVE_DEMO_ENGINE_EXPORT __declspec(dllexport)
#else
#define NATIVE_DEMO_ENGINE_EXPORT __attribute__((visibility("default")))
#endif

// The entry of the plugin, which the generated project of the app lists and the players find in the library by its C name.
extern "C" NATIVE_DEMO_ENGINE_EXPORT HaylenResult haylen_plugin_native_demo(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static_cast<void>(kernel);
    return NativeDemoEngine::define(definition);
}

NativeDemoEngine NativeDemoEngine::instance;
const HaylenCoreTypeAccessorsTable NativeDemoEngine::kAccessors{nullptr, nullptr, nullptr, &NativeDemoEngine::isValid};

HaylenResult NativeDemoEngine::define(HaylenPluginDefinition* definition) {
    instance.requirement = {};
    instance.requirement.service = text(HAYLEN_CORE_TYPES_SERVICE);
    instance.requirement.resolved = &instance.types;

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = text("native-demo");
    definition->name = text("Native Demo");
    definition->version = text("1.0.0");
    definition->requirements = &instance.requirement;
    definition->requirementCount = 1;
    definition->self = &instance;
    definition->start = &NativeDemoEngine::start;
    return HAYLEN_RESULT_OK;
}

HaylenString NativeDemoEngine::text(const char* value) {
    return {value, std::strlen(value)};
}

HaylenResult NativeDemoEngine::start(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static_cast<void>(kernel);
    const auto* plugin = static_cast<const NativeDemoEngine*>(self);
    const auto* types = static_cast<const HaylenCoreTypesTable*>(plugin->types.table);
    HaylenCoreTypesDefinition type{};
    type.header.type = HAYLEN_CORE_TYPES_DEFINITION_TYPE;
    type.name = text("native-demo.Engine");
    type.category = HAYLEN_CORE_TYPES_CATEGORY_OBJECT;
    const HaylenObject accessors{&kAccessors, nullptr};
    std::uint32_t id = 0;
    return types->add(plugin->types.self, &type, accessors, &id, error);
}

bool NativeDemoEngine::isValid(void* self, HaylenInstance target) {
    static_cast<void>(self);
    static_cast<void>(target);
    return true;
}
