#include "TestPortWindowService.hpp"

#include "TestPortRuntime.hpp"
#include "TestPortWindow.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/gpu/SurfaceKind.hpp"
#include "haylen/platform/AnswerState.hpp"
#include "haylen/platform/PixelDensityCap.hpp"

namespace haylen::platform {

void TestPortWindowService::openFor(gpu::Api value) {
    api = value;
}

gpu::Api TestPortWindowService::getApi() noexcept {
    return api;
}

bool TestPortWindowService::hasArea() noexcept {
    return true;
}

GpuSurface TestPortWindowService::getSurface() {
    const gpu::Surface::Size size = runtime.getWindow().getSurfaceSize();
    return {.kind = gpu::SurfaceKind::Port, .width = size.width, .height = size.height, .windowWidth = size.windowWidth, .windowHeight = size.windowHeight, .sampleCount = 1, .vsync = true};
}

// The test port has no context that the GPU loses.
bool TestPortWindowService::isContextLost() noexcept {
    return false;
}

void TestPortWindowService::renewContext() {}

void TestPortWindowService::closeSurface() noexcept {
    api = gpu::Api::None;
}

math::Vec2 TestPortWindowService::getFramebufferSize() noexcept {
    const gpu::Surface::Size size = runtime.getWindow().getSurfaceSize();
    return {static_cast<float>(size.width), static_cast<float>(size.height)};
}

float TestPortWindowService::getPixelDensity() noexcept {
    return PixelDensityCap::getShare(runtime.getWindow().getSurfaceSize());
}

// The window of the test port always fills its one screen, in its one mode.
bool TestPortWindowService::isFullscreen() noexcept {
    return true;
}

void TestPortWindowService::enterFullscreen(const WindowClient::FullscreenTarget& target, HaylenCallback answer) {
    if (target.exclusive) {
        send(answer, {.state = AnswerState::Unsupported, .message = "The screen of the test port has one mode."});
        return;
    }

    send(answer, {.state = AnswerState::Granted});
}

void TestPortWindowService::leaveFullscreen(HaylenCallback answer) noexcept {
    send(answer, {.state = AnswerState::Unsupported, .message = "The window of the test port always fills its screen."});
}

// The screen of the test port shows no title and no cursor.
void TestPortWindowService::setTitle(std::string_view) noexcept {}

void TestPortWindowService::setCursor(WindowClient::Cursor) noexcept {}

void TestPortWindowService::setMouseMode(WindowClient::MouseMode mode, const WindowClient::MouseModeOptions&, HaylenCallback answer) noexcept {
    if (mode != WindowClient::MouseMode::Normal) {
        send(answer, {.state = AnswerState::Unsupported, .message = "The test port has no pointer to hide, lock or confine."});
        return;
    }

    send(answer, {.state = AnswerState::Granted});
}

bool TestPortWindowService::canBeTransparent() noexcept {
    return false;
}

bool TestPortWindowService::isTakingFrames() noexcept {
    return true;
}

void TestPortWindowService::requestClose() noexcept {
    runtime.requestClose();
}

void TestPortWindowService::close() noexcept {
    runtime.close();
}

// The test port runs on a desktop, whose processes end when their app quits.
bool TestPortWindowService::canQuit() noexcept {
    return true;
}

// The test port shows no splash of its own.
void TestPortWindowService::endSplashScreen(float) noexcept {}

// The window of the test port has no events of its own, so a halt keeps nothing of the platform waiting.
bool TestPortWindowService::pumpHaltedEvents() noexcept {
    return false;
}

// The test port has no other windows to give the focus to.
void TestPortWindowService::setFocusable(bool) noexcept {}

// The test port has no screen saver, so its screen stays on.
void TestPortWindowService::suspendScreenSaver(HaylenCallback answer) noexcept {
    send(answer, {.state = AnswerState::Granted});
}

void TestPortWindowService::resumeScreenSaver(HaylenCallback answer) noexcept {
    send(answer, {.state = AnswerState::Granted});
}

// The runtime of the test port plays frames of a fixed length that no display paces.
void TestPortWindowService::setFrameRate(std::int32_t) noexcept {}

// The device of the test port shows nothing on a display, so nothing waits for its refresh.
void TestPortWindowService::setVsync(bool) noexcept {}

void TestPortWindowService::setMaxPixelDensity(float cap) noexcept {
    runtime.getWindow().setMaxPixelDensity(cap);
}

void TestPortWindowService::send(HaylenCallback callback, const Answer& value) {
    const core::ContractCallback held(callback);
    const HaylenPlatformAnswer answer = Answer::toC(value);
    held.invoke(answer.header);
}

} // namespace haylen::platform
