#include "core/kernel/AppService.hpp"

#include <cmath>
#include <filesystem>
#include <format>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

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

// The engine refuses what `haylen.launch` refuses and keeps the native access that both apps have.
void AppService::launch(const AppClient::Launch& launch) {
    const std::filesystem::path path(launch.path);
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        throw ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No app package is at \"{}\". Launch a folder or a zip file that holds \"haylen.json\".", launch.path));
    }

    Engine::Launch request{.package = path, .developmentServer = std::string(launch.developmentServer), .nativeAccess = !launch.withholdNativeAccess};
    if (!launch.address.empty()) {
        request.address = std::string(launch.address);
    }

    if (launch.returnOverlay.restyled) {
        const AppClient::ReturnOverlay& overlay = launch.returnOverlay;
        request.returnOverlay = {.panel = overlay.panel, .border = overlay.border, .text = overlay.text, .track = overlay.track, .progress = overlay.progress};
    }

    if (launch.returnHold.chosen) {
        const AppClient::ReturnHold& hold = launch.returnHold;
        request.returnHold = {.escape = hold.escape, .playPause = hold.playPause, .gamepad = hold.gamepad, .fingers = hold.fingers, .back = hold.back};
    }

    try {
        engine.requestLaunch(std::move(request));
    } catch (const std::invalid_argument& failure) {
        throw ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

bool AppService::isLaunched() noexcept {
    return engine.isLaunched();
}

bool AppService::hasNativeAccess() noexcept {
    return engine.hasNativeAccess();
}

void AppService::listArguments(HaylenSink arguments) {
    for (const std::string& argument : engine.getLaunchArguments()) {
        const HaylenCoreAppArgument item = AppClient::Argument::toC({.text = argument});
        arguments.write(arguments.user, &item);
    }
}

} // namespace haylen::core
