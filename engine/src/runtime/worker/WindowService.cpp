#include "runtime/worker/WindowService.hpp"

#include <emscripten/emscripten.h>

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "haylen/platform/ContractAnswers.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "platform/ContractOutputs.hpp"
#include "platform/ContractWindow.hpp"
#include "platform/RuntimeServices.hpp"
#include "runtime/Player.hpp"
#include "runtime/worker/Runtime.hpp"

// clang-format off
EM_JS(void, haylen_js_set_title, (const char* title), {
    Module.haylenRuntime.page.setTitle(UTF8ToString(title));
});

EM_JS(void, haylen_js_set_cursor, (const char* cursor), {
    Module.haylenRuntime.page.setCursor(UTF8ToString(cursor));
});
// clang-format on

namespace haylen::platform::worker {

WindowService::WindowService(std::shared_ptr<platform::web::Page> value) : page(std::move(value)) {}

// The page hands the worker the canvas for another graphics API a moment later, until which the window stays closed and the runtime asks again.
void WindowService::openFor(gpu::Api api) {
    Window& window = Runtime::find()->getWindow();
    if (!platform::web::Page::readyCanvas(api)) {
        window.close();
        return;
    }

    window.open(Player::getOpeningConfig().window, api);
}

gpu::Api WindowService::getApi() noexcept {
    return Runtime::find()->getWindow().getApi();
}

bool WindowService::hasArea() noexcept {
    Window& window = Runtime::find()->getWindow();
    window.refresh();
    return Window::isOpen() && window.getSurfaceSize().hasArea();
}

GpuSurface WindowService::getSurface() {
    return ContractOutputs::write(Runtime::find()->getWindow().getSurface());
}

// The device that replaces a lost one waits until the browser restored the WebGL2 context of the canvas.
bool WindowService::isContextLost() noexcept {
    return Runtime::find()->getWindow().isGlContextLost();
}

void WindowService::renewContext() {
    Runtime::find()->getWindow().renewGlContext();
}

void WindowService::closeSurface() noexcept {
    Runtime::find()->getWindow().close();
}

math::Vec2 WindowService::getFramebufferSize() noexcept {
    return Runtime::find()->getWindow().getPixelSize();
}

float WindowService::getPixelDensity() noexcept {
    return Runtime::find()->getWindow().getPixelDensity();
}

bool WindowService::isFullscreen() noexcept {
    return platform::web::Page::isFullscreen();
}

// The page puts the element that holds the canvas and its overlay in fullscreen on the screen of the target, as it does for the runtime on the page, in the mode of that screen.
void WindowService::enterFullscreen(const WindowClient::FullscreenTarget& target, HaylenCallback answer) {
    page->setFullscreen(true, target.display, ContractAnswers::hold(answer));
}

void WindowService::leaveFullscreen(HaylenCallback answer) noexcept {
    const SystemDisplaysClient displays = RuntimeServices::require<SystemDisplaysClient>(Player::getKernel());
    page->setFullscreen(false, displays.getWindowDisplayId(), ContractAnswers::hold(answer));
}

void WindowService::setTitle(std::string_view value) noexcept {
    haylen_js_set_title(std::string(value).c_str());
}

void WindowService::setCursor(WindowClient::Cursor value) noexcept {
    cursor = ContractWindow::read(value);
    showCursor();
}

// The page shows the cursor over the canvas only in the mode `normal`, since a locked pointer hides anyway.
void WindowService::showCursor() {
    haylen_js_set_cursor(appliedMouseMode == platform::Window::MouseMode::Normal ? std::string(toCssCursor(cursor)).c_str() : "none");
}

// The page locks the pointer to the canvas, with the raw movement of the mouse that the app asked for, which browsers allow only during an input of the person, and answers once the browser settled it. A lock that the browser refuses gives the page the mode before it again, so the next press never locks the pointer for a mode that the app no longer has.
void WindowService::setMouseMode(WindowClient::MouseMode mode, const WindowClient::MouseModeOptions& options, HaylenCallback answer) noexcept {
    const platform::Window::MouseMode value = ContractWindow::read(mode);
    std::function<void(SystemAnswer answer)> reply = ContractAnswers::hold(answer);
    if (const std::optional<std::string> refusal = platform::web::Page::refuseMouseMode(value)) {
        reply({.state = SystemAnswer::State::Unsupported, .message = *refusal});
        return;
    }

    const platform::Window::MouseMode previous = std::exchange(appliedMouseMode, value);
    const bool previousRaw = std::exchange(appliedMouseRaw, options.raw);
    const std::uint64_t change = ++mouseModeChange;
    showCursor();

    // clang-format off
    page->lockPointer(value == platform::Window::MouseMode::Locked, options.raw, [this, previous, previousRaw, change, reply = std::move(reply)](SystemAnswer result) {
        if (result.state != SystemAnswer::State::Granted && change == mouseModeChange) {
            appliedMouseMode = previous;
            appliedMouseRaw = previousRaw;
            showCursor();
            page->lockPointer(previous == platform::Window::MouseMode::Locked, previousRaw, [](const SystemAnswer&) {});
        }

        reply(std::move(result));
    });
    // clang-format on
}

bool WindowService::canBeTransparent() noexcept {
    return Runtime::find()->getWindow().isTransparent();
}

// The page paces the frames of the worker through its animation frames alone.
bool WindowService::isTakingFrames() noexcept {
    return true;
}

// A page closes no window, so a request to close the window tells the app that it should quit and ends the runtime, as the page of the runtime does.
void WindowService::requestClose() noexcept {
    Player::handleEvent({.type = Event::Type::QuitRequested});
    Runtime::find()->close();
}

void WindowService::close() noexcept {
    Runtime::find()->close();
}

// The apps of pages never end themselves.
bool WindowService::canQuit() noexcept {
    return false;
}

void WindowService::endSplashScreen(float fadeOutSeconds) noexcept {
    platform::web::Page::endSplashScreen(fadeOutSeconds);
}

// The worker delivers every message of the page only once the frame returns, so a halt would never end.
bool WindowService::pumpHaltedEvents() noexcept {
    return false;
}

// The page decides where the focus goes.
void WindowService::setFocusable(bool) noexcept {}

void WindowService::suspendScreenSaver(HaylenCallback answer) noexcept {
    page->setScreenKeptOn(true, ContractAnswers::hold(answer));
}

void WindowService::resumeScreenSaver(HaylenCallback answer) noexcept {
    page->setScreenKeptOn(false, ContractAnswers::hold(answer));
}

void WindowService::setFrameRate(std::int32_t framesPerSecond) noexcept {
    Runtime::find()->setFrameRate(framesPerSecond);
}

void WindowService::setVsync(bool value) noexcept {
    Runtime::find()->getWindow().setVsync(value);
}

void WindowService::setMaxPixelDensity(float cap) noexcept {
    Window& window = Runtime::find()->getWindow();
    window.setMaxPixelDensity(cap);
    window.refresh();
}

std::string_view WindowService::toCssCursor(platform::Window::Cursor value) noexcept {
    switch (value) {
    case platform::Window::Cursor::IBeam:
        return "text";
    case platform::Window::Cursor::Crosshair:
        return "crosshair";
    case platform::Window::Cursor::PointingHand:
        return "pointer";
    case platform::Window::Cursor::ResizeHorizontal:
        return "ew-resize";
    case platform::Window::Cursor::ResizeVertical:
        return "ns-resize";
    case platform::Window::Cursor::ResizeDiagonalDown:
        return "nwse-resize";
    case platform::Window::Cursor::ResizeDiagonalUp:
        return "nesw-resize";
    case platform::Window::Cursor::ResizeAll:
        return "move";
    case platform::Window::Cursor::NotAllowed:
        return "not-allowed";
    default:
        return "default";
    }
}

} // namespace haylen::platform::worker
