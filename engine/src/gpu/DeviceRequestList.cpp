#include "gpu/DeviceRequestList.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

namespace haylen::gpu {

DeviceRequestList::DeviceRequestList(std::span<const std::shared_ptr<const DeviceRequest>> requests) : entries(requests.begin(), requests.end()), declined(requests.size(), false) {}

void DeviceRequestList::refuse(std::size_t index, const std::string& reason) {
    const DeviceRequest& request = get(index);
    if (request.required) {
        throw std::runtime_error(reason);
    }

    if (declined.at(index)) {
        return;
    }

    declined.at(index) = true;
    if (request.onDeclined) {
        request.onDeclined(reason);
    }
}

DeviceRequest::Version DeviceRequestList::getRequiredOldest() const noexcept {
    DeviceRequest::Version oldest{};
    for (const std::shared_ptr<const DeviceRequest>& request : entries) {
        if (request->required) {
            oldest = std::max(oldest, request->oldest);
        }
    }

    return oldest;
}

void DeviceRequestList::requireVersion(DeviceRequest::Version reached, std::string_view api) {
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const DeviceRequest& request = get(index);
        if (isActive(index) && reached < request.oldest) {
            refuse(index, std::format("{} takes {} {}.{} or later, and the device runs {} {}.{}.", request.owner, api, request.oldest.major, request.oldest.minor, api, reached.major, reached.minor));
        }
    }
}

std::optional<std::uint64_t> DeviceRequestList::findAdapter() {
    std::optional<std::uint64_t> found;
    std::string namer;
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const DeviceRequest& request = get(index);
        if (!isActive(index) || !request.adapter) {
            continue;
        }

        if (!found) {
            found = request.adapter;
            namer = request.owner;
            continue;
        }

        if (*found != *request.adapter) {
            refuse(index, std::format("{} draws with another GPU than the one that {} draws with.", request.owner, namer));
        }
    }

    return found;
}

const DeviceRequest::Vulkan* DeviceRequestList::findVulkanCreator() {
    const DeviceRequest::Vulkan* found = nullptr;
    std::string maker;
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const DeviceRequest& request = get(index);
        if (!isActive(index) || !request.vulkan || !request.vulkan->makesObjects()) {
            continue;
        }

        if (found == nullptr) {
            found = &*request.vulkan;
            maker = request.owner;
            continue;
        }

        refuse(index, std::format("{} makes the Vulkan device itself, which {} already makes.", request.owner, maker));
    }

    return found;
}

} // namespace haylen::gpu
