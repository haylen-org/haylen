#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/Crowd3DClient.hpp"
#include "haylen/3d/navigation/CrowdBackend3D.hpp"

namespace haylen::navigation3d {

// The part of a crowd that a backend of a plugin made, which reaches it through `haylen.navigation3d.Crowd3D` and lets it go as it ends.
class ContractCrowd3D final : public CrowdBackend3D {
  public:
    explicit ContractCrowd3D(Crowd3DClient crowd) noexcept : client(crowd) {}
    ~ContractCrowd3D() override;

    ContractCrowd3D(const ContractCrowd3D&) = delete;
    ContractCrowd3D& operator=(const ContractCrowd3D&) = delete;

    [[nodiscard]] std::size_t addFilter(const NavQueryFilter3D& filter) override;
    void setFilter(std::size_t index, const NavQueryFilter3D& filter) override;

    [[nodiscard]] Crowd3D::AgentId addAgent(const Crowd3D::AgentOptions& options) override;
    void setAgent(Crowd3D::AgentId id, const Crowd3D::AgentOptions& options) override;
    bool removeAgent(Crowd3D::AgentId id) override;
    [[nodiscard]] bool hasAgent(Crowd3D::AgentId id) const noexcept override;
    [[nodiscard]] const std::vector<Crowd3D::AgentId>& getAgents() const noexcept override;

    bool setTarget(Crowd3D::AgentId id, math::Vec3 target) override;
    void setVelocity(Crowd3D::AgentId id, math::Vec3 velocity) override;
    void clearTarget(Crowd3D::AgentId id) override;
    bool setPosition(Crowd3D::AgentId id, math::Vec3 position) override;
    bool completeLink(Crowd3D::AgentId id) override;
    void step(float deltaSeconds, core::JobSystem* jobs) override;

    [[nodiscard]] math::Vec3 getPosition(Crowd3D::AgentId id) const override;
    [[nodiscard]] math::Vec3 getVelocity(Crowd3D::AgentId id) const override;
    [[nodiscard]] Crowd3D::AgentState getState(Crowd3D::AgentId id) const override;
    [[nodiscard]] bool isPartial(Crowd3D::AgentId id) const override;
    [[nodiscard]] std::optional<math::Vec3> getTarget(Crowd3D::AgentId id) const override;

    void readPositions(std::span<float> values) const override;
    void readVelocities(std::span<float> values) const override;

    [[nodiscard]] const std::vector<Crowd3D::LinkEntry>& getLinkEntries() const noexcept override;
    void debugDraw(const debug::DebugDrawClient& target) const override;

  private:
    // Reads the agents with their motion again, in the order of the crowd of the plugin, into storage that every read reuses.
    void readMotions() const noexcept;

    Crowd3DClient client;
    mutable std::vector<Crowd3DClient::AgentMotion> motions;
    mutable std::vector<Crowd3D::AgentId> agents;
    mutable std::vector<Crowd3DClient::LinkEntry> crossingEntries;
    mutable std::vector<Crowd3D::LinkEntry> linkEntries;
};

} // namespace haylen::navigation3d
