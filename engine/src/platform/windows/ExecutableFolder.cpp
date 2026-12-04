#include "platform/ExecutableFolder.hpp"

#include <windows.h>

#include <string>

namespace haylen::platform {

std::optional<std::filesystem::path> ExecutableFolder::get() {
    std::wstring buffer(MAX_PATH, L'\0');
    DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    while (length == buffer.size()) {
        buffer.resize(buffer.size() * 2);
        length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    }

    buffer.resize(length);
    return std::filesystem::path(buffer).parent_path();
}

} // namespace haylen::platform
