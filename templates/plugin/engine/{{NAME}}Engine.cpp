#include "{{NAME}}Engine.hpp"

#include "haylen/contract/c/HaylenContractVersion.h"

#include "{{NAME}}Contract.hpp"

#include <algorithm>
#include <exception>
#include <memory>
#include <span>
#include <string>
#include <utility>

extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_{{SYMBOL}}(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return {{SYMBOL}}_plugin::{{NAME}}Engine::define(definition);
}

namespace {{SYMBOL}}_plugin {

const HaylenPlatformBridgeHandlerTable {{NAME}}Engine::kHandlerTable{&{{NAME}}Engine::call, &{{NAME}}Engine::cancel};

// Two engines run the part at the same time while the app embeds another app that lists the plugin, so each definition takes an object of its own, which `release` frees. The native calls of the platform are optional, since only a platform with native parts in a language of its own has them.
HaylenResult {{NAME}}Engine::define(HaylenPluginDefinition* definition) {
    auto plugin = std::make_unique<{{NAME}}Engine>();
    const std::array<std::pair<const char*, HaylenObject*>, 5> services{{
        {HAYLEN_CORE_LOG_SERVICE, &plugin->log},
        {HAYLEN_CORE_LIFETIMES_SERVICE, &plugin->lifetimes},
        {HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE, &plugin->handlers},
        {HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE, &plugin->replies},
        {HAYLEN_PLATFORM_NATIVE_CALLS_SERVICE, &plugin->calls},
    }};
    for (std::size_t index = 0; index < services.size(); ++index) {
        plugin->requirements[index] = {.service = {{NAME}}Contract::text(services[index].first), .flags = 0, .resolved = services[index].second};
    }

    plugin->requirements[4].flags = HAYLEN_REQUIREMENT_OPTIONAL;
    plugin->hook.stage = {{NAME}}Contract::text("haylen.stage.update");
    plugin->hook.run = &{{NAME}}Engine::update;

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = {{NAME}}Contract::text({{NAME}}Contract::kId);
    definition->name = {{NAME}}Contract::text("{{TITLE}}");
    definition->version = {{NAME}}Contract::text("1.0.0");
    definition->requirements = plugin->requirements.data();
    definition->requirementCount = plugin->requirements.size();
    definition->stages = &plugin->hook;
    definition->stageCount = 1;
    definition->start = &{{NAME}}Engine::start;
    definition->stop = &{{NAME}}Engine::stop;
    definition->release = &{{NAME}}Engine::release;
    definition->self = plugin.release();
    return HAYLEN_RESULT_OK;
}

HaylenResult {{NAME}}Engine::start(void* self, const HaylenKernel*, HaylenError* error) {
    auto* plugin = static_cast<{{NAME}}Engine*>(self);
    bool answered = false;
    const HaylenResult found = plugin->findPlatformPart(answered, error);
    if (found != HAYLEN_RESULT_OK || answered) {
        return found;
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

// The engine stops only a part that started, so the owner that a failed start left ends here.
void {{NAME}}Engine::release(void* self) {
    stop(self);
    const std::unique_ptr<{{NAME}}Engine> plugin(static_cast<{{NAME}}Engine*>(self));
}

HaylenResult {{NAME}}Engine::update(void* self, const HaylenStageContext*, HaylenError* error) {
    auto* plugin = static_cast<{{NAME}}Engine*>(self);
    plugin->frames += 1;
    if (plugin->frames != 1) {
        return HAYLEN_RESULT_OK;
    }

    return {{NAME}}Contract::write(plugin->log, "The engine part of {{TITLE}} updated the first frame of the engine.", error);
}

// The engine hands JSON text, which the handler reads without letting an exception cross the contract.
HaylenResult {{NAME}}Engine::call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) {
    const auto* plugin = static_cast<const {{NAME}}Engine*>(self);
    try {
        const std::string_view params(call->params.data, call->params.size);
        return plugin->echo(call->id, nlohmann::json::parse(params, nullptr, false), error);
    } catch (const std::exception& failure) {
        return {{NAME}}Contract::fail(error, failure.what());
    }
}

// The echo answers before a cancel of the app matters.
void {{NAME}}Engine::cancel(void*, std::uint64_t) {}

HaylenResult {{NAME}}Engine::findPlatformPart(bool& found, HaylenError* error) const {
    found = false;
    if (calls.table == nullptr) {
        return HAYLEN_RESULT_OK;
    }

    HaylenPlatformNativeCallsPlugins plugins{};
    plugins.header.type = HAYLEN_PLATFORM_NATIVE_CALLS_PLUGINS_TYPE;
    const HaylenResult listed = static_cast<const HaylenPlatformNativeCallsTable*>(calls.table)->getPlugins(calls.self, &plugins, error);
    if (listed != HAYLEN_RESULT_OK) {
        return listed;
    }

    const std::span ids(plugins.ids, plugins.idsCount);
    found = std::ranges::any_of(ids, [](HaylenString id) { return std::string_view(id.data, id.size) == {{NAME}}Contract::kId; });
    return HAYLEN_RESULT_OK;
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
    return static_cast<const HaylenPlatformBridgeHandlersTable*>(handlers.table)->add(handlers.self, {{NAME}}Contract::text("{{ID}}.echo"), handler, owner, &handle, error);
}

// The app hears a failure of the event as the failure of its call.
HaylenResult {{NAME}}Engine::echo(std::uint64_t call, const nlohmann::json& params, HaylenError* error) const {
    const auto message = params.find("message");
    if (!params.is_object() || message == params.end() || !message->is_string()) {
        const nlohmann::json failure = {{"message", "The method \"{{ID}}.echo\" needs a \"message\" text."}, {"code", "invalidParams"}};
        return resolve(call, false, failure.dump(), error);
    }

    const nlohmann::json echoed = {{"message", *message}};
    const std::string json = echoed.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    HaylenPlatformNativeRepliesEvent event{};
    event.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    event.name = {{NAME}}Contract::text("{{ID}}.echoed");
    event.payload = {{NAME}}Contract::text(json);
    const HaylenResult sent = static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->emit(replies.self, &event, error);
    if (sent != HAYLEN_RESULT_OK) {
        return sent;
    }

    return resolve(call, true, json, error);
}

HaylenResult {{NAME}}Engine::resolve(std::uint64_t call, bool ok, std::string_view json, HaylenError* error) const {
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = {{NAME}}Contract::text(json);
    return static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, error);
}

} // namespace {{SYMBOL}}_plugin
