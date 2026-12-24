#pragma once

#include <memory>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/NavigationClient.hpp"
#include "haylen/ui/RouteScreensClient.hpp"
#include "haylen/ui/Router.hpp"
#include "haylen/ui/RoutersClient.hpp"
#include "haylen/ui/RoutersProvider.hpp"
#include "haylen/ui/ScreenClient.hpp"
#include "ui/ContractRouter.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::ui {

class NavigationService;
class Ui;

// The provider of `haylen.ui.Routers`, which makes the routers of plugins over the tabs and the stacks that `haylen.ui.Navigation` made. A router closes with its handle or its owner.
class RoutersService final : public RoutersProvider {
  public:
    RoutersService(Ui& owner, const NavigationService& shownIn) noexcept : ui(owner), navigation(shownIn) {}

    // Takes the owners of the kernel once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }
    void stop() {
        routers.clear();
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, RouteScreensClient screens, const RoutersClient::Options& options) override;
    void open(HaylenHandle router, std::string_view link, const NavigationClient::Transition& transition) override;
    void push(HaylenHandle router, std::string_view location, const NavigationClient::Transition& transition) override;
    [[nodiscard]] RoutersClient::Match match(HaylenHandle router, std::string_view link) override;
    [[nodiscard]] std::string_view getLocation(HaylenHandle router, ScreenClient screen) override;
    [[nodiscard]] const core::Variant& save(HaylenHandle router) override;
    void restore(HaylenHandle router, const core::Variant& state) override;
    void release(HaylenHandle router) override;

  private:
    [[nodiscard]] Router::Route toRoute(const RoutersClient::Route& route) const;
    [[nodiscard]] ContractRouter& get(HaylenHandle router) const;

    Ui& ui;
    const NavigationService& navigation;
    core::LifetimesService* lifetimes = nullptr;
    core::OwnedEntries<std::shared_ptr<ContractRouter>> routers{[](const std::shared_ptr<ContractRouter>& router) { router->getRouter().close(); }};
};

} // namespace haylen::ui
