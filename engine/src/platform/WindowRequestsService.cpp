#include "platform/WindowRequestsService.hpp"

#include <algorithm>
#include <format>
#include <functional>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/platform/ContractAnswers.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"
#include "platform/ContractScreen.hpp"
#include "platform/ContractWindow.hpp"

namespace haylen::platform {

void WindowRequestsService::start(Window& target, const core::Owners& value) noexcept {
    window = &target;
    owners = value;
}

void WindowRequestsService::stop() noexcept {
    std::vector<Entry> ending = std::move(entries);
    entries.clear();
    window = nullptr;
    for (Entry& entry : ending) {
        entry.owner.disconnect();
        entry.request.disconnect();
    }
}

// Every request with an answer holds it before anything can refuse the request, so a refused one releases it too.
HaylenHandle WindowRequestsService::addFullscreen(const WindowRequestsClient::FullscreenRequest& request, HaylenCallback answer) {
    std::function<void(SystemAnswer value)> held = ContractAnswers::hold(answer);
    Window& target = requireWindow();
    const HaylenHandle handle = open(request.owner);
    attach(handle, target.addFullscreen(request.fullscreen, core::Lifetime(), std::move(held)));
    return handle;
}

HaylenHandle WindowRequestsService::addMouseMode(const WindowRequestsClient::MouseModeRequest& request, HaylenCallback answer) {
    std::function<void(SystemAnswer value)> held = ContractAnswers::hold(answer);
    Window& target = requireWindow();
    const Window::MouseMode mode = ContractWindow::read(request.mode);
    const Window::MouseModeOptions options{.raw = request.raw};
    try {
        Window::requireMouseModeOptions(mode, options);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    const HaylenHandle handle = open(request.owner);
    attach(handle, target.addMouseMode(mode, options, core::Lifetime(), std::move(held)));
    return handle;
}

HaylenHandle WindowRequestsService::addCursor(const WindowRequestsClient::CursorRequest& request) {
    Window& target = requireWindow();
    const HaylenHandle handle = open(request.owner);
    attach(handle, target.addCursor(ContractWindow::read(request.cursor), core::Lifetime()));
    return handle;
}

HaylenHandle WindowRequestsService::addOrientationLock(const WindowRequestsClient::OrientationLockRequest& request, HaylenCallback answer) {
    std::function<void(SystemAnswer value)> held = ContractAnswers::hold(answer);
    Window& target = requireWindow();
    const HaylenHandle handle = open(request.owner);
    attach(handle, target.addOrientationLock(ContractScreen::read(request.orientation), core::Lifetime(), std::move(held)));
    return handle;
}

HaylenHandle WindowRequestsService::addStatusBar(const WindowRequestsClient::StatusBarRequest& request) {
    Window& target = requireWindow();
    const HaylenHandle handle = open(request.owner);
    attach(handle, target.addStatusBar(ContractScreen::read(request.statusBar), core::Lifetime()));
    return handle;
}

HaylenHandle WindowRequestsService::addNavigationBar(const WindowRequestsClient::NavigationBarRequest& request) {
    Window& target = requireWindow();
    const HaylenHandle handle = open(request.owner);
    attach(handle, target.addNavigationBar(request.visible, core::Lifetime()));
    return handle;
}

HaylenHandle WindowRequestsService::addKeepScreenOn(const WindowRequestsClient::KeepScreenOnRequest& request, HaylenCallback answer) {
    std::function<void(SystemAnswer value)> held = ContractAnswers::hold(answer);
    Window& target = requireWindow();
    const HaylenHandle handle = open(request.owner);
    attach(handle, target.addKeepScreenOn(core::Lifetime(), std::move(held)));
    return handle;
}

HaylenHandle WindowRequestsService::addFrameRate(const WindowRequestsClient::FrameRateRequest& request) {
    Window& target = requireWindow();
    const std::optional<int> rate = request.framesPerSecond != 0 ? std::optional<int>(request.framesPerSecond) : std::nullopt;
    try {
        Window::requireFrameRate(rate);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    const HaylenHandle handle = open(request.owner);
    attach(handle, target.addFrameRate(rate, core::Lifetime()));
    return handle;
}

void WindowRequestsService::remove(HaylenHandle request) {
    const auto found = std::ranges::find(entries, request, &Entry::handle);
    if (found == entries.end()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The request {} of the window was removed, ended with its owner or never added.", request));
    }

    found->owner.disconnect();
    end(request);
}

Window& WindowRequestsService::requireWindow() const {
    if (window == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, "The app stopped, so its window takes no more requests.");
    }

    return *window;
}

// The lifetimes refuse an owner that ended before the window hears the request, so such a request changes nothing.
HaylenHandle WindowRequestsService::open(HaylenOwner owner) {
    const core::Lifetime lifetime = owners->toLifetime(owner);
    const HaylenHandle handle = next++;
    entries.push_back({.handle = handle, .request = {}, .owner = lifetime.onEnd([this, handle] { end(handle); })});
    return handle;
}

// The answer of the window may run during its call and remove the request or end its owner, which leaves the request of the window without an entry, so it ends at once.
void WindowRequestsService::attach(HaylenHandle handle, core::Connection request) noexcept {
    const auto found = std::ranges::find(entries, handle, &Entry::handle);
    if (found == entries.end()) {
        request.disconnect();
        return;
    }

    found->request = std::move(request);
}

void WindowRequestsService::end(HaylenHandle handle) noexcept {
    const auto found = std::ranges::find(entries, handle, &Entry::handle);
    if (found == entries.end()) {
        return;
    }

    core::Connection request = std::move(found->request);
    entries.erase(found);
    request.disconnect();
}

} // namespace haylen::platform
