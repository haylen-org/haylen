#pragma once

#include <cstdint>
#include <span>

#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"
#include "haylen/xr/TrackingProvider.hpp"

namespace haylen::xr {

class Session;

// The tracking that the runtime or one extension of a session publishes through, as the source of the session that it is, so the numbers of the planes, the meshes and the anchors of one source never meet those of another.
class TrackingSource final : public TrackingProvider {
  public:
    TrackingSource(Session& owner, std::uint32_t number) noexcept : session(owner), source(number) {}

    [[nodiscard]] std::uint32_t getSource() const noexcept {
        return source;
    }

    void setHand(const TrackingClient::Hand& hand, std::span<const HaylenXrTrackingJoint> joints) override;
    void removeHand(SessionClient::Handedness handedness) noexcept override;
    void setPlane(const TrackingClient::Plane& plane, std::span<const HaylenVec2> polygon) override;
    void removePlane(std::uint64_t id) override;
    void setMesh(const TrackingClient::SceneMesh& mesh, std::span<const HaylenVec3> vertices, std::span<const std::uint32_t> indices) override;
    void removeMesh(std::uint64_t id) override;
    void setAnchor(const TrackingClient::Anchor& anchor) override;
    void removeAnchor(std::uint64_t id) override;

  private:
    Session& session;
    std::uint32_t source;
};

} // namespace haylen::xr
