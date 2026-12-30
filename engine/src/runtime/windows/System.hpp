#pragma once

#include <cstdint>
#include <string>

#include "haylen/platform/SystemInfo.hpp"

namespace haylen::platform::windows {

// What the device that runs Windows is, which the observers of the system leave to this class while they follow what changes.
class System final {
  public:
    [[nodiscard]] static SystemInfo getInfo();

  private:
    static constexpr const wchar_t* kBiosKey = L"HARDWARE\\DESCRIPTION\\System\\BIOS";
    static constexpr const wchar_t* kProcessorKey = L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";

    // The effective pixels of the smallest control that the guidelines of Windows ask for.
    static constexpr float kTouchTarget = 40.0F;

    [[nodiscard]] static std::string getSystemVersion();
    [[nodiscard]] static std::uint64_t getMemory();
    [[nodiscard]] static std::string readMachineText(const wchar_t* key, const wchar_t* name);
};

} // namespace haylen::platform::windows
