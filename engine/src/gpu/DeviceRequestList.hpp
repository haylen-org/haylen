#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/gpu/DeviceRequest.hpp"

namespace haylen::gpu {

// The requests that a device meets while it starts, in the order of `DeviceOptions::requests`. Every device refuses through it the request that it cannot meet: a required request throws `std::runtime_error` with the reason, so the platform tries the next graphics API, and an optional one is declined, so the device leaves out every part of it and its owner hears why.
class DeviceRequestList final {
  public:
    DeviceRequestList() = default;
    explicit DeviceRequestList(std::span<const std::shared_ptr<const DeviceRequest>> requests);

    [[nodiscard]] std::size_t size() const noexcept {
        return entries.size();
    }

    [[nodiscard]] const DeviceRequest& get(std::size_t index) const {
        return *entries.at(index);
    }

    // Whether the device still meets the request, which it did not refuse.
    [[nodiscard]] bool isActive(std::size_t index) const {
        return !declined.at(index);
    }

    // Refuses the request with the sentence that says why.
    void refuse(std::size_t index, const std::string& reason);

    // The newest of the oldest versions that the required requests take, which the device starts at least at.
    [[nodiscard]] DeviceRequest::Version getRequiredOldest() const noexcept;

    // Refuses every active request that takes a newer version of the graphics API than the one that the device reached.
    void requireVersion(DeviceRequest::Version reached, std::string_view api);

    // The adapter that the first active request names, refusing every later one that names another adapter.
    [[nodiscard]] std::optional<std::uint64_t> findAdapter();

    // The calls of the first active request whose owner makes the objects of Vulkan, refusing every later one that makes them too.
    [[nodiscard]] const DeviceRequest::Vulkan* findVulkanCreator();

  private:
    std::vector<std::shared_ptr<const DeviceRequest>> entries;
    std::vector<bool> declined;
};

} // namespace haylen::gpu
