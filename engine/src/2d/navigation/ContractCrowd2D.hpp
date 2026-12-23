#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/Crowd2DClient.hpp"
#include "haylen/2d/navigation/CrowdBackend2D.hpp"

namespace haylen::navigation2d {

// The part of a crowd that a backend of a plugin made, which reaches it through `haylen.navigation2d.Crowd2D` and lets it go as it ends.
class ContractCrowd2D final : public CrowdBackend2D {
  public:
    explicit ContractCrowd2D(Crowd2DClient crowd) noexcept : client(crowd) {}
    ~ContractCrowd2D() override;

    ContractCrowd2D(const ContractCrowd2D&) = delete;
    ContractCrowd2D& operator=(const ContractCrowd2D&) = delete;

    [[nodiscard]] std::size_t addFilter(const NavQueryFilter2D& filter) override;
    void setFilter(std::size_t index, const NavQueryFilter2D& filter) override;

    [[nodiscard]] Crowd2D::AgentId addAgent(const Crowd2D::AgentOptions& options) override;
    void setAgent(Crowd2D::AgentId id, const Crowd2D::AgentOptions& options) override;
    bool removeAgent(Crowd2D::AgentId id) override;
    [[nodiscard]] bool hasAgent(Crowd2D::AgentId id) const noexcept override;
    [[nodiscard]] const std::vector<Crowd2D::AgentId>& getAgents() const noexcept override;

    bool setTarget(Crowd2D::AgentId id, math::Vec2 target) override;
    void setVelocity(Crowd2D::AgentId id, math::Vec2 velocity) override;
    void clearTarget(Crowd2D::AgentId id) override;
    bool setPosition(Crowd2D::AgentId id, math::Vec2 position) override;
    bool completeLink(Crowd2D::AgentId id) override;
    void step(float deltaSeconds, core::JobSystem* jobs) override;

    [[nodiscard]] math::Vec2 getPosition(Crowd2D::AgentId id) const override;
    [[nodiscard]] math::Vec2 getVelocity(Crowd2D::AgentId id) const override;
    [[nodiscard]] Crowd2D::AgentState getState(Crowd2D::AgentId id) const override;
    [[nodiscard]] bool isPartial(Crowd2D::AgentId id) const override;
    [[nodiscard]] std::optional<math::Vec2> getTarget(Crowd2D::AgentId id) const override;

    void readPositions(std::span<float> values) const override;
    void readVelocities(std::span<float> values) const override;

    [[nodiscard]] const std::vector<Crowd2D::LinkEntry>& getLinkEntries() const noexcept override;
    void debugDraw(const debug::DebugDrawClient& target) const override;

  private:
    // Reads the agents with their motion again, in the order of the crowd of the plugin, into storage that every read reuses.
    void readMotions() const noexcept;

    Crowd2DClient client;
    mutable std::vector<Crowd2DClient::AgentMotion> motions;
    mutable std::vector<Crowd2D::AgentId> agents;
    mutable std::vector<Crowd2DClient::LinkEntry> crossingEntries;
    mutable std::vector<Crowd2D::LinkEntry> linkEntries;
};

} // namespace haylen::navigation2d
