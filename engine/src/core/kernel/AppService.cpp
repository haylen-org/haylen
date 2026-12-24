#include "core/kernel/AppService.hpp"

#include <cmath>
#include <format>
#include <limits>
#include <string>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/platform/Window.hpp"

namespace haylen::core {

void AppService::quit(std::uint32_t status) {
    if (status > std::numeric_limits<std::uint8_t>::max()) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The exit status {} of the app is out of range. Give a status from 0 to 255.", status));
    }

    engine.quit(static_cast<std::uint8_t>(status));
}

bool AppService::canQuit() noexcept {
    return engine.getWindow().canQuit();
}

void AppService::restart() noexcept {
    engine.requestRestart();
}

void AppService::setPaused(bool paused) {
    engine.setPaused(paused);
}

bool AppService::isPaused() noexcept {
    return engine.isPaused();
}

void AppService::setTimeScale(double scale) {
    if (!std::isfinite(scale)) {
        throw ContractError(HAYLEN_RESULT_INVALID, "The time scale of the app must be a finite number.");
    }

    engine.getClock().setTimeScale(scale);
}

double AppService::getTimeScale() noexcept {
    return engine.getClock().getTimeScale();
}

void AppService::listArguments(HaylenSink arguments) {
    for (const std::string& argument : engine.getLaunchArguments()) {
        const HaylenCoreAppArgument item = AppClient::Argument::toC({.text = argument});
        arguments.write(arguments.user, &item);
    }
}

} // namespace haylen::core
