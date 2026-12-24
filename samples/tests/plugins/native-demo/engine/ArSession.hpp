#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenXr.h>
#include <haylen/core/ContractCallback.hpp>

#include "ArPose.hpp"
#include "ArRoom.hpp"

namespace native_demo_plugin {

class ArRuntime;

// A session of augmented reality of the runtime of the demo, which shows the room of `ArRoom` through the camera of a phone that a person holds still at the height of their eyes, with the sway of their hands. In every frame it publishes the image of its camera, the depth of the room, the light of the room, the planes of its floor, its walls and its sideboard and the hits of the hit tests of the app through the `Tracking` of the session. It has one view, which the engine draws into the window, as a phone does.
class ArSession final {
  public:
    // The features that the session enables where the app or an extension asks for them.
    static constexpr std::array<std::string_view, 5> kFeatures{"hitTest", "planeDetection", "lightEstimation", "depthSensing", "cameraAccess"};

    ArSession(ArRuntime& owner, haylen::core::ContractCallback reports, HaylenObject published, std::uint32_t frame, std::vector<std::string_view> enabled);
    ArSession(const ArSession&) = delete;
    ArSession& operator=(const ArSession&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&kTable, this};
    }

    // Moves the session through its states, one in each frame, and its clock while it runs.
    void update(double delta);

  private:
    struct HitTest {
        std::uint64_t id = 0;
        std::uint32_t space = 0;
        HaylenVec3 origin{};
        HaylenVec3 direction{};
        std::uint32_t kinds = 0;
    };

    // The tangents of the angles of the edges of the view, which looks along the negative `z` axis.
    struct Lens {
        float left = 0.0F;
        float right = 0.0F;
        float top = 0.0F;
        float bottom = 0.0F;
    };

    static constexpr float kEyeHeight = 1.35F;
    static constexpr float kStartZ = 0.25F;
    static constexpr float kVerticalTangent = 0.577F;
    static constexpr std::uint32_t kCameraRows = 180;
    static constexpr std::uint32_t kDepthRows = 45;
    static constexpr std::uint32_t kMostColumns = 480;
    static constexpr std::size_t kMostHitTests = 64;

    [[nodiscard]] bool isRunning() const noexcept;
    void report(std::uint32_t value);
    [[nodiscard]] ArPose getSpace(std::uint32_t space) const noexcept;
    [[nodiscard]] Lens getLens() const noexcept;
    [[nodiscard]] ArRoom::Light getRoomLight() const noexcept;
    [[nodiscard]] HaylenVec3 getRay(const Lens& lens, float x, float y) const noexcept;

    HaylenResult begin(HaylenXrSessionFrame& result, HaylenError* error);
    HaylenResult track(const HaylenXrSessionHitTest& test, std::uint64_t& result, HaylenError* error);
    HaylenResult publish(HaylenError* error);
    HaylenResult publishPlanes(HaylenError* error);
    HaylenResult publishLight(const ArRoom::Light& light, HaylenError* error) const;
    HaylenResult publishHits(HaylenError* error);
    HaylenResult publishCamera(const ArRoom::Light& light, HaylenError* error);
    HaylenResult publishDepth(HaylenError* error);

    static std::uint32_t getState(void* self) noexcept;
    static HaylenResult beginFrame(void* self, HaylenXrSessionFrame* result, HaylenError* error) noexcept;
    static HaylenResult getView(void* self, std::uint32_t index, HaylenXrSessionView* result, HaylenError* error) noexcept;
    static HaylenResult getTarget(void* self, std::uint32_t index, HaylenXrSessionTarget* result, HaylenError* error) noexcept;
    static HaylenResult addLayer(void* self, const HaylenXrSessionLayerShape* shape, std::uint64_t* result, HaylenError* error) noexcept;
    static HaylenResult updateLayer(void* self, std::uint64_t layer, const HaylenXrSessionLayerShape* shape, HaylenError* error) noexcept;
    static HaylenResult getLayerTarget(void* self, std::uint64_t layer, std::uint32_t face, HaylenXrSessionTarget* result, HaylenError* error) noexcept;
    static HaylenResult removeLayer(void* self, std::uint64_t layer, HaylenError* error) noexcept;
    static HaylenResult locate(void* self, std::uint32_t space, std::uint32_t base, HaylenXrSessionLocation* result, HaylenError* error) noexcept;
    static std::uint32_t getBoundsCount(void* self) noexcept;
    static HaylenResult getBoundsPoint(void* self, std::uint32_t index, HaylenVec2* result, HaylenError* error) noexcept;
    static std::uint32_t getInputCount(void* self) noexcept;
    static HaylenResult getInputSource(void* self, std::uint32_t index, HaylenXrSessionInputSource* result, HaylenError* error) noexcept;
    static HaylenResult getInputProfile(void* self, std::uint32_t index, HaylenString* result, HaylenError* error) noexcept;
    static HaylenResult pulse(void* self, std::uint64_t input, float strength, float seconds, HaylenError* error) noexcept;
    static HaylenResult requestModels(void* self, const HaylenString* extensions, std::size_t extensionsCount, HaylenError* error) noexcept;
    static std::uint32_t getModelCount(void* self) noexcept;
    static HaylenResult getModel(void* self, std::uint32_t index, HaylenXrSessionModel* result, HaylenError* error) noexcept;
    static HaylenResult getModelData(void* self, std::uint64_t model, HaylenBytes* result, HaylenError* error) noexcept;
    static HaylenResult getModelNodeName(void* self, std::uint64_t model, std::uint32_t node, HaylenString* result, HaylenError* error) noexcept;
    static HaylenResult getModelNode(void* self, std::uint64_t model, std::uint32_t node, HaylenXrSessionModelNode* result, HaylenError* error) noexcept;
    static std::uint32_t getActionCount(void* self) noexcept;
    static HaylenResult getActionName(void* self, std::uint32_t index, HaylenString* result, HaylenError* error) noexcept;
    static HaylenResult getActionState(void* self, std::uint32_t index, HaylenXrSessionActionState* result, HaylenError* error) noexcept;
    static std::uint32_t getFeatureCount(void* self) noexcept;
    static HaylenResult getFeature(void* self, std::uint32_t index, HaylenString* result, HaylenError* error) noexcept;
    static std::uint32_t getBlendModeCount(void* self) noexcept;
    static HaylenResult getOfferedBlendMode(void* self, std::uint32_t index, std::uint32_t* result, HaylenError* error) noexcept;
    static std::uint32_t getBlendMode(void* self) noexcept;
    static HaylenResult setBlendMode(void* self, std::uint32_t mode, HaylenError* error) noexcept;
    static HaylenResult addAnchor(void* self, const HaylenXrSessionPose* pose, std::uint64_t* result, HaylenError* error) noexcept;
    static HaylenResult removeAnchor(void* self, std::uint64_t anchor, HaylenError* error) noexcept;
    static HaylenResult addHitTest(void* self, const HaylenXrSessionHitTest* test, std::uint64_t* result, HaylenError* error) noexcept;
    static HaylenResult removeHitTest(void* self, std::uint64_t test, HaylenError* error) noexcept;
    static HaylenResult getNative(void* self, HaylenString name, std::uint64_t* result, HaylenError* error) noexcept;
    static HaylenResult endFrame(void* self, HaylenError* error) noexcept;
    static std::uint32_t getFrameRateCount(void* self) noexcept;
    static HaylenResult getOfferedFrameRate(void* self, std::uint32_t index, float* result, HaylenError* error) noexcept;
    static float getFrameRate(void* self) noexcept;
    static HaylenResult requestFrameRate(void* self, float rate, HaylenError* error) noexcept;
    static HaylenResult requestViewScale(void* self, float scale, HaylenError* error) noexcept;
    static float getFoveation(void* self) noexcept;
    static HaylenResult setFoveation(void* self, float level, HaylenError* error) noexcept;
    static void setDepthRange(void* self, float nearPlane, float farPlane) noexcept;
    static void close(void* self) noexcept;
    static void release(void* self) noexcept;

    static const HaylenXrSessionTable kTable;

    ArRuntime& runtime;
    haylen::core::ContractCallback events;
    HaylenObject tracking;
    std::uint32_t sessionSpace;
    std::vector<std::string_view> features;
    std::uint32_t state = HAYLEN_XR_SESSION_STATE_IDLE;
    bool closing = false;
    bool planesPublished = false;
    double clock = 0.0;
    ArPose viewer;
    std::vector<HitTest> hitTests;
    std::uint64_t nextHitTest = 1;
    std::vector<HaylenXrTrackingHit> hits;
    std::vector<std::uint8_t> pixels;
    std::vector<float> depth;
};

} // namespace native_demo_plugin
