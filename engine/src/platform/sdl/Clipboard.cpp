#include "platform/sdl/Clipboard.hpp"

#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_stdinc.h>

#include "platform/TextHelper.hpp"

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

// The clipboards of Windows, Linux and the one that an Apple TV keeps inside the app answer during the call.
void Clipboard::read(const std::function<void(SystemAnswer answer, std::string text)>& callback) {
    callback({.state = SystemAnswer::State::Granted}, getText());
}

} // namespace haylen::platform::sdl
