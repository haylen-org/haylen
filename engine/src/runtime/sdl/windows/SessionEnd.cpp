#include "runtime/sdl/windows/SessionEnd.hpp"

#include <utility>

#include "runtime/sdl/Runtime.hpp"

namespace haylen::platform::sdl::windows {

SessionEnd::SessionEnd(std::shared_ptr<platform::windows::Messages> value) : messages(std::move(value)) {
    messages->add(*this);
}

SessionEnd::~SessionEnd() {
    messages->remove(*this);
}

// Windows sends the message also when another app kept the session, whose first parameter then tells that nothing ends.
void SessionEnd::receive(UINT message, WPARAM wParam, LPARAM) {
    if (message != WM_ENDSESSION || wParam == FALSE) {
        return;
    }

    if (Runtime* runtime = Runtime::find()) {
        runtime->terminate();
    }
}

} // namespace haylen::platform::sdl::windows
