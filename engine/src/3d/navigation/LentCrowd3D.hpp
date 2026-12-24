#pragma once

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/Crowd3DProvider.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::navigation3d {

// A crowd of the engine lent through `haylen.navigation3d.Crowd3D`, such as a crowd of the app that a plugin sends its own agents into or a crowd of the built-in backend that a backend of a plugin wraps. It checks every value of the plugin as the crowds of scripts do, steps on the job system of the engine, and shares the crowd until its holder releases it.
class LentCrowd3D final : public Crowd3DProvider {
  public:
    // Lends the crowd and returns the object that its holder releases once.
    [[nodiscard]] static Crowd3DClient lend(std::shared_ptr<Crowd3D> crowd, core::JobSystem* jobs);

    // Returns the crowd behind a lent object, or null for one of another implementation, such as a crowd that a backend of a plugin made itself.
    [[nodiscard]] static std::shared_ptr<Crowd3D> find(Crowd3DClient object) noexcept;

    [[nodiscard]] std::uint32_t addFilter(const AreaCosts3D& filter) override;
    void setFilter(std::uint32_t index, const AreaCosts3D& filter) override;
    [[nodiscard]] std::uint32_t addAgent(const Crowd3DClient::Agent& agent) override;
    void setAgent(std::uint32_t agent, const Crowd3DClient::Agent& values) override;
    [[nodiscard]] bool removeAgent(std::uint32_t agent) override;
    [[nodiscard]] bool hasAgent(std::uint32_t agent) noexcept override;
    void readAgents(HaylenSink agents) noexcept override;
    [[nodiscard]] bool setTarget(std::uint32_t agent, math::Vec3 target) override;
    void setVelocity(std::uint32_t agent, math::Vec3 velocity) override;
    void clearTarget(std::uint32_t agent) override;
    [[nodiscard]] bool setPosition(std::uint32_t agent, math::Vec3 position) override;
    [[nodiscard]] bool completeLink(std::uint32_t agent) override;
    void step(float deltaSeconds) override;
    [[nodiscard]] Crowd3DClient::AgentFacts getAgent(std::uint32_t agent) override;
    void readLinkEntries(HaylenSink entries) noexcept override;
    void drawDebug(debug::DebugDrawClient target) override;
    void release() noexcept override;

  private:
    LentCrowd3D(std::shared_ptr<Crowd3D> lent, core::JobSystem* jobSystem) noexcept : Crowd3DProvider(this), crowd(std::move(lent)), jobs(jobSystem) {}

    std::shared_ptr<Crowd3D> crowd;
    core::JobSystem* jobs;
    std::vector<Crowd3DClient::AgentMotion> motions;
    std::vector<Crowd3D::LinkEntry> linkEntries;
};

} // namespace haylen::navigation3d
