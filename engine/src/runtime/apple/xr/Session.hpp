#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_VISION
#import <ARKit/ARKit.h>
#import <CompositorServices/CompositorServices.h>

#include <array>
#include <cstdint>
#include <optional>
#include <simd/simd.h>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/gpu/NativeHandles.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/SessionProvider.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::platform::apple::xr {

class API_AVAILABLE(visionos(26.0)) Runtime;

// A session of the runtime `compositorServices`, which shows the app in an immersive space of visionOS. The space opens as the session opens and hands the session the layer renderer of its compositor layer, whose frames the session paces in `beginFrame`: it waits for the moment of the frame that reads the input, takes the drawables of the frame, whose textures of the two eyes, and of the view of a capture of the space while one runs, the device of the app draws into, and places the views where world tracking of ARKit predicts the head when the frame shows. The frame of the engine presents the drawables once it committed what it drew, with the planes of the depth of its camera, by which the compositor reprojects them. The pinches and touches of the person reach the app as pointers that live while the person acts. The views keep the foveation of the compositor where the device has it, the anchors of the app are world anchors of ARKit, which the device keeps across runs of the app, and the space composes no layers, which the engine then draws into the views.
class API_AVAILABLE(visionos(26.0)) Session final : public haylen::xr::SessionProvider {
  public:
    // A pinch or a touch of the person, which the space reports in its coordinates.
    struct SpatialEvent {
        std::uint64_t id = 0;
        bool active = false;
        haylen::xr::SessionClient::Handedness handedness = haylen::xr::SessionClient::Handedness::None;
        std::optional<simd_float3> rayOrigin{};
        simd_float3 rayDirection{0.0F, 0.0F, -1.0F};
        std::optional<simd_float4x4> devicePose{};
    };

    Session(Runtime& owner, const haylen::xr::RuntimeClient::Request& request, core::ContractCallback callback, haylen::xr::TrackingClient published, gpu::NativeHandles handles);
    ~Session() override;

    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    [[nodiscard]] haylen::xr::RuntimeClient::Mode getMode() const noexcept {
        return mode;
    }

    // Starts drawing into the layer of the space, which the space hands over as it shows.
    void attach(cp_layer_renderer_t value);

    // Follows the state of the layer, which the runtime reads once every frame of the player finished, and ends the session once the space closed.
    void follow() noexcept;

    // Ends the session with the reason why its space did not open.
    void fail(std::string_view message) noexcept;

    void receive(const SpatialEvent& event);

    [[nodiscard]] haylen::xr::SessionClient::State getState() noexcept override {
        return state;
    }

    [[nodiscard]] haylen::xr::SessionClient::Frame beginFrame() override;
    [[nodiscard]] haylen::xr::SessionClient::View getView(std::uint32_t index) override;
    [[nodiscard]] haylen::xr::SessionClient::Target getTarget(std::uint32_t index) override;
    [[nodiscard]] std::uint64_t addLayer(const haylen::xr::SessionClient::LayerShape& shape) override;
    void updateLayer(std::uint64_t layer, const haylen::xr::SessionClient::LayerShape& shape) override;
    [[nodiscard]] haylen::xr::SessionClient::Target getLayerTarget(std::uint64_t layer, std::uint32_t face) override;
    void removeLayer(std::uint64_t layer) override;
    [[nodiscard]] haylen::xr::SessionClient::Location locate(haylen::xr::SessionClient::Space target, haylen::xr::SessionClient::Space base) override;

    [[nodiscard]] std::uint32_t getBoundsCount() noexcept override {
        return 0;
    }

    [[nodiscard]] haylen::math::Vec2 getBoundsPoint(std::uint32_t index) override;

    [[nodiscard]] std::uint32_t getInputCount() noexcept override {
        return static_cast<std::uint32_t>(inputs.size());
    }

    [[nodiscard]] haylen::xr::SessionClient::InputSource getInputSource(std::uint32_t index) override;
    [[nodiscard]] std::string_view getInputProfile(std::uint32_t index) override;
    void pulse(std::uint64_t input, float strength, float seconds) override;

    [[nodiscard]] std::uint32_t getFeatureCount() noexcept override {
        return static_cast<std::uint32_t>(features.size());
    }

    [[nodiscard]] std::string_view getFeature(std::uint32_t index) override;

    [[nodiscard]] std::uint32_t getBlendModeCount() noexcept override {
        return 1;
    }

    [[nodiscard]] haylen::xr::SessionClient::BlendMode getOfferedBlendMode(std::uint32_t index) override;
    [[nodiscard]] haylen::xr::SessionClient::BlendMode getBlendMode() noexcept override;
    void setBlendMode(haylen::xr::SessionClient::BlendMode value) override;
    [[nodiscard]] std::uint64_t addAnchor(const haylen::xr::SessionClient::Pose& pose) override;
    void removeAnchor(std::uint64_t anchor) override;
    [[nodiscard]] std::uint64_t addHitTest(const haylen::xr::SessionClient::HitTest& test) override;
    void removeHitTest(std::uint64_t test) override;
    [[nodiscard]] std::uint64_t getNative(std::string_view name) override;
    void endFrame() override;

    [[nodiscard]] std::uint32_t getFrameRateCount() noexcept override {
        return 0;
    }

    [[nodiscard]] float getOfferedFrameRate(std::uint32_t index) override;

    [[nodiscard]] float getFrameRate() noexcept override {
        return 0.0F;
    }

    void requestFrameRate(float rate) override;
    void requestViewScale(float scale) override;
    [[nodiscard]] float getFoveation() noexcept override;
    void setFoveation(float level) override;
    void setDepthRange(float nearPlane, float farPlane) noexcept override;
    void requestModels(std::span<const HaylenString> extensions) noexcept override;
    [[nodiscard]] std::uint32_t getModelCount() noexcept override;
    [[nodiscard]] haylen::xr::SessionClient::Model getModel(std::uint32_t index) override;
    [[nodiscard]] std::span<const std::byte> getModelData(std::uint64_t model) override;
    [[nodiscard]] std::string_view getModelNodeName(std::uint64_t model, std::uint32_t node) override;
    [[nodiscard]] haylen::xr::SessionClient::ModelNode getModelNode(std::uint64_t model, std::uint32_t node) override;
    [[nodiscard]] std::uint32_t getActionCount() noexcept override;
    [[nodiscard]] std::string_view getActionName(std::uint32_t index) override;
    [[nodiscard]] haylen::xr::SessionClient::ActionState getActionState(std::uint32_t index) override;
    void close() noexcept override;
    void release() noexcept override;

  private:
    // A pointer of a pinch or a touch, which stays one frame after the person let go, so the app hears its release.
    struct Input {
        SpatialEvent event;
        bool released = false;
    };

    // A world anchor of ARKit with the id that the engine knows it by, which an anchor that the device kept from an earlier run of the app gets as it arrives.
    struct Anchor {
        std::uint64_t id = 0;
        std::string persistentId;
        simd_float4x4 transform = matrix_identity_float4x4;
        bool tracked = false;
    };

    // What the session reads of a view of the drawable of the frame.
    struct View {
        simd_float4x4 pose{};
        haylen::math::Vec4 fov{};
        haylen::xr::SessionClient::Target target{};
    };

    // The spaces that a session of visionOS has: the floor under the person as the space opened, which the immersive space and ARKit share as their origin, the place of the head as the space opened and the head.
    static constexpr std::array<haylen::xr::SessionClient::Space, 4> kSpaces{haylen::xr::SessionClient::Space::Viewer, haylen::xr::SessionClient::Space::Local, haylen::xr::SessionClient::Space::LocalFloor, haylen::xr::SessionClient::Space::Unbounded};

    // The profile of the pointers of the person, which have no buttons but the pinch.
    static constexpr std::string_view kProfile = "generic-hand-select";

    void grantFeatures(const haylen::xr::RuntimeClient::Request& request);
    void startTracking();
    [[nodiscard]] bool readDevice();
    void readViews(cp_drawable_t current);
    [[nodiscard]] static haylen::math::Vec4 findFov(const simd_float4x4& projection) noexcept;
    [[nodiscard]] simd_float4x4 findSpace(haylen::xr::SessionClient::Space value) const;
    [[nodiscard]] haylen::xr::SessionClient::Pose toSessionPose(const simd_float4x4& pose) const;
    [[nodiscard]] static haylen::xr::SessionClient::Pose toPose(const simd_float4x4& pose) noexcept;
    [[nodiscard]] static simd_float4x4 aimAlong(simd_float3 origin, simd_float3 direction) noexcept;
    void followAnchors(ar_world_anchors_t changed, bool removed);
    void publishAnchors() const;
    void report(haylen::xr::SessionClient::State value) noexcept;
    void send(const haylen::xr::SessionClient::Event& event) noexcept;

    Runtime& runtime;
    core::ContractCallback events;
    haylen::xr::TrackingClient tracking;
    gpu::NativeHandles device;
    haylen::xr::RuntimeClient::Mode mode;
    haylen::xr::SessionClient::Space space;
    haylen::xr::SessionClient::State state = haylen::xr::SessionClient::State::Idle;
    std::vector<std::string> features;
    cp_layer_renderer_t renderer = nil;
    ar_session_t arSession = nil;
    ar_world_tracking_provider_t worldTracking = nil;
    ar_device_anchor_t deviceAnchor = nil;
    cp_frame_t frame = nil;
    std::vector<cp_drawable_t> drawables;
    double displayTime = 0.0;
    simd_float4x4 head = matrix_identity_float4x4;
    bool headTracked = false;
    std::optional<simd_float4x4> local;
    std::vector<View> views;
    std::vector<Input> inputs;
    std::vector<Anchor> anchors;
    std::uint64_t nextAnchor = 1;
    bool foveated = false;
    bool closing = false;
};

} // namespace haylen::platform::apple::xr
#endif
