// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `e5ba815ce4581baefd57f13cef00ffb9f30814785da85c5752d84f1f81f27c53`.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "haylen/3d/navigation/AreaCosts3D.hpp"
#include "haylen/3d/navigation/LinkKind3D.hpp"
#include "haylen/3d/navigation/NavigationCapabilities3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation3D.h"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// The client of the interface `haylen.navigation3d.Crowd3D`, which calls the table of its provider. The part of a crowd that the backend of its mesh holds, which moves the agents of the crowd over the mesh. The engine checks every value before it reaches the crowd and calls it on the frame thread, only with agents that the crowd holds and filters that it added, and the crowd keeps what it needs of its mesh alive. A crowd of the engine that a plugin calls checks every value as the crowds of scripts do and fails with `invalid` for one out of its range. Every function that belongs to a capability is there exactly when the backend names the capability in `getCapabilities`.
class Crowd3DClient final {
  public:
    // What an agent of a crowd does.
    enum class AgentState : std::uint32_t {
        Walking,
        OnLink,
        Invalid,
    };

    // How carefully an agent picks a velocity that avoids the others.
    enum class Avoidance : std::uint32_t {
        None,
        Low,
        Medium,
        High,
    };

    // How an agent crosses a link.
    enum class LinkTraversal : std::uint32_t {
        Automatic,
        Manual,
    };

    // The size of a crowd, which the engine checked.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION3D_CROWD3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation3d.Crowd3D.Options";

        std::uint32_t maxAgents{};
        float maxAgentRadius{};
        std::uint32_t pathBudget{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation3DCrowd3DOptions toC(const Options& value) noexcept {
            HaylenNavigation3DCrowd3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.maxAgents = value.maxAgents;
            result.maxAgentRadius = value.maxAgentRadius;
            result.pathBudget = value.pathBudget;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenNavigation3DCrowd3DOptions& value) noexcept {
            Options result;
            result.maxAgents = value.maxAgents;
            result.maxAgentRadius = value.maxAgentRadius;
            result.pathBudget = value.pathBudget;
            result.next = value.header.next;
            return result;
        }
    };

    // An agent that the engine checked, in meters and seconds.
    struct Agent {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION3D_CROWD3D_AGENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation3d.Crowd3D.Agent";

        haylen::math::Vec3 position{};
        float radius{};
        float height{};
        float maxSpeed{};
        float maxAcceleration{};
        float collisionRange{};
        float pathOptimizationRange{};
        float separationWeight{};
        Crowd3DClient::Avoidance avoidance{};
        bool anticipateTurns{};
        bool optimizeVisibility{};
        bool optimizeTopology{};
        bool separation{};
        std::uint32_t filter{};
        Crowd3DClient::LinkTraversal linkTraversal{};
        float jumpHeight{};
        float climbSpeed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation3DCrowd3DAgent toC(const Agent& value) noexcept {
            HaylenNavigation3DCrowd3DAgent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.radius = value.radius;
            result.height = value.height;
            result.maxSpeed = value.maxSpeed;
            result.maxAcceleration = value.maxAcceleration;
            result.collisionRange = value.collisionRange;
            result.pathOptimizationRange = value.pathOptimizationRange;
            result.separationWeight = value.separationWeight;
            result.avoidance = static_cast<std::uint32_t>(value.avoidance);
            result.anticipateTurns = value.anticipateTurns;
            result.optimizeVisibility = value.optimizeVisibility;
            result.optimizeTopology = value.optimizeTopology;
            result.separation = value.separation;
            result.filter = value.filter;
            result.linkTraversal = static_cast<std::uint32_t>(value.linkTraversal);
            result.jumpHeight = value.jumpHeight;
            result.climbSpeed = value.climbSpeed;
            return result;
        }
        [[nodiscard]] static Agent fromC(const HaylenNavigation3DCrowd3DAgent& value) noexcept {
            Agent result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.radius = value.radius;
            result.height = value.height;
            result.maxSpeed = value.maxSpeed;
            result.maxAcceleration = value.maxAcceleration;
            result.collisionRange = value.collisionRange;
            result.pathOptimizationRange = value.pathOptimizationRange;
            result.separationWeight = value.separationWeight;
            result.avoidance = static_cast<Crowd3DClient::Avoidance>(value.avoidance);
            result.anticipateTurns = value.anticipateTurns;
            result.optimizeVisibility = value.optimizeVisibility;
            result.optimizeTopology = value.optimizeTopology;
            result.separation = value.separation;
            result.filter = value.filter;
            result.linkTraversal = static_cast<Crowd3DClient::LinkTraversal>(value.linkTraversal);
            result.jumpHeight = value.jumpHeight;
            result.climbSpeed = value.climbSpeed;
            result.next = value.header.next;
            return result;
        }
    };

    // Where an agent is and what it does.
    struct AgentFacts {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION3D_CROWD3D_AGENT_FACTS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation3d.Crowd3D.AgentFacts";

        haylen::math::Vec3 position{};
        haylen::math::Vec3 velocity{};
        Crowd3DClient::AgentState state{};
        bool partial{};
        bool hasTarget{};
        haylen::math::Vec3 target{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation3DCrowd3DAgentFacts toC(const AgentFacts& value) noexcept {
            HaylenNavigation3DCrowd3DAgentFacts result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.velocity = haylen::core::ContractValues::toC(value.velocity);
            result.state = static_cast<std::uint32_t>(value.state);
            result.partial = value.partial;
            result.hasTarget = value.hasTarget;
            result.target = haylen::core::ContractValues::toC(value.target);
            return result;
        }
        [[nodiscard]] static AgentFacts fromC(const HaylenNavigation3DCrowd3DAgentFacts& value) noexcept {
            AgentFacts result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.velocity = haylen::core::ContractValues::fromC(value.velocity);
            result.state = static_cast<Crowd3DClient::AgentState>(value.state);
            result.partial = value.partial;
            result.hasTarget = value.hasTarget;
            result.target = haylen::core::ContractValues::fromC(value.target);
            result.next = value.header.next;
            return result;
        }
    };

    // An agent with its position and velocity.
    struct AgentMotion {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION3D_CROWD3D_AGENT_MOTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation3d.Crowd3D.AgentMotion";

        std::uint32_t agent{};
        haylen::math::Vec3 position{};
        haylen::math::Vec3 velocity{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation3DCrowd3DAgentMotion toC(const AgentMotion& value) noexcept {
            HaylenNavigation3DCrowd3DAgentMotion result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.agent = value.agent;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.velocity = haylen::core::ContractValues::toC(value.velocity);
            return result;
        }
        [[nodiscard]] static AgentMotion fromC(const HaylenNavigation3DCrowd3DAgentMotion& value) noexcept {
            AgentMotion result;
            result.agent = value.agent;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.velocity = haylen::core::ContractValues::fromC(value.velocity);
            result.next = value.header.next;
            return result;
        }
    };

    // An agent that reached a link in the last step.
    struct LinkEntry {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION3D_CROWD3D_LINK_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation3d.Crowd3D.LinkEntry";

        std::uint32_t agent{};
        std::uint32_t link{};
        LinkKind3D kind{};
        haylen::math::Vec3 start{};
        haylen::math::Vec3 end{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation3DCrowd3DLinkEntry toC(const LinkEntry& value) noexcept {
            HaylenNavigation3DCrowd3DLinkEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.agent = value.agent;
            result.link = value.link;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.start = haylen::core::ContractValues::toC(value.start);
            result.end = haylen::core::ContractValues::toC(value.end);
            return result;
        }
        [[nodiscard]] static LinkEntry fromC(const HaylenNavigation3DCrowd3DLinkEntry& value) noexcept {
            LinkEntry result;
            result.agent = value.agent;
            result.link = value.link;
            result.kind = static_cast<LinkKind3D>(value.kind);
            result.start = haylen::core::ContractValues::fromC(value.start);
            result.end = haylen::core::ContractValues::fromC(value.end);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.navigation3d.Crowd3D";

    Crowd3DClient() = default;
    explicit Crowd3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenNavigation3DCrowd3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->addFilter == nullptr) {
            return "the function \"addFilter\"";
        }
        if (table->setFilter == nullptr) {
            return "the function \"setFilter\"";
        }
        if (table->addAgent == nullptr) {
            return "the function \"addAgent\"";
        }
        if (table->setAgent == nullptr) {
            return "the function \"setAgent\"";
        }
        if (table->removeAgent == nullptr) {
            return "the function \"removeAgent\"";
        }
        if (table->hasAgent == nullptr) {
            return "the function \"hasAgent\"";
        }
        if (table->readAgents == nullptr) {
            return "the function \"readAgents\"";
        }
        if (table->setTarget == nullptr) {
            return "the function \"setTarget\"";
        }
        if (table->setVelocity == nullptr) {
            return "the function \"setVelocity\"";
        }
        if (table->clearTarget == nullptr) {
            return "the function \"clearTarget\"";
        }
        if (table->setPosition == nullptr) {
            return "the function \"setPosition\"";
        }
        if (table->step == nullptr) {
            return "the function \"step\"";
        }
        if (table->getAgent == nullptr) {
            return "the function \"getAgent\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    // What a backend without a capability lacks, as the end of a sentence about the backend.
    static constexpr std::string_view kWithoutLinks = "crosses no links";
    static constexpr std::string_view kWithoutDebugDrawing = "draws no debug view";

    // Finds the first function that the table lacks for a capability that the backend names, or gives for one that it does not name.
    [[nodiscard]] std::optional<haylen::core::ContractCapabilities::Mismatch> findMismatch(const NavigationCapabilities3D& capabilities) const noexcept {
        if (const auto found = haylen::core::ContractCapabilities::find("links", capabilities.links, {{"completeLink", table->completeLink != nullptr}, {"readLinkEntries", table->readLinkEntries != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("debugDrawing", capabilities.debugDrawing, {{"drawDebug", table->drawDebug != nullptr}})) {
            return found;
        }
        return std::nullopt;
    }

    [[nodiscard]] std::uint32_t addFilter(const AreaCosts3D& filter) const {
        const HaylenNavigation3DAreaCosts3D filterValue = AreaCosts3D::toC(filter);
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addFilter(self, &filterValue, &result, failure.getError());
        failure.check(code, kName, "addFilter");
        return result;
    }

    void setFilter(std::uint32_t index, const AreaCosts3D& filter) const {
        const HaylenNavigation3DAreaCosts3D filterValue = AreaCosts3D::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setFilter(self, index, &filterValue, failure.getError());
        failure.check(code, kName, "setFilter");
    }

    [[nodiscard]] std::uint32_t addAgent(const Crowd3DClient::Agent& agent) const {
        const HaylenNavigation3DCrowd3DAgent agentValue = Crowd3DClient::Agent::toC(agent);
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addAgent(self, &agentValue, &result, failure.getError());
        failure.check(code, kName, "addAgent");
        return result;
    }

    void setAgent(std::uint32_t agent, const Crowd3DClient::Agent& values) const {
        const HaylenNavigation3DCrowd3DAgent valuesValue = Crowd3DClient::Agent::toC(values);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setAgent(self, agent, &valuesValue, failure.getError());
        failure.check(code, kName, "setAgent");
    }

    [[nodiscard]] bool removeAgent(std::uint32_t agent) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeAgent(self, agent, &result, failure.getError());
        failure.check(code, kName, "removeAgent");
        return result;
    }

    [[nodiscard]] bool hasAgent(std::uint32_t agent) const noexcept {
        return table->hasAgent(self, agent);
    }

    void readAgents(HaylenSink agents) const noexcept {
        table->readAgents(self, agents);
    }

    [[nodiscard]] bool setTarget(std::uint32_t agent, haylen::math::Vec3 target) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTarget(self, agent, haylen::core::ContractValues::toC(target), &result, failure.getError());
        failure.check(code, kName, "setTarget");
        return result;
    }

    void setVelocity(std::uint32_t agent, haylen::math::Vec3 velocity) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setVelocity(self, agent, haylen::core::ContractValues::toC(velocity), failure.getError());
        failure.check(code, kName, "setVelocity");
    }

    void clearTarget(std::uint32_t agent) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clearTarget(self, agent, failure.getError());
        failure.check(code, kName, "clearTarget");
    }

    [[nodiscard]] bool setPosition(std::uint32_t agent, haylen::math::Vec3 position) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPosition(self, agent, haylen::core::ContractValues::toC(position), &result, failure.getError());
        failure.check(code, kName, "setPosition");
        return result;
    }

    [[nodiscard]] bool completeLink(std::uint32_t agent) const {
        if (table->completeLink == nullptr) {
            return false;
        }
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->completeLink(self, agent, &result, failure.getError());
        failure.check(code, kName, "completeLink");
        return result;
    }

    void step(float deltaSeconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->step(self, deltaSeconds, failure.getError());
        failure.check(code, kName, "step");
    }

    [[nodiscard]] Crowd3DClient::AgentFacts getAgent(std::uint32_t agent) const {
        HaylenNavigation3DCrowd3DAgentFacts result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getAgent(self, agent, &result, failure.getError());
        failure.check(code, kName, "getAgent");
        return Crowd3DClient::AgentFacts::fromC(result);
    }

    void readLinkEntries(HaylenSink entries) const noexcept {
        if (table->readLinkEntries == nullptr) {
            return;
        }
        table->readLinkEntries(self, entries);
    }

    void drawDebug(haylen::debug::DebugDrawClient target) const {
        if (table->drawDebug == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend draws no debug view.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawDebug(self, target.getObject(), failure.getError());
        failure.check(code, kName, "drawDebug");
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenNavigation3DCrowd3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::navigation3d

namespace haylen::core {

template <> struct EnumNames<haylen::navigation3d::Crowd3DClient::AgentState> : EnumTable<haylen::navigation3d::Crowd3DClient::AgentState> {
    static constexpr std::array<Entry, 3> kNames{{{"walking", Value::Walking}, {"onLink", Value::OnLink}, {"invalid", Value::Invalid}}};
};

template <> struct EnumNames<haylen::navigation3d::Crowd3DClient::Avoidance> : EnumTable<haylen::navigation3d::Crowd3DClient::Avoidance> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"low", Value::Low}, {"medium", Value::Medium}, {"high", Value::High}}};
};

template <> struct EnumNames<haylen::navigation3d::Crowd3DClient::LinkTraversal> : EnumTable<haylen::navigation3d::Crowd3DClient::LinkTraversal> {
    static constexpr std::array<Entry, 2> kNames{{{"automatic", Value::Automatic}, {"manual", Value::Manual}}};
};

} // namespace haylen::core
