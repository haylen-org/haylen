#include "platform/LaunchStack.hpp"

#include <stdexcept>
#include <utility>

namespace haylen::platform {

void LaunchStack::push(std::shared_ptr<io::Package> package, const core::Engine::Launch& request, std::shared_ptr<const core::Engine::ShaderHost> offeredShaders) {
    const bool nativeAccess = current.nativeAccess && request.nativeAccess;
    launchers.push_back({.package = std::move(package), .start = std::exchange(current, {})});
    current.nativeAccess = nativeAccess;
    current.returnOverlay = request.returnOverlay;
    current.returnHold = request.returnHold;
    current.shaders = AppShaders(std::move(offeredShaders));
}

LaunchStack::Return LaunchStack::pop() {
    if (launchers.empty()) {
        throw std::logic_error("No app launched the app that plays, so it has no app to return to.");
    }

    Launcher launcher = std::move(launchers.back());
    launchers.pop_back();
    std::unique_ptr<DevelopmentSession> ended = std::exchange(current, std::move(launcher.start)).development;
    return {.package = std::move(launcher.package), .endedSession = std::move(ended)};
}

} // namespace haylen::platform
