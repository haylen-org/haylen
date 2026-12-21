#pragma once

#include <string_view>

namespace haylen::gpu {

// The desktop that the system gives a process to show its windows on. Windows gives none to a process that a service or a remote shell starts, and no graphics API makes a swapchain there, so a device that cannot make one says why.
class Desktop final {
  public:
    // The reason that a device names when the process has no desktop, the end of a sentence that begins with what the device could not do.
    static constexpr std::string_view kMissing = "Windows gives this process no desktop to show a window on, as for a service";

    Desktop() = delete;

    // Whether the system tells that the process has no desktop to show a window on, and `false` where the system has no such state or does not tell.
    [[nodiscard]] static bool isMissing() noexcept;
};

} // namespace haylen::gpu
