#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "runtime/SystemObserver.hpp"
#include "runtime/windows/Messages.hpp"

namespace haylen::platform::windows {

// Follows the time zone, which Windows announces to every top-level window when it changes the time or its zone. Windows names its zones in its own way, and the ICU that ships with Windows 10 1903 and later turns them into IANA names, so the zone stays unknown without it.
class TimeZone final : public SystemObserver, Messages::Listener {
  public:
    explicit TimeZone(std::shared_ptr<Messages> value) : messages(std::move(value)) {}

    void observe() override;
    void stop() override;

  private:
    using TimeZoneForWindowsId = std::int32_t(__cdecl*)(const wchar_t* windowsId, std::int32_t length, const char* region, wchar_t* id, std::int32_t capacity, int* status);
    using SetDefaultZone = void(__cdecl*)(const wchar_t* id, int* status);

    [[nodiscard]] std::string read() const;
    void receive(UINT message, WPARAM wParam, LPARAM lParam) override;

    std::shared_ptr<Messages> messages;
    HMODULE icu = nullptr;
    TimeZoneForWindowsId convert = nullptr;
    SetDefaultZone setDefault = nullptr;
    std::string known;
};

} // namespace haylen::platform::windows
