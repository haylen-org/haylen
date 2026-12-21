#pragma once

#include "runtime/SystemObserver.hpp"
#include "runtime/linux/Signal.hpp"

namespace haylen::platform::linux {

// Follows the time zone of `TZ`, or else the one that `/etc/localtime` links to, whose changes a file monitor of GIO hears, which the engine loads at run time. A zone that `TZ` names stays for the process, and without GIO the zone of the link is reported once.
class TimeZone final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static constexpr const char* kLocalTime = "/etc/localtime";

    static void report();
    static void changed(void* monitor, void* file, void* other, int event, void* data);

    void* (*newFileForPath)(const char* path) = nullptr;
    void* (*monitorFile)(void* file, int flags, void* cancellable, void** error) = nullptr;
    void (*unrefObject)(void* object) = nullptr;
    Signal signal;
};

} // namespace haylen::platform::linux
