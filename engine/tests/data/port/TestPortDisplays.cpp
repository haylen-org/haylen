#include "TestPortDisplays.hpp"

#include "TestPortWindow.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/Answer.hpp"

namespace haylen::platform {

SystemDisplaysClient::List TestPortDisplays::getDisplays() {
    const math::Rect2D frame = getWindowFrame();
    screen = SystemDisplaysClient::Display::toC({.id = kId, .name = "Test port", .bounds = frame, .workArea = frame, .pixelDensity = 1.0F, .primary = true});
    return {.displays = {&screen, 1}};
}

std::string_view TestPortDisplays::getWindowDisplayId() {
    return kId;
}

bool TestPortDisplays::hasUnlistedDisplays() noexcept {
    return false;
}

// The one screen is every display of the port, so the request has nothing to ask for.
void TestPortDisplays::requestEveryScreen(HaylenCallback answer) {
    const core::ContractCallback callback(answer);
    const HaylenPlatformAnswer granted = Answer::toC({.state = AnswerState::Granted});
    callback.invoke(granted.header);
}

math::Rect2D TestPortDisplays::getWindowFrame() {
    return {0.0F, 0.0F, TestPortWindow::kSize.x, TestPortWindow::kSize.y};
}

} // namespace haylen::platform
