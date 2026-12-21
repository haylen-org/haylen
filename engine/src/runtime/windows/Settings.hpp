#pragma once

#include <cstdint>

namespace haylen::platform::windows {

// Reads the settings of the user of Windows that the registry keeps, which need no window, such as the app theme of the personalization settings and the text size of the accessibility settings.
class Settings final {
  public:
    static constexpr const wchar_t* kPersonalizeKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
    static constexpr const wchar_t* kAccessibilityKey = L"Software\\Microsoft\\Accessibility";

    // Returns the number of a value of the key under the current user, or `missing` when the value is not there.
    [[nodiscard]] static std::uint32_t readUserNumber(const wchar_t* key, const wchar_t* name, std::uint32_t missing);
};

} // namespace haylen::platform::windows
