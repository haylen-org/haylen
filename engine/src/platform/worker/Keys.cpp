#include "platform/worker/Keys.hpp"

namespace haylen::platform::worker {

input::Key Keys::fromCode(std::string_view code) noexcept {
    return fromName(code).value_or(input::Key::Unknown);
}

} // namespace haylen::platform::worker
