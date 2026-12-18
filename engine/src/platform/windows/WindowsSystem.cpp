#include "platform/windows/WindowsSystem.hpp"

#include <windows.h>

#include <array>
#include <cstddef>
#include <string_view>

#include "platform/Process.hpp"
#include "platform/windows/WindowsPowerStatus.hpp"
#include "platform/windows/WindowsSettings.hpp"
#include "platform/windows/WindowsText.hpp"

namespace haylen::platform {

SystemInfo WindowsSystem::getInfo() {
    return {
        .os = SystemInfo::Os::Windows,
        .osVersion = getSystemVersion(),
        .deviceModel = readMachineText(kBiosKey, L"SystemProductName"),
        .manufacturer = readMachineText(kBiosKey, L"SystemManufacturer"),
        .deviceKind = SystemInfo::DeviceKind::Desktop,
        .cpuName = readMachineText(kProcessorKey, L"ProcessorNameString"),
        .cpuCores = static_cast<int>(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)),
        .memoryBytes = getMemory(),
    };
}

void WindowsSystem::reportTheme() {
    Process::getCurrent().getSystemState().reportTheme(WindowsSettings::readTheme());
}

void WindowsSystem::reportLanguages() {
    Process::getCurrent().getSystemState().reportLanguages(getLanguages());
}

void WindowsSystem::reportAccessibility() {
    Process::getCurrent().getSystemState().reportAccessibilitySettings(WindowsSettings::readAccessibility());
}

// The status flag tells whether the battery saver, which Windows 11 calls the energy saver, is on.
void WindowsSystem::reportPowerStatus() {
    SYSTEM_POWER_STATUS status{};
    if (!GetSystemPowerStatus(&status)) {
        return;
    }

    Process::getCurrent().getSystemState().reportBattery(WindowsPowerStatus::toBattery(status.ACLineStatus, status.BatteryFlag, status.BatteryLifePercent));
    Process::getCurrent().getSystemState().reportPowerSaving(status.SystemStatusFlag == kPowerSaverOn);
}

void WindowsSystem::reportTimeZone() {
    Process::getCurrent().getSystemState().reportTimeZone(getTimeZone());
}

// Reads the real version from `ntdll`, because `GetVersionEx` reports an older one to applications without a compatibility manifest.
std::string WindowsSystem::getSystemVersion() {
    using RtlGetVersion = LONG(WINAPI*)(PRTL_OSVERSIONINFOW);
    // The function that `GetProcAddress` answers has no type of its own, so it takes its type through the function type that stands for any function.
    const FARPROC found = GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
    const auto readVersion = reinterpret_cast<RtlGetVersion>(reinterpret_cast<void (*)()>(found));
    RTL_OSVERSIONINFOW info{};
    info.dwOSVersionInfoSize = sizeof(info);
    if (readVersion == nullptr || readVersion(&info) != 0) {
        return {};
    }

    return std::to_string(info.dwMajorVersion) + "." + std::to_string(info.dwMinorVersion) + "." + std::to_string(info.dwBuildNumber);
}

// The languages arrive as one buffer of texts that each end with a null, followed by one more null.
std::vector<std::string> WindowsSystem::getLanguages() {
    ULONG count = 0;
    ULONG size = 0;
    if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, nullptr, &size)) {
        return {};
    }

    std::wstring buffer(size, L'\0');
    if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, buffer.data(), &size)) {
        return {};
    }

    std::vector<std::string> languages;
    for (std::size_t start = 0; start < buffer.size() && buffer[start] != L'\0';) {
        const std::size_t end = buffer.find(L'\0', start);
        languages.push_back(WindowsText::toUtf8(std::wstring_view(buffer).substr(start, end - start)));
        start = end + 1;
    }

    return languages;
}

// Windows names its time zones in its own way, and the ICU that ships with Windows 10 1903 and later turns them into IANA names. The library stays loaded for the process, since every change of the zone reads it again.
std::string WindowsSystem::getTimeZone() {
    using TimeZoneForWindowsId = std::int32_t(__cdecl*)(const wchar_t* windowsId, std::int32_t length, const char* region, wchar_t* id, std::int32_t capacity, int* status);
    DYNAMIC_TIME_ZONE_INFORMATION zone{};
    static const HMODULE icu = LoadLibraryExW(L"icu.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (icu == nullptr || GetDynamicTimeZoneInformation(&zone) == TIME_ZONE_ID_INVALID) {
        return {};
    }

    const FARPROC found = GetProcAddress(icu, "ucal_getTimeZoneIDForWindowsID");
    const auto convert = reinterpret_cast<TimeZoneForWindowsId>(reinterpret_cast<void (*)()>(found));
    if (convert == nullptr) {
        return {};
    }

    std::array<wchar_t, 128> id{};
    int status = 0;
    const std::int32_t length = convert(zone.TimeZoneKeyName, -1, nullptr, id.data(), static_cast<std::int32_t>(id.size()), &status);
    if (status > 0 || length <= 0) {
        return {};
    }

    return WindowsText::toUtf8(std::wstring_view(id.data(), static_cast<std::size_t>(length)));
}

std::uint64_t WindowsSystem::getMemory() {
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    return GlobalMemoryStatusEx(&memory) ? memory.ullTotalPhys : 0;
}

// Values of the registry may carry spaces around them, as the names of processors often do.
std::string WindowsSystem::readMachineText(const wchar_t* key, const wchar_t* name) {
    DWORD size = 0;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, key, name, RRF_RT_REG_SZ, nullptr, nullptr, &size) != ERROR_SUCCESS) {
        return {};
    }

    std::wstring text(size / sizeof(wchar_t), L'\0');
    if (RegGetValueW(HKEY_LOCAL_MACHINE, key, name, RRF_RT_REG_SZ, nullptr, text.data(), &size) != ERROR_SUCCESS) {
        return {};
    }

    const std::wstring_view value(text.c_str());
    const std::size_t first = value.find_first_not_of(L' ');
    if (first == std::wstring_view::npos) {
        return {};
    }

    return WindowsText::toUtf8(value.substr(first, value.find_last_not_of(L' ') - first + 1));
}

} // namespace haylen::platform
