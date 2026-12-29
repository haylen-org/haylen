#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/RouteScreensClient.hpp"
#include "haylen/ui/Router.hpp"
#include "haylen/ui/ScreenClient.hpp"
#include "ui/ContractScreen.hpp"

namespace haylen::ui {

class Ui;

// A router of a plugin, whose routes ask the plugin for their screens through `haylen.ui.RouteScreens`. It knows the screens that the plugin made for it by their objects, and keeps the texts and values that its answers lend until the next call.
class ContractRouter final : public std::enable_shared_from_this<ContractRouter> {
  public:
    // Makes the router, whose routes `options` names with neither a screen nor whether they make one, which `screenless` tells by their place. Throws as `Navigation::createRouter` does.
    ContractRouter(Ui& owner, RouteScreensClient maker, Router::Options options, const std::vector<bool>& screenless);
    ~ContractRouter();

    ContractRouter(const ContractRouter&) = delete;
    ContractRouter& operator=(const ContractRouter&) = delete;

    [[nodiscard]] Router& getRouter() const noexcept {
        return *router;
    }

    // The location of the screen of an object of the plugin, or an empty text for one that the router did not show.
    [[nodiscard]] const std::string& getLocation(ScreenClient screen);

    // The link that waits for a screen that kept its place, or an empty text.
    [[nodiscard]] const std::string& getWaitingLink();

    // Keeps the parameters of a match or a state for the answer that lends it.
    [[nodiscard]] const core::Variant& keep(const core::Json& value);

  private:
    [[nodiscard]] std::shared_ptr<Screen> make(std::string_view route, const core::Json& parameters);

    Ui& ui;
    RouteScreensClient screens;
    std::shared_ptr<Router> router;
    std::vector<std::weak_ptr<ContractScreen>> shown;
    core::ScopedConnection unmatched;
    std::string location;
    std::string waitingLink;
    core::Variant answer;
};

} // namespace haylen::ui
