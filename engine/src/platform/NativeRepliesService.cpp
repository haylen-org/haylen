#include "platform/NativeRepliesService.hpp"

#include <string>

#include "haylen/core/ContractError.hpp"
#include "platform/BridgeRelay.hpp"
#include "platform/ContractBuffers.hpp"
#include "platform/ScreenRelay.hpp"

namespace haylen::platform {

void NativeRepliesService::resolve(const NativeRepliesClient::Reply& reply) {
    BridgeRelay::resolve(reply.id, reply.ok, reply.value, ContractBuffers::copy(reply.buffers));
}

// A kept event refers to its data views by their tokens, which name views that live until the next app takes the event.
void NativeRepliesService::emit(const NativeRepliesClient::Event& event) {
    if (event.name.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "An event of a plugin needs a name.");
    }

    const Bridge::EmitOptions options{.retain = event.retain, .batched = event.batched};
    if (!event.keep) {
        BridgeRelay::emit(event.name, event.payload, ContractBuffers::copy(event.buffers), options);
        return;
    }

    BridgeRelay::emitOrKeep({.name = std::string(event.name), .json = std::string(event.payload), .buffers = ContractBuffers::copy(event.buffers), .options = options});
}

void NativeRepliesService::finishScreen(const NativeRepliesClient::Reply& reply) {
    ScreenRelay::finish(reply.id, reply.ok, reply.value, ContractBuffers::copy(reply.buffers));
}

void NativeRepliesService::restoreScreen(const NativeRepliesClient::Restored& restored) {
    ScreenRelay::restore(std::string(restored.plugin), std::string(restored.screen), restored.state, restored.ok, restored.value, ContractBuffers::copy(restored.buffers));
}

} // namespace haylen::platform
