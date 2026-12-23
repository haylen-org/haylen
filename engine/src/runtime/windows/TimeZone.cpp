#include "runtime/windows/TimeZone.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "core/WideText.hpp"
#include "runtime/Process.hpp"

namespace haylen::platform::windows {

// The library of ICU stays loaded while the observer follows the zone, since every change reads it again.
void TimeZone::observe() {
    icu = LoadLibraryExW(L"icu.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (icu != nullptr) {
        const FARPROC found = GetProcAddress(icu, "ucal_getTimeZoneIDForWindowsID");
        convert = reinterpret_cast<TimeZoneForWindowsId>(reinterpret_cast<void (*)()>(found));
        const FARPROC foundDefault = GetProcAddress(icu, "ucal_setDefaultTimeZone");
        setDefault = reinterpret_cast<SetDefaultZone>(reinterpret_cast<void (*)()>(foundDefault));
    }

    messages->add(*this);
    known = read();
    Process::getCurrent().getSystemState().reportTimeZone(known);
}

void TimeZone::stop() {
    messages->remove(*this);
    convert = nullptr;
    setDefault = nullptr;
    if (icu != nullptr) {
        FreeLibrary(icu);
        icu = nullptr;
    }
}

std::string TimeZone::read() const {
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

// Windows sends the same message for a new time and for a new zone. ICU keeps the zone that it read first for the process, which the formatter of the dates of the device writes in, so it takes each new zone from here.
void TimeZone::receive(UINT message, WPARAM, LPARAM) {
    if (message != WM_TIMECHANGE) {
        return;
    }

    std::string zone = read();
    if (zone == known) {
        return;
    }

    known = std::move(zone);
    if (setDefault != nullptr && !known.empty()) {
        int status = 0;
        setDefault(core::WideText::toWide(known).c_str(), &status);
    }

    Process::getCurrent().getSystemState().reportTimeZone(known);
}

} // namespace haylen::platform::windows
