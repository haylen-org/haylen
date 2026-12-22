#include "xr/TrackingSource.hpp"

#include "haylen/xr/Session.hpp"

namespace haylen::xr {

void TrackingSource::setHand(const TrackingClient::Hand& hand, std::span<const HaylenXrTrackingJoint> joints) {
    session.trackHand(source, hand, joints);
}

void TrackingSource::removeHand(SessionClient::Handedness handedness) noexcept {
    session.loseHand(source, handedness);
}

void TrackingSource::setPlane(const TrackingClient::Plane& plane, std::span<const HaylenVec2> polygon) {
    session.trackPlane(source, plane, polygon);
}

void TrackingSource::removePlane(std::uint64_t id) {
    session.losePlane(source, id);
}

void TrackingSource::setMesh(const TrackingClient::SceneMesh& mesh, std::span<const HaylenVec3> vertices, std::span<const std::uint32_t> indices) {
    session.trackMesh(source, mesh, vertices, indices);
}

void TrackingSource::removeMesh(std::uint64_t id) {
    session.loseMesh(source, id);
}

void TrackingSource::setAnchor(const TrackingClient::Anchor& anchor) {
    session.trackAnchor(source, anchor);
}

void TrackingSource::removeAnchor(std::uint64_t id) {
    session.loseAnchor(source, id);
}

} // namespace haylen::xr
