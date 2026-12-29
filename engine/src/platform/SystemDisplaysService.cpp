#include "platform/SystemDisplaysService.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/ContractAnswers.hpp"

namespace haylen::platform {

SystemDisplaysService::SystemDisplaysService(List list, WindowDisplay windowDisplay, WindowFrame windowFrame) : SystemDisplaysService(std::move(list), std::move(windowDisplay), &SystemDisplaysService::leavesDisplaysOut, &SystemDisplaysService::grantEveryScreen, std::move(windowFrame)) {}

SystemDisplaysService::SystemDisplaysService(List list, WindowDisplay windowDisplay, Unlisted unlisted, Request request, WindowFrame windowFrame) : listDisplays(std::move(list)), readWindowDisplay(std::move(windowDisplay)), readUnlisted(std::move(unlisted)), requestEvery(std::move(request)), readWindowFrame(std::move(windowFrame)) {}

// A system whose only monitor sleeps or was unplugged lists no display, so the app keeps the displays it knew until the system lists one again.
// The modes of every display lie in one buffer, which holds them all before the displays point into it.
SystemDisplaysClient::List SystemDisplaysService::getDisplays() {
    std::vector<Display> listed = listDisplays();
    if (!listed.empty()) {
        displays = std::move(listed);
    }

    if (displays.empty()) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The system lists no display, so the app has no screen to show on. Connect a display and start the app again.");
    }

    modes.clear();
    for (const Display& display : displays) {
        for (const Display::Mode& mode : display.modes) {
            modes.push_back(SystemDisplaysClient::Mode::toC({.width = static_cast<std::uint32_t>(mode.width), .height = static_cast<std::uint32_t>(mode.height), .refreshRate = mode.refreshRate, .pixelDensity = mode.pixelDensity}));
        }
    }

    described.clear();
    std::size_t first = 0;
    for (const Display& display : displays) {
        const std::span<const HaylenPlatformSystemDisplaysMode> displayModes(modes.data() + first, display.modes.size());
        described.push_back(SystemDisplaysClient::Display::toC({.id = display.id, .name = display.name, .bounds = display.bounds, .workArea = display.workArea, .pixelDensity = display.pixelDensity, .refreshRate = display.refreshRate, .headroom = display.headroom, .primary = display.primary, .modes = displayModes}));
        first += display.modes.size();
    }

    return {.displays = described};
}

// A window that no display shows, such as one whose monitor sleeps, stays on the display that showed it last.
std::string_view SystemDisplaysService::getWindowDisplayId() {
    std::string shown = readWindowDisplay();
    if (!shown.empty()) {
        windowDisplayId = std::move(shown);
    }

    return windowDisplayId;
}

bool SystemDisplaysService::hasUnlistedDisplays() noexcept {
    return readUnlisted();
}

// The answer releases the callback of the contract once it ran, on the thread that answered.
void SystemDisplaysService::requestEveryScreen(HaylenCallback answer) {
    auto held = std::make_shared<core::ContractCallback>(answer);
    requestEvery([held](SystemAnswer value) { ContractAnswers::send(*held, value); });
}

math::Rect2D SystemDisplaysService::getWindowFrame() {
    return readWindowFrame();
}

bool SystemDisplaysService::leavesDisplaysOut() noexcept {
    return false;
}

void SystemDisplaysService::grantEveryScreen(const std::function<void(SystemAnswer answer)>& callback) {
    callback({.state = SystemAnswer::State::Granted});
}

} // namespace haylen::platform
