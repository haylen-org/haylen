#include "platform/BridgeHandlersService.hpp"

#include <format>
#include <map>

#include "haylen/core/ContractError.hpp"

namespace haylen::platform {

BridgeHandlersService::BridgeHandlersService(core::LifetimesClient lifetimes) : registry(BridgeHandlersClient::kName, lifetimes) {
    // clang-format off
    registry.setLeaving([this](HaylenHandle handle) {
        std::erase_if(methods, [handle](const auto& entry) { return entry.second == handle; });
    });
    // clang-format on
}

HaylenHandle BridgeHandlersService::add(std::string_view method, BridgeHandlerClient handler, HaylenOwner owner) {
    if (method.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A handler of the bridge needs the method that it answers.");
    }

    if (methods.contains(method)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The method \"{}\" has a handler already. Each method holds one handler.", method));
    }

    const HaylenHandle handle = registry.add(handler, owner);
    methods.emplace(std::string(method), handle);
    return handle;
}

void BridgeHandlersService::remove(HaylenHandle handler) {
    registry.remove(handler);
}

bool BridgeHandlersService::dispatch(const NativeCallsClient::Call& call) {
    const auto found = methods.find(call.method);
    if (found == methods.end()) {
        return false;
    }

    registry.get(found->second).call(call);
    return true;
}

bool BridgeHandlersService::cancel(std::uint64_t id, std::string_view method) {
    const auto found = methods.find(method);
    if (found == methods.end()) {
        return false;
    }

    registry.get(found->second).cancel(id);
    return true;
}

} // namespace haylen::platform
