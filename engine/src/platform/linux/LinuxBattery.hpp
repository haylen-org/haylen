#pragma once

#include <cstdint>

#include "platform/SystemObserver.hpp"
#include "platform/linux/LinuxSignal.hpp"

namespace haylen::platform {

// Follows the battery of the device through the display device of UPower, which sums up the batteries of the system, with a D-Bus proxy of GIO, which the engine loads at run time. The proxy hears every change of the properties of the device. Without GIO, a system bus or UPower the battery stays unknown.
class LinuxBattery final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static constexpr int kSystemBus = 1;
    static constexpr int kNoFlags = 0;
    static constexpr const char* kService = "org.freedesktop.UPower";
    static constexpr const char* kDevicePath = "/org/freedesktop/UPower/devices/DisplayDevice";
    static constexpr const char* kDeviceInterface = "org.freedesktop.UPower.Device";

    struct Functions {
        void* (*newProxy)(int bus, int flags, void* info, const char* name, const char* path, const char* interface, void* cancellable, void** error) = nullptr;
        void* (*getCachedProperty)(void* proxy, const char* name) = nullptr;
        int (*isOfType)(void* variant, const char* type) = nullptr;
        int (*getBoolean)(void* variant) = nullptr;
        std::uint32_t (*getUint32)(void* variant) = nullptr;
        double (*getDouble)(void* variant) = nullptr;
        void (*unref)(void* variant) = nullptr;
    };

    [[nodiscard]] bool load(void* library);
    void report(void* proxy);
    static void propertiesChanged(void* proxy, void* changed, void* invalidated, void* data);

    Functions functions;
    LinuxSignal signal;
};

} // namespace haylen::platform
