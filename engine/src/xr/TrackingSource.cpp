#include "xr/TrackingSource.hpp"

#include "haylen/xr/Session.hpp"

namespace haylen::xr {

void TrackingSource::setHand(const TrackingClient::Hand& hand, std::span<const HaylenXrTrackingJoint> joints) {
    session.trackHand(source, hand, joints);
}

void TrackingSource::removeHand(SessionClient::Handedness handedness) noexcept {
    session.loseHand(source, handedness);
}

void TrackingSource::setBody(std::span<const HaylenXrTrackingBodyJoint> joints) {
    session.trackBody(source, joints);
}

void TrackingSource::removeBody() noexcept {
    session.loseBody(source);
}

void TrackingSource::setFace(const TrackingClient::Face& face, std::span<const float> weights) {
    session.trackFace(source, face, weights);
}

void TrackingSource::removeFace() noexcept {
    session.loseFace(source);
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

void TrackingSource::setHits(std::uint64_t test, std::span<const HaylenXrTrackingHit> hits) {
    session.trackHits(source, test, hits);
}

void TrackingSource::setCamera(const TrackingClient::CameraImage& image, const gpu::PlatformFrame& frame, double timestamp, HaylenCallback released) {
    session.trackCamera(source, image, frame, timestamp, released);
}

void TrackingSource::setCameraPixels(const TrackingClient::CameraImage& image, const TrackingClient::CameraPixels& pixels) {
    session.trackCameraPixels(source, image, pixels);
}

void TrackingSource::removeCamera(std::uint32_t view) {
    session.loseCamera(source, view);
}

void TrackingSource::setLight(const TrackingClient::Light& light, std::span<const HaylenVec3> harmonics) {
    session.trackLight(source, light, harmonics);
}

void TrackingSource::removeLight() {
    session.loseLight(source);
}

void TrackingSource::setDepth(const TrackingClient::Depth& depth) {
    session.trackDepth(source, depth);
}

void TrackingSource::removeDepth(std::uint32_t view) {
    session.loseDepth(source, view);
}

} // namespace haylen::xr
