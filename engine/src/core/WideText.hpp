#pragma once

#include <string>
#include <string_view>

namespace haylen::core {

// Converts between the UTF-8 text of the engine and the UTF-16 text of the APIs of Windows, the one place of the engine that does it, for the platform of Windows and the devices of Direct3D alike. Only Windows builds hold it. An instance keeps its buffer, which grows to the longest text it converted and then never allocates.
class WideText final {
  public:
    [[nodiscard]] static std::wstring toWide(std::string_view text);
    [[nodiscard]] static std::string toUtf8(std::wstring_view text);

    // The text as UTF-16 ending in a null character, valid until the next conversion of the instance.
    [[nodiscard]] const wchar_t* convert(std::string_view text);

  private:
    std::wstring buffer;
};

} // namespace haylen::core
