#include "{{NAME}}Engine.hpp"

#include <algorithm>
#include <exception>
#include <span>
#include <string>
#include <utility>

// The entry of the plugin, which the generated project of the app lists and the players find in the library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_{{SYMBOL}}(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static_cast<void>(kernel);
    return {{SYMBOL}}::{{NAME}}Engine::define(definition);
}

namespace {{SYMBOL}} {

{{NAME}}Engine {{NAME}}Engine::instance;
const HaylenPlatformBridgeHandlerTable {{NAME}}Engine::kHandlerTable{&{{NAME}}Engine::call, &{{NAME}}Engine::cancel};

// The native calls of the platform are optional, since only a platform with native parts in a language of its own has them.
HaylenResult {{NAME}}Engine::define(HaylenPluginDefinition* definition) {
    instance.requirements = {};
    const std::array<std::pair<const char*, HaylenObject*>, 5> services{{
        {HAYLEN_CORE_LOG_SERVICE, &instance.log},
        {HAYLEN_CORE_LIFETIMES_SERVICE, &instance.lifetimes},
        {HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE, &instance.handlers},
        {HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE, &instance.replies},
        {HAYLEN_PLATFORM_NATIVE_CALLS_SERVICE, &instance.calls},
    }};
    for (std::size_t index = 0; index < services.size(); ++index) {
        instance.requirements[index] = {.service = text(services[index].first), .flags = 0, .resolved = services[index].second};
    }
    instance.requirements[4].flags = HAYLEN_REQUIREMENT_OPTIONAL;
    instance.hook = {};
    instance.hook.stage = text("haylen.stage.update");
    instance.hook.run = &{{NAME}}Engine::update;

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = text(kId);
    definition->name = text("{{TITLE}}");
    definition->version = text("1.0.0");
    definition->requirements = instance.requirements.data();
    definition->requirementCount = instance.requirements.size();
    definition->stages = &instance.hook;
    definition->stageCount = 1;
    definition->self = &instance;
    definition->start = &{{NAME}}Engine::start;
    definition->stop = &{{NAME}}Engine::stop;
    return HAYLEN_RESULT_OK;
}

HaylenString {{NAME}}Engine::text(std::string_view value) {
    return {value.data(), value.size()};
}

HaylenResult {{NAME}}Engine::fail(HaylenError* error, std::string_view message) {
    if (error != nullptr && error->write != nullptr) {
        error->write(error->user, text(message), text({}));
    }

    return HAYLEN_RESULT_FAILED;
}

// Every engine counts its own frames, since an app that restarts starts a new engine.
HaylenResult {{NAME}}Engine::start(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static_cast<void>(kernel);
    auto* plugin = static_cast<{{NAME}}Engine*>(self);
    plugin->frames = 0;
    if (plugin->hasPlatformPart()) {
        return HAYLEN_RESULT_OK;
    }

    return plugin->addHandler(error);
}

// Ends the owner of the handler, which removes it.
void {{NAME}}Engine::stop(void* self) {
    auto* plugin = static_cast<{{NAME}}Engine*>(self);
    if (plugin->owner == 0) {
        return;
    }

    static_cast<const HaylenCoreLifetimesTable*>(plugin->lifetimes.table)->end(plugin->lifetimes.self, std::exchange(plugin->owner, 0));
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

// The engine hands JSON text, which the handler reads without letting an exception cross the contract.
HaylenResult {{NAME}}Engine::call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) {
    const auto* plugin = static_cast<const {{NAME}}Engine*>(self);
    try {
        const std::string_view params(call->params.data, call->params.size);
        plugin->echo(call->id, nlohmann::json::parse(params, nullptr, false));
        return HAYLEN_RESULT_OK;
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }
}

// The echo answers before a cancel of the app matters.
void {{NAME}}Engine::cancel(void*, std::uint64_t) {}

bool {{NAME}}Engine::hasPlatformPart() const {
    if (calls.table == nullptr) {
        return false;
    }

    HaylenPlatformNativeCallsPlugins plugins{};
    plugins.header.type = HAYLEN_PLATFORM_NATIVE_CALLS_PLUGINS_TYPE;
    if (static_cast<const HaylenPlatformNativeCallsTable*>(calls.table)->getPlugins(calls.self, &plugins, nullptr) != HAYLEN_RESULT_OK) {
        return false;
    }

    const std::span ids(plugins.ids, plugins.idsCount);
    return std::ranges::any_of(ids, [](HaylenString id) { return std::string_view(id.data, id.size) == kId; });
}

// Adds the handler under an owner that ends when the engine stops the part.
HaylenResult {{NAME}}Engine::addHandler(HaylenError* error) {
    HaylenCoreLifetimesOptions options{};
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    const HaylenResult created = static_cast<const HaylenCoreLifetimesTable*>(lifetimes.table)->create(lifetimes.self, &options, &owner, error);
    if (created != HAYLEN_RESULT_OK) {
        return created;
    }

    HaylenHandle handle = 0;
    const HaylenObject handler{&kHandlerTable, this};
    return static_cast<const HaylenPlatformBridgeHandlersTable*>(handlers.table)->add(handlers.self, text("{{ID}}.echo"), handler, owner, &handle, error);
}

void {{NAME}}Engine::echo(std::uint64_t call, const nlohmann::json& params) const {
    const auto message = params.find("message");
    if (!params.is_object() || message == params.end() || !message->is_string()) {
        const nlohmann::json failure = {{"message", "The method \"{{ID}}.echo\" needs a \"message\" text."}, {"code", "invalidParams"}};
        resolve(call, false, failure.dump());
        return;
    }

    const nlohmann::json echoed = {{"message", *message}};
    const std::string json = echoed.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    HaylenPlatformNativeRepliesEvent event{};
    event.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    event.name = text("{{ID}}.echoed");
    event.payload = text(json);
    static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->emit(replies.self, &event, nullptr);
    resolve(call, true, json);
}

void {{NAME}}Engine::resolve(std::uint64_t call, bool ok, std::string_view json) const {
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, nullptr);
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
