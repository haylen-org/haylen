#include "runtime/windows/System.hpp"

#include <windows.h>

#include <cstddef>
#include <string_view>

#include "core/WideText.hpp"

namespace haylen::platform::windows {

SystemInfo System::getInfo() {
    return {
        .os = SystemInfo::Os::Windows,
        .osVersion = getSystemVersion(),
        .deviceModel = readMachineText(kBiosKey, L"SystemProductName"),
        .manufacturer = readMachineText(kBiosKey, L"SystemManufacturer"),
        .deviceKind = SystemInfo::DeviceKind::Desktop,
        .cpuName = readMachineText(kProcessorKey, L"ProcessorNameString"),
        .cpuCores = static_cast<int>(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)),
        .memoryBytes = getMemory(),
        .touchTarget = kTouchTarget,
    };
}

// Reads the real version from `ntdll`, because `GetVersionEx` reports an older one to applications without a compatibility manifest.
std::string System::getSystemVersion() {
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

std::uint64_t System::getMemory() {
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    return GlobalMemoryStatusEx(&memory) ? memory.ullTotalPhys : 0;
}

// Values of the registry may carry spaces around them, as the names of processors often do.
std::string System::readMachineText(const wchar_t* key, const wchar_t* name) {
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

    return core::WideText::toUtf8(value.substr(first, value.find_last_not_of(L' ') - first + 1));
}

} // namespace haylen::platform::windows
