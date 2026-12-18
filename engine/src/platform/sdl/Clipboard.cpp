#include "platform/sdl/Clipboard.hpp"

#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_stdinc.h>

#include <utility>

#include "platform/TextHelper.hpp"

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
#if defined(__APPLE__) && !TARGET_OS_TV
#include "platform/apple/ApplePasteboard.hpp"
#endif

namespace haylen::platform::sdl {

void Clipboard::write(std::string_view text, const std::function<void(SystemAnswer answer)>& callback) {
    if (!SDL_SetClipboardText(TextHelper::toValidUtf8(text).c_str())) {
        callback({.state = SystemAnswer::State::Unsupported, .message = "The clipboard could not be written, since the system refused it."});
        return;
    }

    callback({.state = SystemAnswer::State::Granted});
}

std::string Clipboard::getText() {
    char* text = SDL_GetClipboardText();
    std::string result = text != nullptr ? text : "";
    SDL_free(text);
    return result;
}

// The pasteboards of Apple platforms may ask the person before the app reads them, while Windows, Linux and the clipboard that an Apple TV keeps inside the app answer during the call.
void Clipboard::read(std::function<void(SystemAnswer answer, std::string text)> callback) {
#if defined(__APPLE__) && !TARGET_OS_TV
    ApplePasteboard::read(std::move(callback));
#else
    callback({.state = SystemAnswer::State::Granted}, getText());
#endif
}

} // namespace haylen::platform::sdl
