#include "platform/WindowRequestsService.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/platform/Window.hpp"
#include "platform/ContractAnswers.hpp"
#include "platform/ContractScreen.hpp"
#include "platform/ContractWindow.hpp"

namespace haylen::platform {

void WindowRequestsService::start(Window& target, core::LifetimesService& owners) noexcept {
    window = &target;
    lifetimes = &owners;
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

HaylenHandle WindowRequestsService::addFullscreen(const WindowRequestsClient::FullscreenRequest& request, HaylenCallback answer) {
    Window& target = requireWindow();
    const HaylenHandle handle = open(request.owner);
    attach(handle, target.addFullscreen(request.fullscreen, core::Lifetime(), ContractAnswers::hold(answer)));
    return handle;
}

HaylenHandle WindowRequestsService::addMouseMode(const WindowRequestsClient::MouseModeRequest& request, HaylenCallback answer) {
    Window& target = requireWindow();
    const Window::MouseMode mode = ContractWindow::read(request.mode);
    const Window::MouseModeOptions options{.raw = request.raw};
    try {
        Window::requireMouseModeOptions(mode, options);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    const HaylenHandle handle = open(request.owner);
    attach(handle, target.addMouseMode(mode, options, core::Lifetime(), ContractAnswers::hold(answer)));
    return handle;
}

HaylenHandle WindowRequestsService::addCursor(const WindowRequestsClient::CursorRequest& request) {
    Window& target = requireWindow();
    const HaylenHandle handle = open(request.owner);
    attach(handle, target.addCursor(ContractWindow::read(request.cursor), core::Lifetime()));
    return handle;
}

HaylenHandle WindowRequestsService::addOrientationLock(const WindowRequestsClient::OrientationLockRequest& request, HaylenCallback answer) {
    Window& target = requireWindow();
    const HaylenHandle handle = open(request.owner);
    attach(handle, target.addOrientationLock(ContractScreen::read(request.orientation), core::Lifetime(), ContractAnswers::hold(answer)));
    return handle;
}

HaylenHandle WindowRequestsService::addStatusBar(const WindowRequestsClient::StatusBarRequest& request) {
    Window& target = requireWindow();
    const HaylenHandle handle = open(request.owner);
    attach(handle, target.addStatusBar(ContractScreen::read(request.statusBar), core::Lifetime()));
    return handle;
}

HaylenHandle WindowRequestsService::addKeepScreenOn(const WindowRequestsClient::KeepScreenOnRequest& request, HaylenCallback answer) {
    Window& target = requireWindow();
    const HaylenHandle handle = open(request.owner);
    attach(handle, target.addKeepScreenOn(core::Lifetime(), ContractAnswers::hold(answer)));
    return handle;
}

HaylenHandle WindowRequestsService::addFrameRate(const WindowRequestsClient::FrameRateRequest& request) {
    Window& target = requireWindow();
    try {
        Window::requireFrameRate(request.framesPerSecond);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    const HaylenHandle handle = open(request.owner);
    attach(handle, target.addFrameRate(request.framesPerSecond, core::Lifetime()));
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
    const HaylenHandle handle = next;
    core::Connection ending;
    if (owner != 0) {
        ending = lifetimes->onEnd(owner, [this, handle] { end(handle); });
    }

    ++next;
    entries.push_back({.handle = handle, .request = {}, .owner = std::move(ending)});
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
