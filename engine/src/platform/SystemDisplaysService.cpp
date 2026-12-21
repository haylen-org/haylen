#include "platform/SystemDisplaysService.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "platform/ContractAnswers.hpp"

namespace haylen::platform {

SystemDisplaysService::SystemDisplaysService(List list, WindowDisplay windowDisplay, WindowFrame windowFrame) : SystemDisplaysService(std::move(list), std::move(windowDisplay), &SystemDisplaysService::leavesDisplaysOut, &SystemDisplaysService::grantEveryScreen, std::move(windowFrame)) {}

SystemDisplaysService::SystemDisplaysService(List list, WindowDisplay windowDisplay, Unlisted unlisted, Request request, WindowFrame windowFrame) : listDisplays(std::move(list)), readWindowDisplay(std::move(windowDisplay)), readUnlisted(std::move(unlisted)), requestEvery(std::move(request)), readWindowFrame(std::move(windowFrame)) {}

// The modes of every display lie in one buffer, which holds them all before the displays point into it.
SystemDisplaysClient::List SystemDisplaysService::getDisplays() {
    displays = listDisplays();
    modes.clear();
    for (const Display& display : displays) {
        for (const Display::Mode& mode : display.modes) {
            modes.push_back(SystemDisplaysClient::Mode::toC({.width = static_cast<std::uint32_t>(mode.width), .height = static_cast<std::uint32_t>(mode.height), .refreshRate = mode.refreshRate, .scale = mode.scale}));
        }
    }

    described.clear();
    std::size_t first = 0;
    for (const Display& display : displays) {
        const std::span<const HaylenPlatformSystemDisplaysMode> displayModes(modes.data() + first, display.modes.size());
        described.push_back(SystemDisplaysClient::Display::toC({.id = display.id, .name = display.name, .bounds = display.bounds, .workArea = display.workArea, .scale = display.scale, .refreshRate = display.refreshRate, .headroom = display.headroom, .primary = display.primary, .modes = displayModes}));
        first += display.modes.size();
    }

    return {.displays = described};
}

std::string_view SystemDisplaysService::getWindowDisplayId() {
    windowDisplayId = readWindowDisplay();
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
