#include "ui/ContractRouter.hpp"

#include <cstddef>
#include <format>
#include <utility>

#include "core/VariantJson.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/Ui.hpp"

namespace haylen::ui {

ContractRouter::ContractRouter(Ui& owner, RouteScreensClient maker, Router::Options options, const std::vector<bool>& screenless) : ui(owner), screens(maker) {
    for (std::size_t index = 0; index < options.routes.size(); ++index) {
        Router::Route& route = options.routes[index];
        if (!screenless[index]) {
            route.screen = [this, name = route.name](const core::Json& parameters) { return make(name, parameters); };
        }
    }

    router = ui.getNavigation().createRouter(std::move(options));
    unmatched = core::ScopedConnection(router->unmatched.connect([this](const std::string& link) { screens.unmatched(link); }));
}

ContractRouter::~ContractRouter() {
    router->close();
}

const std::string& ContractRouter::getLocation(ScreenClient screen) {
    location.clear();
    for (const std::weak_ptr<ContractScreen>& entry : shown) {
        const std::shared_ptr<ContractScreen> found = entry.lock();
        if (found && found->shows(screen)) {
            location = router->getLocation(*found);
            break;
        }
    }

    return location;
}

const core::Variant& ContractRouter::keep(const core::Json& value) {
    answer = core::VariantJson::fromJson(value);
    return answer;
}

std::shared_ptr<Screen> ContractRouter::make(std::string_view route, const core::Json& parameters) {
    const ScreenClient made = screens.makeScreen(route, core::VariantJson::fromJson(parameters));
    if (!made.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("The plugin made no screen for the route \"{}\". Return the object of a screen, or mark a route that only selects its tab with \"selectsTab\".", route));
    }

    std::erase_if(shown, [](const std::weak_ptr<ContractScreen>& entry) { return entry.expired(); });
    auto screen = std::make_shared<ContractScreen>(ui, made);
    shown.push_back(screen);
    return screen;
}

} // namespace haylen::ui
