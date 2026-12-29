// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `69572d5c41272ea579951cb88a473e3168a8f03142e859075d37c69106c3bd60`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/NavigationClient.hpp"
#include "haylen/ui/RouteScreensClient.hpp"
#include "haylen/ui/ScreenClient.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.Routers`, which calls the table of its provider. The routes of an app or of a plugin, which turn a link or a location into the state of the navigation: the selected tab, the screens of its stack with their parents under them, the detail of a split and the presentations. Each route has a path of segments, some of which are typed parameters, such as `artist/{id:integer}`, and names no screen itself: the plugin makes the screen of a route from its parameters as the router asks for it.
class RoutersClient final {
  public:
    // What the text of a parameter reads as.
    enum class ParameterType : std::uint32_t {
        String,
        Integer,
        Number,
        Boolean,
    };

    // A parameter of the query of a link, which a link may leave out.
    struct Parameter {
        static constexpr std::uint64_t kType = HAYLEN_UI_ROUTERS_PARAMETER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Routers.Parameter";

        std::string_view name{};
        RoutersClient::ParameterType type{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiRoutersParameter toC(const Parameter& value) noexcept {
            HaylenUiRoutersParameter result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.type = static_cast<std::uint32_t>(value.type);
            return result;
        }
        [[nodiscard]] static Parameter fromC(const HaylenUiRoutersParameter& value) noexcept {
            Parameter result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.type = static_cast<RoutersClient::ParameterType>(value.type);
            result.next = value.header.next;
            return result;
        }
    };

    // A route.
    struct Route {
        static constexpr std::uint64_t kType = HAYLEN_UI_ROUTERS_ROUTE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Routers.Route";

        std::string_view name{};
        std::string_view path{};
        std::span<const HaylenUiRoutersParameter> query{};
        std::string_view tab{};
        std::string_view parent{};
        bool detail{};
        bool selectsTab{};
        bool presented{};
        NavigationClient::PresentationOptions presentation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiRoutersRoute toC(const Route& value) noexcept {
            HaylenUiRoutersRoute result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.path = haylen::core::ContractValues::toC(value.path);
            result.query = value.query.data();
            result.queryCount = value.query.size();
            result.tab = haylen::core::ContractValues::toC(value.tab);
            result.parent = haylen::core::ContractValues::toC(value.parent);
            result.detail = value.detail;
            result.selectsTab = value.selectsTab;
            result.presented = value.presented;
            result.presentation = NavigationClient::PresentationOptions::toC(value.presentation);
            return result;
        }
        [[nodiscard]] static Route fromC(const HaylenUiRoutersRoute& value) noexcept {
            Route result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.path = haylen::core::ContractValues::fromC(value.path);
            result.query = value.queryCount == 0 ? std::span<const HaylenUiRoutersParameter>() : std::span<const HaylenUiRoutersParameter>(value.query, value.queryCount);
            result.tab = haylen::core::ContractValues::fromC(value.tab);
            result.parent = haylen::core::ContractValues::fromC(value.parent);
            result.detail = value.detail;
            result.selectsTab = value.selectsTab;
            result.presented = value.presented;
            result.presentation = NavigationClient::PresentationOptions::fromC(value.presentation);
            result.next = value.header.next;
            return result;
        }
    };

    // What a router is made of.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_UI_ROUTERS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Routers.Options";

        HaylenHandle tabs{};
        HaylenHandle stack{};
        std::span<const HaylenUiRoutersRoute> routes{};
        std::span<const HaylenString> schemes{};
        std::span<const HaylenString> hosts{};
        bool links{};
        bool restores{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiRoutersOptions toC(const Options& value) noexcept {
            HaylenUiRoutersOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tabs = value.tabs;
            result.stack = value.stack;
            result.routes = value.routes.data();
            result.routesCount = value.routes.size();
            result.schemes = value.schemes.data();
            result.schemesCount = value.schemes.size();
            result.hosts = value.hosts.data();
            result.hostsCount = value.hosts.size();
            result.links = value.links;
            result.restores = value.restores;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenUiRoutersOptions& value) noexcept {
            Options result;
            result.tabs = value.tabs;
            result.stack = value.stack;
            result.routes = value.routesCount == 0 ? std::span<const HaylenUiRoutersRoute>() : std::span<const HaylenUiRoutersRoute>(value.routes, value.routesCount);
            result.schemes = value.schemesCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.schemes, value.schemesCount);
            result.hosts = value.hostsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.hosts, value.hostsCount);
            result.links = value.links;
            result.restores = value.restores;
            result.next = value.header.next;
            return result;
        }
    };

    // What a link matches, which stays valid until the next call.
    struct Match {
        static constexpr std::uint64_t kType = HAYLEN_UI_ROUTERS_MATCH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Routers.Match";

        bool matched{};
        std::string_view route{};
        haylen::core::Variant parameters{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiRoutersMatch toC(const Match& value) {
            HaylenUiRoutersMatch result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.matched = value.matched;
            result.route = haylen::core::ContractValues::toC(value.route);
            result.parameters = haylen::core::ContractValues::toC(value.parameters);
            return result;
        }
        [[nodiscard]] static Match fromC(const HaylenUiRoutersMatch& value) {
            Match result;
            result.matched = value.matched;
            result.route = haylen::core::ContractValues::fromC(value.route);
            result.parameters = haylen::core::ContractValues::fromC(value.parameters);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.Routers";

    RoutersClient() = default;
    explicit RoutersClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiRoutersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, RouteScreensClient screens, const RoutersClient::Options& options) const {
        const HaylenUiRoutersOptions optionsValue = RoutersClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, screens.getObject(), &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void open(HaylenHandle router, std::string_view link, const NavigationClient::Transition& transition) const {
        const HaylenUiNavigationTransition transitionValue = NavigationClient::Transition::toC(transition);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, router, haylen::core::ContractValues::toC(link), &transitionValue, failure.getError());
        failure.check(code, kName, "open");
    }

    void push(HaylenHandle router, std::string_view location, const NavigationClient::Transition& transition) const {
        const HaylenUiNavigationTransition transitionValue = NavigationClient::Transition::toC(transition);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->push(self, router, haylen::core::ContractValues::toC(location), &transitionValue, failure.getError());
        failure.check(code, kName, "push");
    }

    [[nodiscard]] RoutersClient::Match match(HaylenHandle router, std::string_view link) const {
        HaylenUiRoutersMatch result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->match(self, router, haylen::core::ContractValues::toC(link), &result, failure.getError());
        failure.check(code, kName, "match");
        return RoutersClient::Match::fromC(result);
    }

    [[nodiscard]] std::string_view getLocation(HaylenHandle router, ScreenClient screen) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getLocation(self, router, screen.getObject(), &result, failure.getError());
        failure.check(code, kName, "getLocation");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] haylen::core::Variant save(HaylenHandle router) const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->save(self, router, &result, failure.getError());
        failure.check(code, kName, "save");
        return haylen::core::ContractValues::fromC(result);
    }

    void restore(HaylenHandle router, const haylen::core::Variant& state) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->restore(self, router, haylen::core::ContractValues::toC(state), failure.getError());
        failure.check(code, kName, "restore");
    }

    [[nodiscard]] std::string_view getWaitingLink(HaylenHandle router) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getWaitingLink(self, router, &result, failure.getError());
        failure.check(code, kName, "getWaitingLink");
        return haylen::core::ContractValues::fromC(result);
    }

    void dropWaitingLink(HaylenHandle router) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->dropWaitingLink(self, router, failure.getError());
        failure.check(code, kName, "dropWaitingLink");
    }

    void release(HaylenHandle router) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, router, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenUiRoutersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::RoutersClient::ParameterType> : EnumTable<haylen::ui::RoutersClient::ParameterType> {
    static constexpr std::array<Entry, 4> kNames{{{"string", Value::String}, {"integer", Value::Integer}, {"number", Value::Number}, {"boolean", Value::Boolean}}};
};

} // namespace haylen::core
