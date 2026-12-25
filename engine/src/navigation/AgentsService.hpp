#pragma once

#include <cstdint>
#include <optional>

#include "haylen/core/ContractError.hpp"
#include "haylen/nodes/NodeKeys.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::navigation {

// What the providers of the agents of the nodes of both dimensions do alike: they send the agent of a node on its way and tell what it does. The types of the dimension are its `Plugin`, its `Provider` with the `Facts` of its client and the `AgentState` of the client of its crowd, its `Agent`, its `Point`, its `Filter` with the `AreaCosts` of the contract, and the `ContractTypes` that convert between them.
template <typename Types> class AgentsService : public Types::Provider {
  public:
    using Agent = typename Types::Agent;
    using AreaCosts = typename Types::AreaCosts;
    using ContractTypes = typename Types::ContractTypes;
    using Facts = typename Types::Facts;
    using Point = typename Types::Point;

    // The plugin of the dimension outlives the service, which it holds.
    explicit AgentsService(typename Types::Plugin& owner) noexcept : plugin(owner) {}

    // Takes the engine, whose worlds hold the trees, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] bool walkTo(std::uint64_t tree, std::uint64_t node, Point point) override {
        const Agent agent = find(tree, node);
        return core::ContractError::asInvalidResult([&agent, point] { return agent.walkTo(point); });
    }

    void steer(std::uint64_t tree, std::uint64_t node, Point velocity) override {
        const Agent agent = find(tree, node);
        core::ContractError::asInvalidResult([&agent, velocity] { agent.steer(velocity); });
    }

    void stop(std::uint64_t tree, std::uint64_t node) override {
        find(tree, node).stop();
    }

    [[nodiscard]] bool completeLink(std::uint64_t tree, std::uint64_t node) override {
        return find(tree, node).completeLink();
    }

    [[nodiscard]] Facts getFacts(std::uint64_t tree, std::uint64_t node) override {
        const Agent agent = find(tree, node);
        const std::optional<Point> target = agent.getTarget();
        const auto id = agent.getId();
        return {
            .state = ContractTypes::template toEnum<typename Types::AgentState>(agent.getState()),
            .hasTarget = target.has_value(),
            .target = target.value_or(Point()),
            .velocity = agent.getVelocity(),
            .partial = agent.isPartial(),
            .joined = id.has_value(),
            .agent = id.value_or(0),
        };
    }

    void setFilter(std::uint64_t tree, std::uint64_t node, const AreaCosts& filter) override {
        const Agent agent = find(tree, node);
        core::ContractError::asInvalidResult([&agent, &filter] { agent.setFilter(ContractTypes::fromContract(filter)); });
    }

    [[nodiscard]] AreaCosts getFilter(std::uint64_t tree, std::uint64_t node) override {
        answeredFilter = find(tree, node).getFilter();
        return ContractTypes::toContract(answeredFilter);
    }

  private:
    // Returns the agent of a node, with the errors of `nodes::NodeKeys::requireComponent`.
    [[nodiscard]] Agent find(std::uint64_t tree, std::uint64_t node) const {
        return Agent(nodes::NodeKeys::requireComponent(*engine, tree, node, plugin.getAgentType()));
    }

    typename Types::Plugin& plugin;
    core::Engine* engine = nullptr;

    // The filter that the last `getFilter` answered with, whose costs the answer looks at.
    typename Types::Filter answeredFilter;
};

} // namespace haylen::navigation
