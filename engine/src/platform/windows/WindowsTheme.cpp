#include "platform/windows/WindowsTheme.hpp"

#include <string_view>

#include "platform/Process.hpp"
#include "platform/windows/WindowsSettings.hpp"

namespace haylen::platform {

void WindowsTheme::observe() {
    messages->add(*this);
    Process::getCurrent().getSystemState().reportTheme(read());
}

void WindowsTheme::stop() {
    messages->remove(*this);
}

Theme WindowsTheme::read() {
    return WindowsSettings::readUserNumber(WindowsSettings::kPersonalizeKey, L"AppsUseLightTheme", 1) == 0 ? Theme::Dark : Theme::Light;
}

void WindowsTheme::receive(UINT message, WPARAM, LPARAM lParam) {
    if (message == WM_SETTINGCHANGE && lParam != 0 && std::wstring_view(reinterpret_cast<const wchar_t*>(lParam)) == L"ImmersiveColorSet") {
        Process::getCurrent().getSystemState().reportTheme(read());
    }
}

} // namespace haylen::platform
