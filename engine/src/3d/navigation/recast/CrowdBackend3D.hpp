#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/navigation/CrowdBackend3D.hpp"

namespace haylen::navigation3d::recast {

struct CrowdState3D;
struct NavMeshState3D;

// The part of a crowd that the backend `recast` holds, which steers its agents along the corridors of Detour and keeps them clear of each other.
class CrowdBackend3D final : public navigation3d::CrowdBackend3D {
  public:
    CrowdBackend3D(std::shared_ptr<NavMeshState3D> mesh, const Crowd3D::Options& options);
    ~CrowdBackend3D() override;

    CrowdBackend3D(const CrowdBackend3D&) = delete;
    CrowdBackend3D& operator=(const CrowdBackend3D&) = delete;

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
    // A move over the mesh that ends within this of where it goes, in meters, got there.
    static constexpr float kReachedDistance = 0.01F;

    std::unique_ptr<CrowdState3D> state;
};

} // namespace haylen::navigation3d::recast
