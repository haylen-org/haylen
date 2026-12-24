#pragma once

#include <cstdint>
#include <memory>

#include "haylen/core/Engine.hpp"
#include "haylen/gpu/Api.hpp"

namespace haylen::core {
struct AppConfig;
}

namespace haylen::io {
class Package;
}

namespace haylen::platform {

// Where an app takes the shader packages of 3D from, the one lookup of the first app of the process, of an app that another one launched and of an embedded app: the folder `haylen-shaders` of its own package, then the one of the apps around it, and then the one that the SDK keeps for its players. The apps around it are those that launched or embed it, over any number of launches, and the first of them that carries the packages gives them, which is the app that was built for the device.
class AppShaders final {
  public:
    // The shaders of the first app of the process, which has no app around it.
    AppShaders() noexcept = default;

    // The shaders of an app inside the one that hands them with `offer`, null for one that has none to hand.
    explicit AppShaders(std::shared_ptr<const core::Engine::ShaderHost> offered) noexcept;

    // Returns the package that the app plays from: the package as it is when it holds the folder itself, when it is a protected release, which plays as it ships, or when nothing around it brings one, and otherwise the package with the folder of the apps around it or of the SDK, keeping the folder and the location of the package. The SDK of the web keeps packages of its own for the graphics API that the app draws through.
    [[nodiscard]] std::shared_ptr<io::Package> mount(std::shared_ptr<io::Package> package, gpu::Api api);

    // The app around this one whose packages `mount` gave it, or null while it draws with its own or with those of the SDK.
    [[nodiscard]] const core::Engine::ShaderHost* getHost() const noexcept;

    // The app whose packages an app that this one launches or embeds takes, with nothing else of its package: the one around this app, or else this app itself, which plays from the package with the config, when it carries them. Null when neither does.
    [[nodiscard]] std::shared_ptr<const core::Engine::ShaderHost> offer(std::shared_ptr<const io::Package> package, const core::AppConfig& config) const;

  private:
    // Whose folder the package of the app holds: its own, if it has one, or the one that `mount` added.
    enum class Source : std::uint8_t {
        Own,
        Around,
        Sdk,
    };

    std::shared_ptr<const core::Engine::ShaderHost> around;
    Source source = Source::Own;
};

} // namespace haylen::platform
