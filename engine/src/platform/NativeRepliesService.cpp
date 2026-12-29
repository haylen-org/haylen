#include "platform/NativeRepliesService.hpp"

#include <stdexcept>
#include <string>

#include "haylen/core/ContractError.hpp"
#include "platform/ContractBuffers.hpp"

namespace haylen::platform {

void NativeRepliesService::resolve(const NativeRepliesClient::Reply& reply) {
    bridgeRelay.resolve(reply.id, reply.ok, reply.value, ContractBuffers::copy(reply.buffers));
}

// A kept event refers to its data views by their tokens, which name views that live until the next app takes the event.
void NativeRepliesService::emit(const NativeRepliesClient::Event& event) {
    if (event.name.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "An event of a plugin needs a name.");
    }

    const Bridge::EmitOptions options{.retain = event.retain, .batched = event.batched};
    if (!event.keep) {
        bridgeRelay.emit(event.name, event.payload, ContractBuffers::copy(event.buffers), options);
        return;
    }

    bridgeRelay.emitOrKeep({.name = std::string(event.name), .json = std::string(event.payload), .buffers = ContractBuffers::copy(event.buffers), .options = options});
}

void NativeRepliesService::finishScreen(const NativeRepliesClient::Reply& reply) {
    screenRelay.finish(reply.id, reply.ok, reply.value, ContractBuffers::copy(reply.buffers));
}

void NativeRepliesService::restoreScreen(const NativeRepliesClient::Restored& restored) {
    screenRelay.restore(std::string(restored.plugin), std::string(restored.screen), restored.state, restored.ok, restored.value, ContractBuffers::copy(restored.buffers));
}

HaylenHandle NativeRepliesService::listen(std::string_view event, HaylenOwner owner) {
    if (event.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A native listener needs the name of the event that it hears.");
    }

    return nativeEvents.add(event, owners.toLifetime(owner));
}

void NativeRepliesService::removeListener(HaylenHandle listener) {
    try {
        nativeEvents.remove(listener);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_STALE, failure.what());
    }
}

} // namespace haylen::platform
