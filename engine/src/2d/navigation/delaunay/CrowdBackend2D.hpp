#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/navigation/CrowdBackend2D.hpp"

namespace haylen::navigation2d::delaunay {

struct CrowdState2D;
struct NavMeshState2D;

// The part of a crowd that the backend `delaunay` holds, which steers its agents along their paths through the triangles and keeps them clear of each other with reciprocal avoidance.
class CrowdBackend2D final : public navigation2d::CrowdBackend2D {
  public:
    CrowdBackend2D(std::shared_ptr<NavMeshState2D> mesh, const Crowd2D::Options& options);
    ~CrowdBackend2D() override;

    CrowdBackend2D(const CrowdBackend2D&) = delete;
    CrowdBackend2D& operator=(const CrowdBackend2D&) = delete;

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
    std::unique_ptr<CrowdState2D> state;
};

} // namespace haylen::navigation2d::delaunay
