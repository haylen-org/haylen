#include "platform/android/AndroidKeys.hpp"

#include "haylen/platform/Event.hpp"
#include "platform/Player.hpp"

namespace haylen::platform {

void AndroidKeys::receiveBack() {
    Player::postBack();
}

void AndroidKeys::receiveBackKey(bool down) {
    Player::postEvent({.type = down ? Event::Type::KeyDown : Event::Type::KeyUp, .key = input::Key::Escape, .fromBackButton = true});
}

} // namespace haylen::platform
