// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `97c129f828ee9d728e86f2ead3ada6e5ec672d5b8678dd99704a8781181d62f7`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/3d/navigation/AreaCosts3D.hpp"
#include "haylen/3d/navigation/Crowd3DClient.hpp"
#include "haylen/3d/navigation/LinkKind3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// The client of the service `haylen.navigation3d.Agents3D`, which calls the table of its provider. The agents of the 3D nodes, the `agent3d` components that plugins add, change and remove through `haylen.nodes.Trees`, whose size, speed and mesh are properties of the component. This service sends them on their way and tells what they do. An agent is named by its tree and its node, and every place is a place of that tree, in meters. A node without an agent fails with `notFound`.
class Agents3DClient final {
  public:
    // What an agent reports.
    enum class Event : std::uint32_t {
        Arrive,
        Link,
    };

    // What an agent does.
    struct Facts {
        Crowd3DClient::AgentState state{};
        bool hasTarget{};
        haylen::math::Vec3 target{};
        haylen::math::Vec3 velocity{};
        bool partial{};
        bool joined{};
        std::uint32_t agent{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation3DAgents3DFacts toC(const Facts& value) noexcept {
            HaylenNavigation3DAgents3DFacts result{};
            result.header.type = HAYLEN_NAVIGATION3D_AGENTS3D_FACTS_TYPE;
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
        [[nodiscard]] static Facts fromC(const HaylenNavigation3DAgents3DFacts& value) noexcept {
            Facts result;
            result.state = static_cast<Crowd3DClient::AgentState>(value.state);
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

    // An event of an agent as its listeners receive it. The fields of the link are empty for an arrival.
    struct Moment {
        std::uint64_t tree{};
        std::uint64_t node{};
        Agents3DClient::Event event{};
        haylen::math::Vec3 position{};
        bool partial{};
        std::uint32_t link{};
        LinkKind3D linkKind{};
        haylen::math::Vec3 linkEnd{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation3DAgents3DMoment toC(const Moment& value) noexcept {
            HaylenNavigation3DAgents3DMoment result{};
            result.header.type = HAYLEN_NAVIGATION3D_AGENTS3D_MOMENT_TYPE;
            result.header.next = value.next;
            result.tree = value.tree;
            result.node = value.node;
            result.event = static_cast<std::uint32_t>(value.event);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.partial = value.partial;
            result.link = value.link;
            result.linkKind = static_cast<std::uint32_t>(value.linkKind);
            result.linkEnd = haylen::core::ContractValues::toC(value.linkEnd);
            return result;
        }
        [[nodiscard]] static Moment fromC(const HaylenNavigation3DAgents3DMoment& value) noexcept {
            Moment result;
            result.tree = value.tree;
            result.node = value.node;
            result.event = static_cast<Agents3DClient::Event>(value.event);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.partial = value.partial;
            result.link = value.link;
            result.linkKind = static_cast<LinkKind3D>(value.linkKind);
            result.linkEnd = haylen::core::ContractValues::fromC(value.linkEnd);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.navigation3d.Agents3D";

    Agents3DClient() = default;
    explicit Agents3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenNavigation3DAgents3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] bool walkTo(std::uint64_t tree, std::uint64_t node, haylen::math::Vec3 point) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->walkTo(self, tree, node, haylen::core::ContractValues::toC(point), &result, failure.getError());
        failure.check(code, kName, "walkTo");
        return result;
    }

    void steer(std::uint64_t tree, std::uint64_t node, haylen::math::Vec3 velocity) const {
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

    [[nodiscard]] Agents3DClient::Facts getFacts(std::uint64_t tree, std::uint64_t node) const {
        HaylenNavigation3DAgents3DFacts result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getFacts(self, tree, node, &result, failure.getError());
        failure.check(code, kName, "getFacts");
        return Agents3DClient::Facts::fromC(result);
    }

    void setFilter(std::uint64_t tree, std::uint64_t node, const AreaCosts3D& filter) const {
        const HaylenNavigation3DAreaCosts3D filterValue = AreaCosts3D::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setFilter(self, tree, node, &filterValue, failure.getError());
        failure.check(code, kName, "setFilter");
    }

    [[nodiscard]] AreaCosts3D getFilter(std::uint64_t tree, std::uint64_t node) const {
        HaylenNavigation3DAreaCosts3D result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getFilter(self, tree, node, &result, failure.getError());
        failure.check(code, kName, "getFilter");
        return AreaCosts3D::fromC(result);
    }

    void listen(std::uint64_t tree, std::uint64_t node, Agents3DClient::Event event, HaylenCallback heard, HaylenOwner owner) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listen(self, tree, node, static_cast<std::uint32_t>(event), heard, owner, failure.getError());
        failure.check(code, kName, "listen");
    }

  private:
    const HaylenNavigation3DAgents3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::navigation3d

namespace haylen::core {

template <> struct EnumNames<haylen::navigation3d::Agents3DClient::Event> : EnumTable<haylen::navigation3d::Agents3DClient::Event> {
    static constexpr std::array<Entry, 2> kNames{{{"arrive", Value::Arrive}, {"link", Value::Link}}};
};

} // namespace haylen::core
