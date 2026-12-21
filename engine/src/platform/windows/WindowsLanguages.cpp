#include "platform/windows/WindowsLanguages.hpp"

#include <cstddef>
#include <string_view>

#include "core/WideText.hpp"
#include "platform/Process.hpp"

namespace haylen::platform {

void WindowsLanguages::observe() {
    messages->add(*this);
    Process::getCurrent().getSystemState().reportLanguages(read());
}

void WindowsLanguages::stop() {
    messages->remove(*this);
}

// The languages arrive as one buffer of texts that each end with a null, followed by one more null.
std::vector<std::string> WindowsLanguages::read() {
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
        languages.push_back(core::WideText::toUtf8(std::wstring_view(buffer).substr(start, end - start)));
        start = end + 1;
    }

    return languages;
}

void WindowsLanguages::receive(UINT message, WPARAM, LPARAM lParam) {
    if (message == WM_SETTINGCHANGE && lParam != 0 && std::wstring_view(reinterpret_cast<const wchar_t*>(lParam)) == L"intl") {
        Process::getCurrent().getSystemState().reportLanguages(read());
    }
}

} // namespace haylen::platform
