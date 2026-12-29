#include "ui/RoutersService.hpp"

#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/VariantJson.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/ui/NavigationTransition.hpp"
#include "ui/NavigationService.hpp"

namespace haylen::ui {

HaylenHandle RoutersService::create(HaylenOwner owner, RouteScreensClient screens, const RoutersClient::Options& options) {
    const core::Lifetime lifetime = owners->toLifetime(owner);
    Router::Options made{.routes = {}, .links = options.links, .restores = options.restores};
    if (options.tabs != 0) {
        made.tabs = navigation.getTabs(options.tabs);
    }

    if (options.stack != 0) {
        made.stack = navigation.getStack(options.stack);
    }

    std::vector<bool> screenless;
    for (const HaylenUiRoutersRoute& described : options.routes) {
        const RoutersClient::Route route = RoutersClient::Route::fromC(described);
        made.routes.push_back(toRoute(route));
        screenless.push_back(route.selectsTab);
    }

    for (const HaylenString& scheme : options.schemes) {
        made.schemes.emplace_back(core::ContractValues::fromC(scheme));
    }

    for (const HaylenString& host : options.hosts) {
        made.hosts.emplace_back(core::ContractValues::fromC(host));
    }

    const auto router = core::ContractError::asInvalidResult([&] { return std::make_shared<ContractRouter>(ui, screens, std::move(made), screenless); });
    return routers.add(router, lifetime);
}

void RoutersService::open(HaylenHandle router, std::string_view link, const NavigationClient::Transition& transition) {
    const NavigationTransition change = NavigationService::toTransition(transition).value_or(NavigationTransition{});
    core::ContractError::asInvalidResult([&] { get(router).getRouter().open(link, change); });
}

void RoutersService::push(HaylenHandle router, std::string_view location, const NavigationClient::Transition& transition) {
    const NavigationTransition change = NavigationService::toTransition(transition).value_or(NavigationTransition{});
    core::ContractError::asInvalidResult([&] { get(router).getRouter().push(location, change); });
}

RoutersClient::Match RoutersService::match(HaylenHandle router, std::string_view link) {
    ContractRouter& asked = get(router);
    const std::optional<Router::Match> found = core::ContractError::asInvalidResult([&] { return asked.getRouter().match(link); });
    if (!found) {
        return {};
    }

    return {.matched = true, .route = found->route->name, .parameters = asked.keep(found->parameters)};
}

std::string_view RoutersService::getLocation(HaylenHandle router, ScreenClient screen) {
    return get(router).getLocation(screen);
}

const core::Variant& RoutersService::save(HaylenHandle router) {
    ContractRouter& saved = get(router);
    return saved.keep(saved.getRouter().save());
}

void RoutersService::restore(HaylenHandle router, const core::Variant& state) {
    core::ContractError::asInvalidResult([&] { get(router).getRouter().restore(core::VariantJson::toJson(state)); });
}

std::string_view RoutersService::getWaitingLink(HaylenHandle router) {
    return get(router).getWaitingLink();
}

void RoutersService::dropWaitingLink(HaylenHandle router) {
    get(router).getRouter().dropWaitingLink();
}

void RoutersService::release(HaylenHandle router) {
    routers.remove(router, std::format("The router {}", router));
}

Router::Route RoutersService::toRoute(const RoutersClient::Route& route) const {
    Router::Route made{.name = std::string(route.name), .path = std::string(route.path), .tab = std::string(route.tab), .parent = std::string(route.parent), .detail = route.detail};
    for (const HaylenUiRoutersParameter& described : route.query) {
        const RoutersClient::Parameter parameter = RoutersClient::Parameter::fromC(described);
        const std::optional<Router::Type> type = core::EnumNames<RoutersClient::ParameterType>::indexOf(parameter.type) ? core::EnumNames<Router::Type>::fromName(core::EnumNames<RoutersClient::ParameterType>::name(parameter.type)) : std::nullopt;
        if (!type) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The query parameter \"{}\" of the route \"{}\" has a type that no parameter takes.", parameter.name, route.name));
        }

        made.query.emplace_back(std::string(parameter.name), *type);
    }

    if (route.presented) {
        made.presentation = navigation.toPresentation(route.presentation);
    }

    return made;
}

ContractRouter& RoutersService::get(HaylenHandle router) const {
    const std::shared_ptr<ContractRouter>* found = routers.find(router);
    if (found == nullptr || (*found)->getRouter().isClosed()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The router {} was released or its owner ended.", router));
    }

    return **found;
}

} // namespace haylen::ui
