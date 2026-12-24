#include "LoadedPart.hpp"

#include "haylen/contract/c/HaylenContractVersion.h"

#include <exception>
#include <memory>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_loaded_part(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return loaded_part_plugin::LoadedPart::define(definition);
}

namespace loaded_part_plugin {

const HaylenPlatformBridgeHandlerTable LoadedPart::kHandlerTable{&LoadedPart::call, &LoadedPart::cancel};

HaylenString LoadedPart::text(std::string_view value) {
    return {value.data(), value.size()};
}

HaylenResult LoadedPart::define(HaylenPluginDefinition* definition) {
    auto part = std::make_unique<LoadedPart>();
    part->requirements[0] = {.service = text(HAYLEN_CORE_LIFETIMES_SERVICE), .flags = 0, .resolved = &part->lifetimes};
    part->requirements[1] = {.service = text(HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE), .flags = 0, .resolved = &part->handlers};
    part->requirements[2] = {.service = text(HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE), .flags = 0, .resolved = &part->replies};
    part->hook.stage = text("haylen.stage.update");
    part->hook.run = &LoadedPart::update;

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = text(kId);
    definition->name = text("Loaded Part");
    definition->version = text("1.0.0");
    definition->requirements = part->requirements.data();
    definition->requirementCount = part->requirements.size();
    definition->stages = &part->hook;
    definition->stageCount = 1;
    definition->start = &LoadedPart::start;
    definition->stop = &LoadedPart::stop;
    definition->release = &LoadedPart::release;
    definition->self = part.release();
    return HAYLEN_RESULT_OK;
}

HaylenResult LoadedPart::start(void* self, const HaylenKernel*, HaylenError* error) {
    auto* part = static_cast<LoadedPart*>(self);

    HaylenCoreLifetimesOptions options{};
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    const HaylenResult created = static_cast<const HaylenCoreLifetimesTable*>(part->lifetimes.table)->create(part->lifetimes.self, &options, &part->owner, error);
    if (created != HAYLEN_RESULT_OK) {
        return created;
    }

    HaylenHandle handle = 0;
    const HaylenObject handler{&kHandlerTable, part};
    return static_cast<const HaylenPlatformBridgeHandlersTable*>(part->handlers.table)->add(part->handlers.self, text(kMethod), handler, part->owner, &handle, error);
}

// Ends the owner of the handler, which removes it.
void LoadedPart::stop(void* self) {
    auto* part = static_cast<LoadedPart*>(self);
    static_cast<const HaylenCoreLifetimesTable*>(part->lifetimes.table)->end(part->lifetimes.self, std::exchange(part->owner, 0));
}

// The engine stops only a part that started, so the owner that a failed start left ends here.
void LoadedPart::release(void* self) {
    const std::unique_ptr<LoadedPart> part(static_cast<LoadedPart*>(self));
    if (part->owner != 0) {
        stop(self);
    }
}

HaylenResult LoadedPart::update(void* self, const HaylenStageContext*, HaylenError*) {
    static_cast<LoadedPart*>(self)->frames += 1;
    return HAYLEN_RESULT_OK;
}

// A failure inside the call reaches the engine as its error, since no exception crosses the contract.
HaylenResult LoadedPart::call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) {
    const auto* part = static_cast<const LoadedPart*>(self);
    try {
        const nlohmann::json params = nlohmann::json::parse(std::string_view(call->params.data, call->params.size));
        const std::string json = nlohmann::json{{"value", params.at("number").get<std::int64_t>() * 2}, {"frame", part->frames}}.dump();

        HaylenPlatformNativeRepliesReply reply{};
        reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
        reply.id = call->id;
        reply.ok = true;
        reply.value = text(json);
        return static_cast<const HaylenPlatformNativeRepliesTable*>(part->replies.table)->resolve(part->replies.self, &reply, error);
    } catch (const std::exception& failure) {
        if (error != nullptr && error->write != nullptr) {
            error->write(error->user, text(failure.what()), text({}));
        }

        return HAYLEN_RESULT_FAILED;
    }
}

// The call is answered before a cancel of the app reaches it.
void LoadedPart::cancel(void*, std::uint64_t) {}

} // namespace loaded_part_plugin
