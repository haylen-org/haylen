#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "haylen/platform/SystemAnswer.hpp"

namespace haylen::platform::sdl {

// The clipboard of the desktops and Apple platforms through SDL, which an Apple TV keeps inside the app since it has no pasteboard. The pasteboards of the other Apple platforms may ask the person before the app reads them, so their services read for the app through `platform::apple::Pasteboard` instead.
class Clipboard final {
  public:
    static void write(std::string_view text, const std::function<void(SystemAnswer answer)>& callback);
    [[nodiscard]] static std::string getText();
    static void read(const std::function<void(SystemAnswer answer, std::string text)>& callback);
};

} // namespace haylen::platform::sdl
