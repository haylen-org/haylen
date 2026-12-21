#include "haylen/platform/Window.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

namespace haylen::platform {

void Window::requireFrameRate(int value) {
    if (value < 0 || value > kMaxFrameRate) {
        throw std::invalid_argument("The frame rate " + std::to_string(value) + " is out of range. It is 0 for every refresh of the display, or from 1 to " + std::to_string(kMaxFrameRate) + " frames per second.");
    }
}

void Window::requireMaxPixelDensity(float value) {
    if (!std::isfinite(value) || value < 0.0F) {
        throw std::invalid_argument(std::format("The pixel density cap {} is out of range. It is 0 for every pixel of the display, or a positive number of framebuffer pixels in each point.", value));
    }
}

// An empty callback stands for a caller that does not want the answer, so the window answers nobody.
std::function<void(SystemAnswer answer)> Window::answerTo(std::function<void(SystemAnswer answer)> callback) {
    if (callback) {
        return callback;
    }

    return [](const SystemAnswer&) {};
}

void Window::setFullscreen(bool value, std::function<void(SystemAnswer answer)> callback) {
    applyFullscreen(value, answerTo(std::move(callback)));
}

void Window::enterFullscreen(const Fullscreen& value, std::function<void(SystemAnswer answer)> callback) {
    applyFullscreenTarget(value, answerTo(std::move(callback)));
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

// The window takes the mode of a request once the platform grants it, unless the platform granted a newer request first, which keeps its mode.
void Window::setMouseMode(MouseMode value, MouseModeOptions options, std::function<void(SystemAnswer answer)> callback) {
    requireMouseModeOptions(value, options);

    const std::uint64_t request = ++mouseModeRequest;
    std::function<void(SystemAnswer answer)> answer = answerTo(std::move(callback));

    // clang-format off
    applyMouseMode(value, options, [this, value, options, request, answer = std::move(answer)](SystemAnswer result) {
        if (result.state == SystemAnswer::State::Granted && request > mouseModeGranted) {
            mouseMode = value;
            mouseRaw = options.raw;
            mouseModeGranted = request;
        }

        answer(std::move(result));
    });
    // clang-format on
}

void Window::setKeepScreenOn(bool value, std::function<void(SystemAnswer answer)> callback) {
    applyKeepScreenOn(value, answerTo(std::move(callback)));
}

void Window::lockOrientation(Orientation value, std::function<void(SystemAnswer answer)> callback) {
    applyOrientationLock(value, answerTo(std::move(callback)));
}

} // namespace haylen::platform
