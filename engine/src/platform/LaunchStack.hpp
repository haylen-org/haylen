#pragma once

#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/ReturnHoldGestures.hpp"
#include "haylen/platform/ReturnOverlayStyle.hpp"
#include "platform/AppShaders.hpp"

namespace haylen::io {
class Package;
}

namespace haylen::platform {

// The apps of the process that launched the app that plays, the latest last, and what the app that plays starts with: its launch arguments, its native access, its development session, the colors and the gestures of the hold that leaves it and where it takes the shader packages of 3D from. A launch keeps all of it for the return of the app that launched, which gets it back as the launched app ends.
class LaunchStack final {
  public:
    // What the app that launched gets back once the app it launched ends: the package it starts again from, and the development session of the launched app, which lasts until the engine of that app closed, since the plugins of that engine hold it.
    struct Return {
        std::shared_ptr<io::Package> package;
        std::unique_ptr<DevelopmentSession> endedSession;
    };

    // Whether another app of the process launched the app that plays.
    [[nodiscard]] bool isLaunched() const noexcept {
        return !launchers.empty();
    }

    // The package of the first app of the process, which only an app that another one launched asks for.
    [[nodiscard]] const std::shared_ptr<io::Package>& getFirstPackage() const noexcept {
        return launchers.front().package;
    }

    // The arguments that the launch of the process gave the first app, which an app that another app launched never has.
    [[nodiscard]] std::span<const std::string> getArguments() const noexcept {
        return current.arguments;
    }
    void setArguments(std::vector<std::string> value) noexcept {
        current.arguments = std::move(value);
    }

    [[nodiscard]] bool hasNativeAccess() const noexcept {
        return current.nativeAccess;
    }

    // Sets whether the first app reaches native code, which an embedded app does only when the app around it allows it.
    void setNativeAccess(bool value) noexcept {
        current.nativeAccess = value;
    }

    // Where the app that plays takes its shader packages of 3D from.
    [[nodiscard]] const AppShaders& getShaders() const noexcept {
        return current.shaders;
    }

    // Starts the lookup of the first app anew, which an embedded app does with what the app around it offers.
    void setShaders(AppShaders value) noexcept {
        current.shaders = std::move(value);
    }

    // Returns the package that the app plays from, with the shader packages of 3D that `AppShaders::mount` finds for it and the graphics API that it draws through.
    [[nodiscard]] std::shared_ptr<io::Package> mountShaders(std::shared_ptr<io::Package> package, gpu::Api api) {
        return current.shaders.mount(std::move(package), api);
    }

    [[nodiscard]] const ReturnOverlayStyle& getReturnOverlay() const noexcept {
        return current.returnOverlay;
    }

    [[nodiscard]] const ReturnHoldGestures& getReturnHold() const noexcept {
        return current.returnHold;
    }

    [[nodiscard]] DevelopmentSession* getDevelopmentSession() const noexcept {
        return current.development.get();
    }

    // Gives the app that plays a development session, which outlives every restart of that app.
    void setDevelopmentSession(std::unique_ptr<DevelopmentSession> value) noexcept {
        current.development = std::move(value);
    }

    // Keeps what the app that plays from the package started with for its return, and makes the launched app the one that plays: without launch arguments or a development session, with native access only when both apps have it, with the colors and the gestures of the hold that the launch names, and with the shader packages of 3D that `Engine::getOfferedShaders` of the app that launches offers to it.
    void push(std::shared_ptr<io::Package> package, const core::Engine::Launch& request, std::shared_ptr<const core::Engine::ShaderHost> offeredShaders);

    // Ends the launched app that plays and makes the app that launched it the one that plays again, with what it started with. Throws `std::logic_error` when no app launched the app that plays.
    [[nodiscard]] Return pop();

  private:
    struct Start {
        std::vector<std::string> arguments;
        bool nativeAccess = true;
        std::unique_ptr<DevelopmentSession> development;
        ReturnOverlayStyle returnOverlay{};
        ReturnHoldGestures returnHold{};
        AppShaders shaders{};
    };

    struct Launcher {
        std::shared_ptr<io::Package> package;
        Start start;
    };

    Start current;
    std::vector<Launcher> launchers;
};

} // namespace haylen::platform
