// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `5509b8422ef917e5c7eea16c26095e051cf7279b40d4d8d728b36d876d701ed4`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/xr/TrackingProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.xr.Tracking`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeXrTracking final : public haylen::xr::TrackingProvider {
  public:
    struct Answers {
        std::function<void(const haylen::xr::TrackingClient::Hand& hand, std::span<const HaylenXrTrackingJoint> joints)> setHand;
        std::function<void(haylen::xr::SessionClient::Handedness handedness)> removeHand;
        std::function<void(const haylen::xr::TrackingClient::Plane& plane, std::span<const HaylenVec2> polygon)> setPlane;
        std::function<void(std::uint64_t id)> removePlane;
        std::function<void(const haylen::xr::TrackingClient::SceneMesh& mesh, std::span<const HaylenVec3> vertices, std::span<const uint32_t> indices)> setMesh;
        std::function<void(std::uint64_t id)> removeMesh;
        std::function<void(const haylen::xr::TrackingClient::Anchor& anchor)> setAnchor;
        std::function<void(std::uint64_t id)> removeAnchor;
        std::function<void(std::uint64_t test, std::span<const HaylenXrTrackingHit> hits)> setHits;
        std::function<void(const haylen::xr::TrackingClient::CameraImage& image, const haylen::gpu::PlatformFrame& frame, double timestamp, HaylenCallback released)> setCamera;
        std::function<void(const haylen::xr::TrackingClient::CameraImage& image, const haylen::xr::TrackingClient::CameraPixels& pixels)> setCameraPixels;
        std::function<void(std::uint32_t view)> removeCamera;
        std::function<void(const haylen::xr::TrackingClient::Light& light, std::span<const HaylenVec3> harmonics)> setLight;
        std::function<void()> removeLight;
        std::function<void(const haylen::xr::TrackingClient::Depth& depth)> setDepth;
        std::function<void(std::uint32_t view)> removeDepth;
        std::function<void(std::span<const HaylenXrTrackingBodyJoint> joints)> setBody;
        std::function<void()> removeBody;
        std::function<void(const haylen::xr::TrackingClient::Face& face, std::span<const float> weights)> setFace;
        std::function<void()> removeFace;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void setHand(const haylen::xr::TrackingClient::Hand& hand, std::span<const HaylenXrTrackingJoint> joints) override {
        calls.emplace_back("setHand");
        if (answers.setHand) {
            answers.setHand(hand, joints);
        }
    }

    void removeHand(haylen::xr::SessionClient::Handedness handedness) noexcept override {
        calls.emplace_back("removeHand");
        if (answers.removeHand) {
            answers.removeHand(handedness);
        }
    }

    void setPlane(const haylen::xr::TrackingClient::Plane& plane, std::span<const HaylenVec2> polygon) override {
        calls.emplace_back("setPlane");
        if (answers.setPlane) {
            answers.setPlane(plane, polygon);
        }
    }

    void removePlane(std::uint64_t id) override {
        calls.emplace_back("removePlane");
        if (answers.removePlane) {
            answers.removePlane(id);
        }
    }

    void setMesh(const haylen::xr::TrackingClient::SceneMesh& mesh, std::span<const HaylenVec3> vertices, std::span<const uint32_t> indices) override {
        calls.emplace_back("setMesh");
        if (answers.setMesh) {
            answers.setMesh(mesh, vertices, indices);
        }
    }

    void removeMesh(std::uint64_t id) override {
        calls.emplace_back("removeMesh");
        if (answers.removeMesh) {
            answers.removeMesh(id);
        }
    }

    void setAnchor(const haylen::xr::TrackingClient::Anchor& anchor) override {
        calls.emplace_back("setAnchor");
        if (answers.setAnchor) {
            answers.setAnchor(anchor);
        }
    }

    void removeAnchor(std::uint64_t id) override {
        calls.emplace_back("removeAnchor");
        if (answers.removeAnchor) {
            answers.removeAnchor(id);
        }
    }

    void setHits(std::uint64_t test, std::span<const HaylenXrTrackingHit> hits) override {
        calls.emplace_back("setHits");
        if (answers.setHits) {
            answers.setHits(test, hits);
        }
    }

    void setCamera(const haylen::xr::TrackingClient::CameraImage& image, const haylen::gpu::PlatformFrame& frame, double timestamp, HaylenCallback released) override {
        calls.emplace_back("setCamera");
        if (answers.setCamera) {
            answers.setCamera(image, frame, timestamp, released);
            return;
        }
        haylen::core::ContractCallback(released).release();
    }

    void setCameraPixels(const haylen::xr::TrackingClient::CameraImage& image, const haylen::xr::TrackingClient::CameraPixels& pixels) override {
        calls.emplace_back("setCameraPixels");
        if (answers.setCameraPixels) {
            answers.setCameraPixels(image, pixels);
        }
    }

    void removeCamera(std::uint32_t view) override {
        calls.emplace_back("removeCamera");
        if (answers.removeCamera) {
            answers.removeCamera(view);
        }
    }

    void setLight(const haylen::xr::TrackingClient::Light& light, std::span<const HaylenVec3> harmonics) override {
        calls.emplace_back("setLight");
        if (answers.setLight) {
            answers.setLight(light, harmonics);
        }
    }

    void removeLight() override {
        calls.emplace_back("removeLight");
        if (answers.removeLight) {
            answers.removeLight();
        }
    }

    void setDepth(const haylen::xr::TrackingClient::Depth& depth) override {
        calls.emplace_back("setDepth");
        if (answers.setDepth) {
            answers.setDepth(depth);
        }
    }

    void removeDepth(std::uint32_t view) override {
        calls.emplace_back("removeDepth");
        if (answers.removeDepth) {
            answers.removeDepth(view);
        }
    }

    void setBody(std::span<const HaylenXrTrackingBodyJoint> joints) override {
        calls.emplace_back("setBody");
        if (answers.setBody) {
            answers.setBody(joints);
        }
    }

    void removeBody() noexcept override {
        calls.emplace_back("removeBody");
        if (answers.removeBody) {
            answers.removeBody();
        }
    }

    void setFace(const haylen::xr::TrackingClient::Face& face, std::span<const float> weights) override {
        calls.emplace_back("setFace");
        if (answers.setFace) {
            answers.setFace(face, weights);
        }
    }

    void removeFace() noexcept override {
        calls.emplace_back("removeFace");
        if (answers.removeFace) {
            answers.removeFace();
        }
    }
};

} // namespace haylen::test
