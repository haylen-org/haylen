#include "{{NAME}}Engine.hpp"

// The entry of the plugin, which the generated project of the app lists and the players find in the library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_{{SYMBOL}}(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static_cast<void>(kernel);
    return {{SYMBOL}}::{{NAME}}Engine::define(definition);
}

namespace {{SYMBOL}} {

{{NAME}}Engine {{NAME}}Engine::instance;

HaylenResult {{NAME}}Engine::define(HaylenPluginDefinition* definition) {
    instance.requirement = {};
    instance.requirement.service = text(HAYLEN_CORE_LOG_SERVICE);
    instance.requirement.resolved = &instance.log;
    instance.hook = {};
    instance.hook.stage = text("haylen.stage.update");
    instance.hook.run = &{{NAME}}Engine::update;

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = text(kId);
    definition->name = text("{{TITLE}}");
    definition->version = text("1.0.0");
    definition->requirements = &instance.requirement;
    definition->requirementCount = 1;
    definition->stages = &instance.hook;
    definition->stageCount = 1;
    definition->self = &instance;
    definition->start = &{{NAME}}Engine::start;
    return HAYLEN_RESULT_OK;
}

HaylenString {{NAME}}Engine::text(std::string_view value) {
    return {value.data(), value.size()};
}

// Every engine counts its own frames, since an app that restarts starts a new engine.
HaylenResult {{NAME}}Engine::start(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static_cast<void>(kernel);
    static_cast<void>(error);
    static_cast<{{NAME}}Engine*>(self)->frames = 0;
    return HAYLEN_RESULT_OK;
}

HaylenResult {{NAME}}Engine::update(void* self, const HaylenStageContext* context, HaylenError* error) {
    static_cast<void>(context);
    auto* plugin = static_cast<{{NAME}}Engine*>(self);
    plugin->frames += 1;
    if (plugin->frames != 1) {
        return HAYLEN_RESULT_OK;
    }
    return plugin->write("The engine part of {{TITLE}} updated the first frame of the engine.", error);
}

HaylenResult {{NAME}}Engine::write(std::string_view message, HaylenError* error) const {
    HaylenCoreLogContext context{};
    context.header.type = HAYLEN_CORE_LOG_CONTEXT_TYPE;
    context.plugin = text(kId);

    HaylenCoreLogRecord record{};
    record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
    record.header.next = &context.header;
    record.level = HAYLEN_CORE_LOG_LEVEL_INFO;
    record.message = text(message);
    const auto* table = static_cast<const HaylenCoreLogTable*>(log.table);
    return table->write(log.self, &record, error);
}

} // namespace {{SYMBOL}}
