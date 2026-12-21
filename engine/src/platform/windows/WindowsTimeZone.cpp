#include "platform/windows/WindowsTimeZone.hpp"

#include <array>
#include <cstddef>
#include <string_view>

#include "core/WideText.hpp"
#include "platform/Process.hpp"

namespace haylen::platform {

// The library of ICU stays loaded while the observer follows the zone, since every change reads it again.
void WindowsTimeZone::observe() {
    icu = LoadLibraryExW(L"icu.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (icu != nullptr) {
        const FARPROC found = GetProcAddress(icu, "ucal_getTimeZoneIDForWindowsID");
        convert = reinterpret_cast<TimeZoneForWindowsId>(reinterpret_cast<void (*)()>(found));
    }

    messages->add(*this);
    Process::getCurrent().getSystemState().reportTimeZone(read());
}

void WindowsTimeZone::stop() {
    messages->remove(*this);
    convert = nullptr;
    if (icu != nullptr) {
        FreeLibrary(icu);
        icu = nullptr;
    }
}

std::string WindowsTimeZone::read() const {
    DYNAMIC_TIME_ZONE_INFORMATION zone{};
    if (convert == nullptr || GetDynamicTimeZoneInformation(&zone) == TIME_ZONE_ID_INVALID) {
        return {};
    }

    std::array<wchar_t, 128> id{};
    int status = 0;
    const std::int32_t length = convert(zone.TimeZoneKeyName, -1, nullptr, id.data(), static_cast<std::int32_t>(id.size()), &status);
    if (status > 0 || length <= 0) {
        return {};
    }

    return core::WideText::toUtf8(std::wstring_view(id.data(), static_cast<std::size_t>(length)));
}

void WindowsTimeZone::receive(UINT message, WPARAM, LPARAM) {
    if (message == WM_TIMECHANGE) {
        Process::getCurrent().getSystemState().reportTimeZone(read());
    }
}

} // namespace haylen::platform
