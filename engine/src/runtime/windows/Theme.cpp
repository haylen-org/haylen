#include "runtime/windows/Theme.hpp"

#include <string_view>

#include "runtime/Process.hpp"
#include "runtime/windows/Settings.hpp"

namespace haylen::platform::windows {

void Theme::observe() {
    messages->add(*this);
    Process::getCurrent().getSystemState().reportTheme(read());
}

void Theme::stop() {
    messages->remove(*this);
}

platform::Theme Theme::read() {
    return Settings::readUserNumber(Settings::kPersonalizeKey, L"AppsUseLightTheme", 1) == 0 ? platform::Theme::Dark : platform::Theme::Light;
}

void Theme::receive(UINT message, WPARAM, LPARAM lParam) {
    if (message == WM_SETTINGCHANGE && lParam != 0 && std::wstring_view(reinterpret_cast<const wchar_t*>(lParam)) == L"ImmersiveColorSet") {
        Process::getCurrent().getSystemState().reportTheme(read());
    }
}

} // namespace haylen::platform::windows
