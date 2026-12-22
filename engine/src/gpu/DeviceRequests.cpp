#include "haylen/gpu/DeviceRequests.hpp"

#include <algorithm>
#include <utility>

namespace haylen::gpu {

void DeviceRequests::add(std::shared_ptr<Requester> requester, core::Lifetime owner) {
    getEntries().push_back({.requester = std::move(requester), .owner = std::move(owner)});
}

void DeviceRequests::remove(const Requester& requester) {
    std::erase_if(getEntries(), [&requester](const Entry& entry) { return entry.requester.get() == &requester; });
}

std::vector<std::shared_ptr<DeviceRequests::Requester>> DeviceRequests::getRequesters() {
    std::vector<std::shared_ptr<Requester>> requesters;
    for (const Entry& entry : getEntries()) {
        requesters.push_back(entry.requester);
    }

    return requesters;
}

// The requesters outlive every engine of the process, so the list is never destroyed.
std::vector<DeviceRequests::Entry>& DeviceRequests::getEntries() {
    static std::vector<Entry>& entries = *new std::vector<Entry>();
    std::erase_if(entries, [](const Entry& entry) { return entry.owner.isEnded(); });
    return entries;
}

} // namespace haylen::gpu
