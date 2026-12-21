#include "runtime/windows/Settings.hpp"

#include <windows.h>

namespace haylen::platform::windows {

std::uint32_t Settings::readUserNumber(const wchar_t* key, const wchar_t* name, std::uint32_t missing) {
    DWORD value = 0;
    DWORD size = sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS ? value : missing;
}

} // namespace haylen::platform::windows
