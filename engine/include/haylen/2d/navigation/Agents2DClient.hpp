// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `3ceea16f124aff0561b126b97c4317a6f766869f6089f25a6501e54809053d32`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/navigation/AreaCosts2D.hpp"
#include "haylen/2d/navigation/Crowd2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d {

// The client of the service `haylen.navigation2d.Agents2D`, which calls the table of its provider. The agents of the 2D nodes, the `agent2d` components that plugins add, change and remove through `haylen.nodes.Trees`, whose size, speed and mesh are properties of the component. This service sends them on their way and tells what they do. An agent is named by its tree and its node, and every place is a place of that tree. A node without an agent fails with `notFound`.
class Agents2DClient final {
  public:
    // What an agent does.
    struct Facts {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_AGENTS2D_FACTS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.Agents2D.Facts";

        Crowd2DClient::AgentState state{};
        bool hasTarget{};
        haylen::math::Vec2 target{};
        haylen::math::Vec2 velocity{};
        bool partial{};
        bool joined{};
        std::uint32_t agent{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DAgents2DFacts toC(const Facts& value) noexcept {
            HaylenNavigation2DAgents2DFacts result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.state = static_cast<std::uint32_t>(value.state);
            result.hasTarget = value.hasTarget;
            result.target = haylen::core::ContractValues::toC(value.target);
            result.velocity = haylen::core::ContractValues::toC(value.velocity);
            result.partial = value.partial;
            result.joined = value.joined;
            result.agent = value.agent;
            return result;
        }
        [[nodiscard]] static Facts fromC(const HaylenNavigation2DAgents2DFacts& value) noexcept {
            Facts result;
            result.state = static_cast<Crowd2DClient::AgentState>(value.state);
            result.hasTarget = value.hasTarget;
            result.target = haylen::core::ContractValues::fromC(value.target);
            result.velocity = haylen::core::ContractValues::fromC(value.velocity);
            result.partial = value.partial;
            result.joined = value.joined;
            result.agent = value.agent;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.navigation2d.Agents2D";

    Agents2DClient() = default;
    explicit Agents2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenNavigation2DAgents2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] bool walkTo(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 point) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->walkTo(self, tree, node, haylen::core::ContractValues::toC(point), &result, failure.getError());
        failure.check(code, kName, "walkTo");
        return result;
    }

    void steer(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 velocity) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->steer(self, tree, node, haylen::core::ContractValues::toC(velocity), failure.getError());
        failure.check(code, kName, "steer");
    }

    void stop(std::uint64_t tree, std::uint64_t node) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->stop(self, tree, node, failure.getError());
        failure.check(code, kName, "stop");
    }

    [[nodiscard]] bool completeLink(std::uint64_t tree, std::uint64_t node) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->completeLink(self, tree, node, &result, failure.getError());
        failure.check(code, kName, "completeLink");
        return result;
    }

    [[nodiscard]] Agents2DClient::Facts getFacts(std::uint64_t tree, std::uint64_t node) const {
        HaylenNavigation2DAgents2DFacts result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getFacts(self, tree, node, &result, failure.getError());
        failure.check(code, kName, "getFacts");
        return Agents2DClient::Facts::fromC(result);
    }

    void setFilter(std::uint64_t tree, std::uint64_t node, const AreaCosts2D& filter) const {
        const HaylenNavigation2DAreaCosts2D filterValue = AreaCosts2D::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setFilter(self, tree, node, &filterValue, failure.getError());
        failure.check(code, kName, "setFilter");
    }

    [[nodiscard]] AreaCosts2D getFilter(std::uint64_t tree, std::uint64_t node) const {
        HaylenNavigation2DAreaCosts2D result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getFilter(self, tree, node, &result, failure.getError());
        failure.check(code, kName, "getFilter");
        return AreaCosts2D::fromC(result);
    }

  private:
    const HaylenNavigation2DAgents2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::navigation2d
