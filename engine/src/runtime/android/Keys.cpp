#include "runtime/android/Keys.hpp"

#include "haylen/platform/Event.hpp"
#include "runtime/Player.hpp"

namespace haylen::platform::android {

void Keys::receiveBack() {
    Player::postBack();
}

void Keys::receiveBackKey(bool down) {
    Player::postEvent({.type = down ? Event::Type::KeyDown : Event::Type::KeyUp, .key = input::Key::Escape, .fromBackButton = true});
}

} // namespace haylen::platform::android
