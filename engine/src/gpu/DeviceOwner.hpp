#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// Owns a device that draws and ends it. A device whose GPU may still work reads the memory of its last frames, so the owner lets go of it without destroying it, and it stays until the process ends.
class DeviceOwner final {
  public:
    explicit DeviceOwner(std::unique_ptr<Device> made) noexcept;
    ~DeviceOwner();
    DeviceOwner(const DeviceOwner&) = delete;
    DeviceOwner& operator=(const DeviceOwner&) = delete;

    // Ends the device and goes on with the one that takes its place.
    void replace(std::unique_ptr<Device> next);

    [[nodiscard]] Device* operator->() const noexcept {
        return device.get();
    }

    [[nodiscard]] Device& operator*() const noexcept {
        return *device;
    }

    // How many devices of the process stay, since their GPU never finished.
    [[nodiscard]] static std::size_t getKeptCount() noexcept;

  private:
    [[nodiscard]] static std::vector<std::unique_ptr<Device>>& getKept();
    void end();

    std::unique_ptr<Device> device;
};

} // namespace haylen::gpu
