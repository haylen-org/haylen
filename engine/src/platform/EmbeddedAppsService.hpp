#pragma once

#include <memory>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/EmbeddedAppsProvider.hpp"
#include "haylen/platform/EmbeddedRuntime.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::platform {

class EmbeddedRuntimesPlugin;

// The provider of `haylen.platform.EmbeddedApps`, through which plugins of any language run apps inside the app. It keeps the runtime of each app until its owner ends or the plugin closes it.
class EmbeddedAppsService final : public EmbeddedAppsProvider {
  public:
    EmbeddedAppsService();

    void start(core::Engine& owner, EmbeddedRuntimesPlugin& runtimes) noexcept;
    void stop();

    [[nodiscard]] HaylenHandle open(const EmbeddedAppsClient::Options& options, HaylenCallback listener, HaylenOwner owner) override;
    void start(HaylenHandle app) override;
    void stop(HaylenHandle app) override;
    void restart(HaylenHandle app) override;
    void pause(HaylenHandle app) override;
    void resume(HaylenHandle app) override;
    void setSurface(HaylenHandle app, const EmbeddedAppsClient::Surface& surface) override;
    void focus(HaylenHandle app) override;
    void blur(HaylenHandle app) override;
    void setPlacement(HaylenHandle app, math::Rect2D area) override;
    void postInput(HaylenHandle app, const EventQueueClient::Event& event) override;
    void send(HaylenHandle app, std::string_view name, std::string_view data) override;
    [[nodiscard]] EmbeddedAppsClient::State getState(HaylenHandle app) override;
    [[nodiscard]] HaylenHandle getTexture(HaylenHandle app, HaylenOwner owner) override;
    void close(HaylenHandle app) override;

  private:
    // The size of an app whose options give none, in points.
    static constexpr math::Vec2 kDefaultSize{640.0F, 360.0F};

    // The listener outlives the signals of the runtime, which leave with the lifetime.
    struct App {
        core::ContractCallback listener;
        std::shared_ptr<EmbeddedRuntime> runtime;
        core::LifetimeSource lifetime;
    };

    // The size, the pixel density and the safe area that a surface of the contract asks for.
    struct Shape {
        math::Vec2 size;
        float pixelDensity = 1.0F;
        math::Insets safeArea;
    };

    [[nodiscard]] static std::shared_ptr<io::Package> openPackage(const EmbeddedAppsClient::Options& options, std::shared_ptr<io::Package> given);
    [[nodiscard]] static EmbeddedRuntime::Options readOptions(const EmbeddedAppsClient::Options& options);
    [[nodiscard]] static Shape readSurface(const EmbeddedAppsClient::Surface& surface) noexcept;
    static void follow(const std::shared_ptr<App>& app);
    static void tell(const std::weak_ptr<App>& app, const EmbeddedAppsClient::Event& event);

    // The runtime of an app, which its caller holds while the listener of the app may close it.
    [[nodiscard]] std::shared_ptr<EmbeddedRuntime> find(HaylenHandle app) const;

    core::Engine* engine = nullptr;
    EmbeddedRuntimesPlugin* plugin = nullptr;
    core::OwnedEntries<std::shared_ptr<App>> apps;
};

} // namespace haylen::platform
