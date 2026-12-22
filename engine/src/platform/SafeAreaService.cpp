#include "platform/SafeAreaService.hpp"

#include <utility>

#include "haylen/platform/SafeAreaClient.hpp"
#include "platform/ContractScreen.hpp"

namespace haylen::platform {

SafeAreaService::SafeAreaService(std::function<math::Insets()> value) : read(std::move(value)) {}

void SafeAreaService::start(const core::TypesClient& types, core::EventsClient value) {
    changedType = SafeAreaClient::SafeAreaChanged::addType(types);
    events = value;
    published = read();
}

void SafeAreaService::publish() {
    const math::Insets current = read();
    if (current == published) {
        return;
    }

    published = current;
    static_cast<void>(SafeAreaClient::SafeAreaChanged::emit(events, changedType, {.left = current.left, .top = current.top, .right = current.right, .bottom = current.bottom}, ""));
}

EdgeInsets SafeAreaService::getInsets() noexcept {
    return ContractScreen::write(read());
}

} // namespace haylen::platform
