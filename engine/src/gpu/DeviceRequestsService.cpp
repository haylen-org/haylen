#include "gpu/DeviceRequestsService.hpp"

#include <format>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "gpu/ContractDeviceRequester.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::gpu {

DeviceRequestsService::DeviceRequestsService(const core::LifetimesService& owners) : lifetimes(owners), entries([](const std::shared_ptr<DeviceRequests::Requester>& requester) { DeviceRequests::remove(*requester); }) {}

HaylenHandle DeviceRequestsService::add(DeviceRequesterClient requester, std::string_view name, HaylenOwner owner) {
    if (!requester.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A requester of the GPU device needs the object that answers its requests.");
    }

    if (name.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A requester of the GPU device needs a name, which the sentences of its errors give.");
    }

    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    auto added = std::make_shared<ContractDeviceRequester>(requester, std::string(name));
    DeviceRequests::add(added, {});
    return entries.add(std::move(added), lifetime);
}

void DeviceRequestsService::remove(HaylenHandle requester) {
    entries.remove(requester, std::format("The requester {} of the GPU device", requester));
}

} // namespace haylen::gpu
