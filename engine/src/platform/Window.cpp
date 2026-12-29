#include "haylen/platform/Window.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::platform {

// Requests that outlive the window end with it, so no owner reaches a window that is gone.
Window::~Window() {
    for (const std::shared_ptr<Request>& request : requests) {
        request->ended = true;
        request->ending.disconnect();
    }
}

void Window::requireFrameRate(std::optional<int> value) {
    if (value && (*value < 1 || *value > kMaxFrameRate)) {
        throw std::invalid_argument(std::format("The frame rate {} is out of range. It is from 1 to {} frames per second. Leave it out for a frame at every refresh of the display.", *value, kMaxFrameRate));
    }
}

void Window::requireMaxPixelDensity(std::optional<float> value) {
    if (value && (!std::isfinite(*value) || *value <= 0.0F)) {
        throw std::invalid_argument(std::format("The pixel density cap {} is out of range. It is a positive number of framebuffer pixels in each point. Leave it out for every pixel of the display.", *value));
    }
}

// An empty callback stands for a caller that does not want the answer, so the window answers nobody.
std::function<void(SystemAnswer answer)> Window::answerTo(std::function<void(SystemAnswer answer)> callback) {
    if (callback) {
        return callback;
    }

    return [](const SystemAnswer&) {};
}

void Window::setFullscreen(bool value, std::function<void(SystemAnswer answer)> callback, core::Lifetime owner) {
    app.fullscreen = value;
    appFullscreenTarget.reset();
    if (findNewest(Resource::Fullscreen) != nullptr) {
        answerTo(owner.guard(std::move(callback)))(heldBy(Resource::Fullscreen));
        return;
    }

    applyFullscreen(value, answerTo(owner.guard(std::move(callback))));
}

void Window::enterFullscreen(const Fullscreen& value, std::function<void(SystemAnswer answer)> callback, core::Lifetime owner) {
    requireFullscreenTarget(value);
    app.fullscreen = true;
    appFullscreenTarget = value;
    if (findNewest(Resource::Fullscreen) != nullptr) {
        answerTo(owner.guard(std::move(callback)))(heldBy(Resource::Fullscreen));
        return;
    }

    applyFullscreenTarget(value, answerTo(owner.guard(std::move(callback))));
}

core::Connection Window::addFullscreen(bool value, const core::Lifetime& owner, std::function<void(SystemAnswer answer)> callback) {
    return add(Resource::Fullscreen, {.fullscreen = value}, owner, std::move(callback));
}

void Window::requireMouseModeOptions(MouseMode value, MouseModeOptions options) {
    if (options.raw && value != MouseMode::Locked) {
        throw std::invalid_argument(std::format("Only the mode \"locked\" reports the raw movement of the mouse, so the option \"raw\" does not go with the mode \"{}\".", mouseModeName(value)));
    }
}

std::string_view Window::mouseModeName(MouseMode value) noexcept {
    return core::EnumNames<MouseMode>::name(value);
}

Window::MouseMode Window::getMouseMode() const noexcept {
    return mouseMode;
}

bool Window::isMouseRaw() const noexcept {
    return mouseRaw;
}

void Window::setMouseMode(MouseMode value, MouseModeOptions options, std::function<void(SystemAnswer answer)> callback, core::Lifetime owner) {
    requireMouseModeOptions(value, options);
    app.mouseMode = value;
    app.mouseOptions = options;
    if (findNewest(Resource::MouseMode) != nullptr) {
        answerTo(owner.guard(std::move(callback)))(heldBy(Resource::MouseMode));
        return;
    }

    applyMouse(value, options, answerTo(owner.guard(std::move(callback))));
}

core::Connection Window::addMouseMode(MouseMode value, MouseModeOptions options, const core::Lifetime& owner, std::function<void(SystemAnswer answer)> callback) {
    requireMouseModeOptions(value, options);
    return add(Resource::MouseMode, {.mouseMode = value, .mouseOptions = options}, owner, std::move(callback));
}

// The window takes the mode of a request once the platform grants it, unless the platform granted a newer request first, which keeps its mode.
void Window::applyMouse(MouseMode value, MouseModeOptions options, std::function<void(SystemAnswer answer)> callback) {
    const std::uint64_t request = ++mouseModeRequest;

    // clang-format off
    applyMouseMode(value, options, [this, value, options, request, answer = std::move(callback)](SystemAnswer result) {
        if (result.state == SystemAnswer::State::Granted && request > mouseModeGranted) {
            mouseMode = value;
            mouseRaw = options.raw;
            mouseModeGranted = request;
        }

        answer(std::move(result));
    });
    // clang-format on
}

Window::Cursor Window::getCursor() const noexcept {
    const Request* newest = findNewest(Resource::Cursor);
    return newest != nullptr ? newest->wanted.cursor : app.cursor;
}

void Window::setCursor(Cursor value) {
    app.cursor = value;
    if (findNewest(Resource::Cursor) == nullptr) {
        applyCursor(value);
    }
}

core::Connection Window::addCursor(Cursor value, const core::Lifetime& owner) {
    return add(Resource::Cursor, {.cursor = value}, owner, {});
}

void Window::lockOrientation(Orientation value, std::function<void(SystemAnswer answer)> callback, core::Lifetime owner) {
    app.orientation = value;
    if (findNewest(Resource::OrientationLock) != nullptr) {
        answerTo(owner.guard(std::move(callback)))(heldBy(Resource::OrientationLock));
        return;
    }

    applyOrientationLock(value, answerTo(owner.guard(std::move(callback))));
}

core::Connection Window::addOrientationLock(Orientation value, const core::Lifetime& owner, std::function<void(SystemAnswer answer)> callback) {
    return add(Resource::OrientationLock, {.orientation = value}, owner, std::move(callback));
}

Window::StatusBar Window::getStatusBar() const noexcept {
    const Request* newest = findNewest(Resource::StatusBar);
    return newest != nullptr ? newest->wanted.statusBar : app.statusBar;
}

void Window::setStatusBar(StatusBar value) {
    app.statusBar = value;
    if (findNewest(Resource::StatusBar) == nullptr) {
        applyStatusBar(value);
    }
}

core::Connection Window::addStatusBar(StatusBar value, const core::Lifetime& owner) {
    return add(Resource::StatusBar, {.statusBar = value}, owner, {});
}

bool Window::isNavigationBarVisible() const noexcept {
    const Request* newest = findNewest(Resource::NavigationBar);
    return newest != nullptr ? newest->wanted.navigationBar : app.navigationBar;
}

void Window::setNavigationBarVisible(bool value) {
    app.navigationBar = value;
    if (findNewest(Resource::NavigationBar) == nullptr) {
        applyNavigationBar(value);
    }
}

core::Connection Window::addNavigationBar(bool visible, const core::Lifetime& owner) {
    return add(Resource::NavigationBar, {.navigationBar = visible}, owner, {});
}

// The screen of an app that leaves it to the system stays on while a request keeps it on, which the answer says.
void Window::setKeepScreenOn(bool value, std::function<void(SystemAnswer answer)> callback, core::Lifetime owner) {
    app.keepScreenOn = value;
    if (!value && findNewest(Resource::KeepScreenOn) != nullptr) {
        answerTo(owner.guard(std::move(callback)))(heldBy(Resource::KeepScreenOn));
        return;
    }

    applyKeepScreenOn(value, answerTo(owner.guard(std::move(callback))));
}

core::Connection Window::addKeepScreenOn(const core::Lifetime& owner, std::function<void(SystemAnswer answer)> callback) {
    return add(Resource::KeepScreenOn, {.keepScreenOn = true}, owner, std::move(callback));
}

// Without a rate the window plays every refresh, which is the fastest of all.
std::optional<int> Window::getFrameRate() const noexcept {
    std::optional<int> fastest = app.frameRate;
    for (const std::shared_ptr<Request>& request : requests) {
        if (request->resource != Resource::FrameRate || !fastest) {
            continue;
        }

        fastest = request->wanted.frameRate ? std::optional(std::max(*fastest, *request->wanted.frameRate)) : std::nullopt;
    }

    return pickFrameRate(fastest);
}

std::optional<int> Window::pickFrameRate(std::optional<int> asked) const noexcept {
    return asked;
}

void Window::setFrameRate(std::optional<int> value) {
    requireFrameRate(value);
    app.frameRate = value;
    applyFrameRate(getFrameRate());
}

core::Connection Window::addFrameRate(std::optional<int> value, const core::Lifetime& owner) {
    requireFrameRate(value);
    return add(Resource::FrameRate, {.frameRate = value}, owner, {});
}

SystemAnswer Window::heldBy(Resource resource) {
    switch (resource) {
    case Resource::Fullscreen:
        return {.state = SystemAnswer::State::Denied, .message = "A request of a plugin decides the fullscreen of the window, so the window takes the value of the app once that request ends."};
    case Resource::MouseMode:
        return {.state = SystemAnswer::State::Denied, .message = "A request of a plugin decides the mode of the mouse, so the window takes the mode of the app once that request ends."};
    case Resource::OrientationLock:
        return {.state = SystemAnswer::State::Denied, .message = "A request of a plugin decides the orientation lock, so the window takes the lock of the app once that request ends."};
    case Resource::KeepScreenOn:
        return {.state = SystemAnswer::State::Denied, .message = "A request of a plugin keeps the screen on, so the screen follows the settings of the system once that request ends."};
    case Resource::Cursor:
    case Resource::StatusBar:
    case Resource::NavigationBar:
    case Resource::FrameRate:
        break;
    }

    return {.state = SystemAnswer::State::Denied, .message = "A request of a plugin decides this resource of the window."};
}

const Window::Request* Window::findNewest(Resource resource) const noexcept {
    for (auto request = requests.rbegin(); request != requests.rend(); ++request) {
        if ((*request)->resource == resource) {
            return request->get();
        }
    }

    return nullptr;
}

// A request whose owner already ended applies nothing, and its answer says so.
core::Connection Window::add(Resource resource, const Wanted& value, const core::Lifetime& owner, std::function<void(SystemAnswer answer)> callback) {
    std::function<void(SystemAnswer answer)> answer = answerTo(std::move(callback));
    if (owner.isEnded()) {
        answer({.state = SystemAnswer::State::Denied, .message = "The owner of the request of the window already ended."});
        return {};
    }

    auto request = std::make_shared<Request>(*this, resource, value);
    requests.push_back(request);
    // clang-format off
    request->ending = owner.onEnd([this, held = std::weak_ptr<Request>(request)] {
        if (const std::shared_ptr<Request> ending = held.lock()) {
            end(*ending);
        }
    });
    // clang-format on

    // clang-format off
    apply(resource, [held = std::weak_ptr<Request>(request), answer = std::move(answer)](SystemAnswer result) {
        if (const std::shared_ptr<Request> asked = held.lock()) {
            asked->granted = result.state == SystemAnswer::State::Granted;
        }

        answer(std::move(result));
    });
    // clang-format on

    return core::Connection(request);
}

void Window::Request::disconnect() {
    window.end(*this);
}

// What the window applies once a request ended reaches no caller, so an answer that does not grant it goes to the log, unless the window never took the value of the request either.
void Window::end(Request& request) noexcept {
    if (request.ended) {
        return;
    }

    request.ended = true;
    request.ending.disconnect();
    const Resource resource = request.resource;
    std::erase_if(requests, [&request](const std::shared_ptr<Request>& held) { return held.get() == &request; });

    // clang-format off
    std::function<void(SystemAnswer answer)> report = [granted = request.granted](SystemAnswer answer) {
        if (granted && answer.state != SystemAnswer::State::Granted) {
            core::Log::warning("The window kept a value that a request of a plugin asked for after the request ended. {}", answer.message);
        }
    };
    // clang-format on

    try {
        apply(resource, std::move(report));
    } catch (const std::exception& error) {
        core::Log::error("The window could not apply the values of the app after a request of a plugin ended: {}", core::ExceptionText::describe(error));
    }
}

void Window::apply(Resource resource, std::function<void(SystemAnswer answer)> callback) {
    const Request* newest = findNewest(resource);
    switch (resource) {
    case Resource::Fullscreen:
        if (newest == nullptr && app.fullscreen && appFullscreenTarget) {
            applyFullscreenTarget(*appFullscreenTarget, std::move(callback));
            return;
        }

        applyFullscreen(newest != nullptr ? newest->wanted.fullscreen : app.fullscreen, std::move(callback));
        return;
    case Resource::MouseMode:
        applyMouse(newest != nullptr ? newest->wanted.mouseMode : app.mouseMode, newest != nullptr ? newest->wanted.mouseOptions : app.mouseOptions, std::move(callback));
        return;
    case Resource::Cursor:
        applyCursor(getCursor());
        break;
    case Resource::OrientationLock:
        applyOrientationLock(newest != nullptr ? newest->wanted.orientation : app.orientation, std::move(callback));
        return;
    case Resource::StatusBar:
        applyStatusBar(getStatusBar());
        break;
    case Resource::NavigationBar:
        applyNavigationBar(isNavigationBarVisible());
        break;
    case Resource::KeepScreenOn:
        applyKeepScreenOn(app.keepScreenOn || newest != nullptr, std::move(callback));
        return;
    case Resource::FrameRate:
        applyFrameRate(getFrameRate());
        break;
    }

    callback({.state = SystemAnswer::State::Granted});
}

} // namespace haylen::platform
