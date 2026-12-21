#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "platform/SystemObserver.hpp"
#include "platform/windows/WindowsMessages.hpp"

namespace haylen::platform {

// Follows the time zone, which Windows announces to every top-level window when it changes the time or its zone. Windows names its zones in its own way, and the ICU that ships with Windows 10 1903 and later turns them into IANA names, so the zone stays unknown without it.
class WindowsTimeZone final : public SystemObserver, WindowsMessages::Listener {
  public:
    explicit WindowsTimeZone(std::shared_ptr<WindowsMessages> value) : messages(std::move(value)) {}

    void observe() override;
    void stop() override;

  private:
    using TimeZoneForWindowsId = std::int32_t(__cdecl*)(const wchar_t* windowsId, std::int32_t length, const char* region, wchar_t* id, std::int32_t capacity, int* status);

    [[nodiscard]] std::string read() const;
    void receive(UINT message, WPARAM wParam, LPARAM lParam) override;

    std::shared_ptr<WindowsMessages> messages;
    HMODULE icu = nullptr;
    TimeZoneForWindowsId convert = nullptr;
};

} // namespace haylen::platform
