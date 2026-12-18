#include "platform/sdl/WindowService.hpp"

#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_video.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <utility>
#include <vector>

#include "haylen/core/Log.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/platform/DesktopClient.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "platform/ContractAnswers.hpp"
#include "platform/ContractDisplays.hpp"
#include "platform/ContractOutputs.hpp"
#include "platform/ContractWindow.hpp"
#include "platform/Player.hpp"
#include "platform/RuntimeServices.hpp"
#include "platform/TextHelper.hpp"
#include "platform/sdl/Runtime.hpp"

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
#if defined(__APPLE__) && TARGET_OS_IOS
#include "platform/apple/ApplePointer.hpp"
#endif
#if defined(__APPLE__) && !TARGET_OS_OSX
#include "platform/apple/AppleSplash.hpp"
#elif defined(__EMSCRIPTEN__)
#include "platform/web/WebPage.hpp"
#endif

namespace haylen::platform::sdl {

WindowService* WindowService::current = nullptr;

WindowService::WindowService(std::function<void(const WindowStyle& value)> applyStyle) : styler(std::move(applyStyle)) {
    current = this;
}

WindowService::~WindowService() {
    current = nullptr;
}

// A fullscreen window keeps the style of the platform until it leaves fullscreen.
void WindowService::setStyle(const WindowStyle& value) {
    style = value;
    if (!isFullscreen()) {
        styler(value);
    }
}

// The window opens where `haylen.json` places it on the desktop.
void WindowService::openFor(GpuApi api) {
    Runtime::find()->getWindow().open(Player::getOpeningConfig().window, ContractWindow::read(api));
    if (const std::optional<math::Rect> frame = Player::getOpeningFrame()) {
        RuntimeServices::find<DesktopClient>(Player::getKernel()).setWindowFrame(*frame);
    }
}

GpuApi WindowService::getApi() noexcept {
    return ContractWindow::write(Runtime::find()->getWindow().getApi());
}

bool WindowService::hasArea() noexcept {
    Window& window = Runtime::find()->getWindow();
    window.refresh();
    return window.getSurfaceSize().hasArea();
}

GpuSurface WindowService::getSurface() {
    return ContractOutputs::write(Runtime::find()->getWindow().getSurface());
}

// Only a page waits for the browser to restore the WebGL2 context of its canvas.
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

// The scale is the framebuffer pixels per point, which SDL measures through the pixels per unit of the window and the scale of the display where window units are pixels, as on Windows and X11, and which the pixel density cap lowers.
float WindowService::getDpiScale() noexcept {
    return Runtime::find()->getWindow().getDpiScale();
}

bool WindowService::isFullscreen() noexcept {
#if defined(__EMSCRIPTEN__)
    return WebPage::isFullscreen();
#else
    return (SDL_GetWindowFlags(Runtime::find()->getWindow().get()) & SDL_WINDOW_FULLSCREEN) != 0U;
#endif
}

// The page puts the element that holds the canvas and its overlay in fullscreen, so the fields and the views of plugins stay over the app, on the screen that the Fullscreen API takes. Desktops move the window, and the other platforms keep it on its display, in the mode that the system picks.
void WindowService::enterFullscreen(const WindowClient::FullscreenTarget& target, HaylenCallback answer) {
    Answer reply = ContractAnswers::hold(answer);
    const std::optional<Display::Mode> mode = ContractWindow::readMode(target);
#if defined(__EMSCRIPTEN__)
    WebPage::setFullscreen(true, target.display, std::move(reply));
#else
    if (styler) {
        enterDesktopFullscreen(target.display, mode, std::move(reply));
        return;
    }

    const SystemDisplaysClient displays = RuntimeServices::require<SystemDisplaysClient>(Player::getKernel());
    if (target.display != displays.getWindowDisplayId() || mode) {
        reply({.state = SystemAnswer::State::Unsupported, .message = "The window of this platform stays on the display that shows it, in the mode that the system picks."});
        return;
    }

    applyFullscreen(true, std::move(reply));
#endif
}

void WindowService::leaveFullscreen(HaylenCallback answer) noexcept {
    Answer reply = ContractAnswers::hold(answer);
#if defined(__EMSCRIPTEN__)
    const SystemDisplaysClient displays = RuntimeServices::require<SystemDisplaysClient>(Player::getKernel());
    WebPage::setFullscreen(false, displays.getWindowDisplayId(), std::move(reply));
#else
    applyFullscreen(false, std::move(reply));
#endif
}

// The window of SDL answers once SDL reports the mode it asked for: during the call where SDL changes the mode at once, as on Windows or for a hidden window, and at the end of the animation where the system animates the window into it, as on macOS. SDL never reports a change that the system reverts before it ends, such as one that a newer change replaces on macOS, so the mode that SDL reports right after the call is the one the window keeps.
void WindowService::applyFullscreen(bool value, Answer answer) {
    if (!fullscreenRequest.isPending() && isFullscreen() == value) {
        answer({.state = SystemAnswer::State::Granted});
        return;
    }

    fullscreenRequest.begin(value, std::move(answer));

    if (!SDL_SetWindowFullscreen(Runtime::find()->getWindow().get(), value)) {
        fullscreenRequest.fail({.state = SystemAnswer::State::Unsupported, .message = std::format("The window could not {} fullscreen, since the window system refused it.", value ? "go" : "leave")});
        return;
    }

    fullscreenRequest.reach(isFullscreen());
}

// Leaving fullscreen forgets the exclusive mode, so a fullscreen that the system starts covers the display at the mode of the desktop, and gives back the style of the window, which may have lost its decorations or its fixed size. A window that leaves only on its way to fullscreen on another display keeps both, and covers that display once it left.
void WindowService::followFullscreen(bool entered) {
    if (!entered && fullscreenRequest.isLeaving()) {
        coverDisplay(fullscreenRequest.takeDestination());
        return;
    }

    if (!entered && !fullscreenRequest.isEntering()) {
        SDL_SetWindowFullscreenMode(Runtime::find()->getWindow().get(), nullptr);
        if (style) {
            styler(*style);
        }
    }

    fullscreenRequest.reach(entered);
}

// The modes of SDL count their size in the units of the desktop, whose pixels are the size times the density.
std::optional<SDL_DisplayMode> WindowService::findMode(SDL_DisplayID display, const Display::Mode& mode) {
    constexpr float kRateTolerance = 0.5F;
    int count = 0;
    SDL_DisplayMode** modes = SDL_GetFullscreenDisplayModes(display, &count);
    std::optional<SDL_DisplayMode> found;
    for (int index = 0; index < count && !found; ++index) {
        const SDL_DisplayMode& candidate = *modes[index];
        const Display::Mode described = sdl::Window::describeMode(candidate);
        const bool size = described.width == mode.width && described.height == mode.height;
        if (size && std::abs(candidate.refresh_rate - mode.refreshRate) <= kRateTolerance) {
            found = candidate;
        }
    }

    SDL_free(static_cast<void*>(modes));
    return found;
}

// A fullscreen window leaves fullscreen before it moves, and covers the display that the app chose once SDL reports that it left, so the frame thread never waits for the animation of the system. A hidden window takes its fullscreen only when it shows, so it moves at once.
void WindowService::enterDesktopFullscreen(std::string_view displayId, const std::optional<Display::Mode>& mode, Answer answer) {
    SDL_Window* window = Runtime::find()->getWindow().get();
    const std::vector<Display> displays = ContractDisplays::read(RuntimeServices::require<SystemDisplaysClient>(Player::getKernel()));
    const auto found = std::ranges::find(displays, displayId, &Display::id);
    if (found == displays.end()) {
        answer({.state = SystemAnswer::State::Unsupported, .message = std::format("The display \"{}\" is not connected.", displayId)});
        return;
    }

    const SDL_DisplayID display = sdl::Window::findDisplay(*found);
    const std::optional<SDL_DisplayMode> exclusive = mode ? findMode(display, *mode) : std::nullopt;
    if (mode && !exclusive) {
        answer({.state = SystemAnswer::State::Unsupported, .message = std::format("SDL lists no fullscreen mode of {} by {} pixels at {} frames per second.", mode->width, mode->height, mode->refreshRate)});
        return;
    }

    const SDL_DisplayMode* currentMode = SDL_GetWindowFullscreenMode(window);
    const bool sameMode = exclusive ? currentMode != nullptr && currentMode->w == exclusive->w && currentMode->h == exclusive->h && currentMode->refresh_rate == exclusive->refresh_rate && currentMode->pixel_density == exclusive->pixel_density : currentMode == nullptr;
    if (!fullscreenRequest.isPending() && isFullscreen() && sameMode && SDL_GetDisplayForWindow(window) == display) {
        answer({.state = SystemAnswer::State::Granted});
        return;
    }

    FullscreenRequest::Destination destination{.display = display, .mode = exclusive, .displayId = std::string(displayId)};
    const bool hidden = (SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN) != 0U;
    if (!isFullscreen() || hidden) {
        fullscreenRequest.begin(true, std::move(answer));
        coverDisplay(destination);
        return;
    }

    fullscreenRequest.beginLeaving(std::move(destination), std::move(answer));

    if (!SDL_SetWindowFullscreen(window, false)) {
        fullscreenRequest.fail({.state = SystemAnswer::State::Unsupported, .message = std::format("The window could not leave fullscreen to cover the display \"{}\", since the window system refused it.", displayId)});
    }
}

// SDL keeps the display of a move that the system has not finished for the fullscreen that follows it, so the window covers the display it moves to.
void WindowService::coverDisplay(const FullscreenRequest::Destination& destination) {
    SDL_Window* window = Runtime::find()->getWindow().get();
    if (SDL_GetDisplayForWindow(window) != destination.display) {
        const int centered = static_cast<int>(SDL_WINDOWPOS_CENTERED_DISPLAY(destination.display));
        SDL_SetWindowPosition(window, centered, centered);
    }

    const SDL_DisplayMode* mode = destination.mode ? &*destination.mode : nullptr;
    if (!SDL_SetWindowFullscreenMode(window, mode) || !SDL_SetWindowFullscreen(window, true)) {
        fullscreenRequest.fail({.state = SystemAnswer::State::Unsupported, .message = "The window could not go fullscreen on the display \"" + destination.displayId + "\", since the window system refused it."});
        return;
    }

    fullscreenRequest.reach(isFullscreen());
}

// The windows of the systems take only UTF-8 titles, and the one of macOS ends the app on any other.
void WindowService::setTitle(std::string_view value) noexcept {
    SDL_SetWindowTitle(Runtime::find()->getWindow().get(), TextHelper::toValidUtf8(value).c_str());
}

void WindowService::setCursor(WindowClient::Cursor value) noexcept {
    Runtime::find()->showCursor(ContractWindow::read(value));
}

void WindowService::setMouseMode(WindowClient::MouseMode mode, HaylenCallback answer) noexcept {
    applyMouseMode(ContractWindow::read(mode), ContractAnswers::hold(answer));
}

// A mode that the system may refuse, the lock of a browser or of an iPad, keeps the mode before it unless the system grants it, so the pointer never locks later for a mode that the app no longer has.
void WindowService::applyMouseMode(platform::Window::MouseMode value, Answer answer) {
    if (const std::optional<std::string> refusal = refuseMouseMode(value)) {
        answer({.state = SystemAnswer::State::Unsupported, .message = *refusal});
        return;
    }

    const platform::Window::MouseMode previous = appliedMouseMode;
    if (!applySdlMouseMode(value)) {
        if (!applySdlMouseMode(previous)) {
            core::Log::error("The mouse could not go back to the mode \"{}\", since the window system refused it.", platform::Window::mouseModeName(previous));
        }

        answer({.state = SystemAnswer::State::Unsupported, .message = std::format("The mouse could not take the mode \"{}\", since the window system refused it.", platform::Window::mouseModeName(value))});
        return;
    }

    if (value != platform::Window::MouseMode::Locked) {
        answer({.state = SystemAnswer::State::Granted});
        return;
    }

    const std::uint64_t change = mouseModeChange;

    // clang-format off
    awaitMouseLock([this, previous, change, answer = std::move(answer)](SystemAnswer result) {
        if (result.state != SystemAnswer::State::Granted && change == mouseModeChange && !applySdlMouseMode(previous)) {
            core::Log::error("The mouse could not go back to the mode \"{}\", since the window system refused it.", platform::Window::mouseModeName(previous));
        }

        answer(std::move(result));
    });
    // clang-format on
}

// Browsers keep no pointer inside a page, iPads and Macs keep none inside the window of an iPad app, and iPhones, TVs and headsets show no pointer that an app controls.
std::optional<std::string> WindowService::refuseMouseMode([[maybe_unused]] platform::Window::MouseMode value) {
#if defined(__EMSCRIPTEN__)
    return WebPage::refuseMouseMode(value);
#elif defined(__APPLE__) && TARGET_OS_IOS
    if (value != platform::Window::MouseMode::Normal && !ApplePointer::isControllable()) {
        return std::format("An iPhone has no pointer that an app controls, so the mouse cannot take the mode \"{}\".", platform::Window::mouseModeName(value));
    }

    if (value == platform::Window::MouseMode::Confined || value == platform::Window::MouseMode::ConfinedHidden) {
        return std::format("An iPad or a Mac keeps no pointer inside the window of an iPad app, so the mouse cannot take the mode \"{}\".", platform::Window::mouseModeName(value));
    }

    return std::nullopt;
#elif defined(__APPLE__) && !TARGET_OS_OSX
    if (value != platform::Window::MouseMode::Normal) {
        return std::format("An Apple TV and an Apple Vision Pro have no pointer that an app controls, so the mouse cannot take the mode \"{}\".", platform::Window::mouseModeName(value));
    }

    return std::nullopt;
#else
    return std::nullopt;
#endif
}

// SDL holds the pointer of a locked or confined window only while the window has the focus, and holds it again once the window gets the focus back.
bool WindowService::applySdlMouseMode(platform::Window::MouseMode value) {
    SDL_Window* window = Runtime::find()->getWindow().get();
    const bool locked = value == platform::Window::MouseMode::Locked;
    const bool confined = value == platform::Window::MouseMode::Confined || value == platform::Window::MouseMode::ConfinedHidden;
    const bool visible = value == platform::Window::MouseMode::Normal || value == platform::Window::MouseMode::Confined;
    if (!SDL_SetWindowRelativeMouseMode(window, locked) || !SDL_SetWindowMouseGrab(window, confined) || !(visible ? SDL_ShowCursor() : SDL_HideCursor())) {
        return false;
    }
#if defined(__APPLE__) && TARGET_OS_IOS
    ApplePointer::refreshStyle();
#endif
    appliedMouseMode = value;
    ++mouseModeChange;
    return true;
}

// A desktop locks the pointer at once, while a browser locks it during an input of the person and UIKit where it lets the scene of the app keep it, which they answer.
void WindowService::awaitMouseLock(Answer answer) {
#if defined(__EMSCRIPTEN__)
    WebPage::awaitPointerLock(true, std::move(answer));
#elif defined(__APPLE__) && TARGET_OS_IOS
    ApplePointer::awaitLock(std::move(answer));
#else
    answer({.state = SystemAnswer::State::Granted});
#endif
}

// The window composes premultiplied alpha with the desktop when it opened transparent, and while it is opaque the frames keep alpha 1.
bool WindowService::canBeTransparent() noexcept {
    return Runtime::find()->isTransparent();
}

bool WindowService::isTakingFrames() noexcept {
    return Runtime::find()->isTakingFrames();
}

void WindowService::requestClose() noexcept {
    Runtime::find()->requestQuit();
}

void WindowService::close() noexcept {
    Runtime::find()->close();
}

// The apps of iPhones, iPads, TVs and pages never end themselves.
bool WindowService::canQuit() noexcept {
#if defined(__EMSCRIPTEN__) || (defined(__APPLE__) && !TARGET_OS_OSX)
    return false;
#else
    return true;
#endif
}

// A Mac, Windows and Linux open their window at once, without a launch screen, while the other Apple platforms keep theirs over the window and a page shows its own splash.
void WindowService::endSplashScreen([[maybe_unused]] float fadeOutSeconds) noexcept {
    Runtime::find()->showWhenComplete();
#if defined(__APPLE__) && !TARGET_OS_OSX
    AppleSplash::end(fadeOutSeconds);
#elif defined(__EMSCRIPTEN__)
    WebPage::endSplashScreen(fadeOutSeconds);
#endif
}

bool WindowService::pumpHaltedEvents() noexcept {
    return Runtime::find()->pumpHaltedEvents();
}

void WindowService::setFocusable(bool value) noexcept {
    SDL_SetWindowFocusable(Runtime::find()->getWindow().get(), value);
}

void WindowService::suspendScreenSaver(HaylenCallback answer) noexcept {
    applyScreenSaver(true, ContractAnswers::hold(answer));
}

void WindowService::resumeScreenSaver(HaylenCallback answer) noexcept {
    applyScreenSaver(false, ContractAnswers::hold(answer));
}

// SDL keeps the screen on through the idle timer of UIKit, the power assertions of macOS, the execution state of Windows and the inhibitors of Linux desktops, and the page asks the browser for a wake lock.
void WindowService::applyScreenSaver(bool suspended, Answer answer) {
#if defined(__EMSCRIPTEN__)
    WebPage::setScreenKeptOn(suspended, std::move(answer));
#else
    if (!(suspended ? SDL_DisableScreenSaver() : SDL_EnableScreenSaver())) {
        answer({.state = SystemAnswer::State::Unsupported, .message = std::format("The screen saver could not be {}, since the system refused it.", suspended ? "kept away" : "let back")});
        return;
    }

    answer({.state = SystemAnswer::State::Granted});
#endif
}

void WindowService::setFrameRate(std::int32_t framesPerSecond) noexcept {
    Runtime::find()->setFrameRate(framesPerSecond);
}

void WindowService::setMaxPixelDensity(float cap) noexcept {
    Window& window = Runtime::find()->getWindow();
    window.setMaxPixelDensity(cap);
    window.refresh();
}

} // namespace haylen::platform::sdl
