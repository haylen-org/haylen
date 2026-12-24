#pragma once

#include <openxr/openxr.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/openxr/Binding.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/NativeHandles.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/SessionProvider.hpp"
#include "haylen/xr/TrackingClient.hpp"
#include "runtime/openxr/Actions.hpp"
#include "runtime/openxr/Anchors.hpp"
#include "runtime/openxr/Body.hpp"
#include "runtime/openxr/Container.hpp"
#include "runtime/openxr/Face.hpp"
#include "runtime/openxr/Foveation.hpp"
#include "runtime/openxr/Handle.hpp"
#include "runtime/openxr/Hands.hpp"
#include "runtime/openxr/Instance.hpp"
#include "runtime/openxr/Layers.hpp"
#include "runtime/openxr/Models.hpp"

namespace haylen::platform::openxr {

class Runtime;

// A session of OpenXR on the GPU device of the app, with the stereo views of the headset. On a device that draws passes of two views, the two eyes draw into the two layers of the images of one swapchain when the runtime recommends the same size for both, and otherwise each eye draws into the images of a swapchain of its own, at the size that the runtime recommends, whose share that the scale of the views asks for the projection layer of the frame shows. The runtime paces the frames through `xrWaitFrame` in `beginFrame`, and the frame of the engine ends the frame of the runtime once the engine submitted what it drew. It reads the controllers through the actions of the engine, the hands through `XR_EXT_hand_tracking` where the app or an extension asks for the feature `handTracking`, the bounds of the space `stage` and the refresh rates of the display through `XR_FB_display_refresh_rate`. It composes the layers of the app through `Layers`, keeps the anchors of the app through `Anchors` and foveates the views through `Foveation` where the runtime offers their extensions, and answers `unsupported` where it does not, so the engine draws the layers into the views and keeps the anchors itself. The session of an app that the system started as a panel shows through a spatial container of its own instead, through `Container`, whose views the frames locate and whose layers they show.
class Session final : public haylen::xr::SessionProvider {
  public:
    // What the session starts with: the instance and the system of the runtime, the binding of the graphics API of the device, the objects of the device and whether the system started the app as a panel, so the session shows through a spatial container.
    struct Start {
        const Instance& instance;
        XrSystemId system = XR_NULL_SYSTEM_ID;
        gpu::openxr::Binding& binding;
        gpu::NativeHandles handles;
        bool panel = false;
        // Whether the device draws into images with the foveation that the runtime gives them.
        bool foveatedImages = false;
        // Whether the device draws passes of two views, so both eyes share the layers of one swapchain.
        bool multiview = false;
    };

    // The features that a session of OpenXR may grant besides the spaces, whose names are features too.
    static constexpr std::string_view kHandTracking = "handTracking";
    static constexpr std::string_view kBodyTracking = "bodyTracking";
    static constexpr std::string_view kFaceTracking = "faceTracking";

    // Starts the session and its swapchains, actions, hands, body and face. Throws `core::ContractError` with `unsupported` for a required feature or a space that the headset does not have, and `std::runtime_error` with a sentence for a runtime that refuses the session.
    Session(Runtime& owner, const Start& start, const haylen::xr::RuntimeClient::Request& request, core::ContractCallback callback, haylen::xr::TrackingClient published);

    [[nodiscard]] XrSession getHandle() const noexcept {
        return session.get();
    }

    // Follows a state that the runtime reports for the session.
    void changeState(XrSessionState value) noexcept;

    // Ends the session for the engine once the runtime is about to lose it.
    void lose() noexcept;

    // Reads the bounds of the space `stage` again and tells the engine, as the runtime reports a change of that space.
    void changeBounds() noexcept;

    // Reads which controllers the person holds again, as the runtime reports.
    void changeProfiles() noexcept;

    // Lists the models of the controllers again at the next frame, as the runtime reports.
    void changeModels() noexcept;

    // The spatial container of a session of an app that started as a panel, or a null handle.
    [[nodiscard]] XrSpatialContainerEXT getContainer() const noexcept {
        return container ? container->get() : XR_NULL_HANDLE;
    }

    // Follows the container as the runtime shows or hides it, which starts the frames of the session once it shows and ends the session once it hid at the request of the app.
    void changeVisible(bool visible) noexcept;

    // Follows the container as the person reaches it with their input, as the focus of a session.
    void changeInteractable(bool interactable) noexcept;

    // Ends the session once the runtime closed its container, such as when the person closes the immersive view.
    void closeContainer() noexcept;

    // Ends the session once the runtime refused to show its container immersive.
    void refuseContainer() noexcept;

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
        return static_cast<std::uint32_t>(bounds.size());
    }

    [[nodiscard]] haylen::math::Vec2 getBoundsPoint(std::uint32_t index) override;
    [[nodiscard]] std::uint32_t getInputCount() noexcept override;
    [[nodiscard]] haylen::xr::SessionClient::InputSource getInputSource(std::uint32_t index) override;
    [[nodiscard]] std::string_view getInputProfile(std::uint32_t index) override;
    void pulse(std::uint64_t input, float strength, float seconds) override;
    void requestModels(std::span<const HaylenString> extensions) override;
    [[nodiscard]] std::uint32_t getModelCount() noexcept override;
    [[nodiscard]] haylen::xr::SessionClient::Model getModel(std::uint32_t index) override;
    [[nodiscard]] std::span<const std::byte> getModelData(std::uint64_t model) override;
    [[nodiscard]] std::string_view getModelNodeName(std::uint64_t model, std::uint32_t node) override;
    [[nodiscard]] haylen::xr::SessionClient::ModelNode getModelNode(std::uint64_t model, std::uint32_t node) override;
    [[nodiscard]] std::uint32_t getActionCount() noexcept override;
    [[nodiscard]] std::string_view getActionName(std::uint32_t index) override;
    [[nodiscard]] haylen::xr::SessionClient::ActionState getActionState(std::uint32_t index) override;

    [[nodiscard]] std::uint32_t getFeatureCount() noexcept override {
        return static_cast<std::uint32_t>(features.size());
    }

    [[nodiscard]] std::string_view getFeature(std::uint32_t index) override;

    [[nodiscard]] std::uint32_t getBlendModeCount() noexcept override {
        return static_cast<std::uint32_t>(blendModes.size());
    }

    [[nodiscard]] haylen::xr::SessionClient::BlendMode getOfferedBlendMode(std::uint32_t index) override;
    [[nodiscard]] haylen::xr::SessionClient::BlendMode getBlendMode() noexcept override;
    void setBlendMode(haylen::xr::SessionClient::BlendMode mode) override;
    [[nodiscard]] std::uint64_t addAnchor(const haylen::xr::SessionClient::Pose& pose) override;
    void removeAnchor(std::uint64_t anchor) override;
    [[nodiscard]] std::uint64_t addHitTest(const haylen::xr::SessionClient::HitTest& test) override;
    void removeHitTest(std::uint64_t test) override;
    [[nodiscard]] std::uint64_t getNative(std::string_view name) override;
    void endFrame() override;

    [[nodiscard]] std::uint32_t getFrameRateCount() noexcept override {
        return static_cast<std::uint32_t>(frameRates.size());
    }

    [[nodiscard]] float getOfferedFrameRate(std::uint32_t index) override;
    [[nodiscard]] float getFrameRate() noexcept override;
    void requestFrameRate(float rate) override;
    void requestViewScale(float scale) override;

    [[nodiscard]] float getFoveation() noexcept override {
        return foveation ? foveation->getLevel() : 0.0F;
    }

    void setFoveation(float level) override;
    void setDepthRange(float nearPlane, float farPlane) noexcept override;
    void close() noexcept override;
    void release() noexcept override;

  private:
    // A swapchain of the views, with its images as the handles that the device draws into, the layers of each image and the image that the frame holds.
    struct Chain {
        Handle<XrSwapchain, &xrDestroySwapchain> swapchain;
        std::vector<std::uint64_t> images;
        // The maps of density of the images, where the swapchain is foveated through them.
        std::vector<std::uint64_t> foveations;
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        std::uint32_t layers = 1;
        std::uint32_t acquired = 0;
        bool held = false;
    };

    // Where a view draws: its swapchain and the layer of its images.
    struct Place {
        std::size_t chain = 0;
        std::uint32_t layer = 0;
    };

    static constexpr std::size_t kSpaces = core::EnumNames<haylen::xr::SessionClient::Space>::kNames.size();

    // The formats that the views draw in, the first one that the runtime offers.
    static constexpr std::array<gpu::Device::PixelFormat, 2> kFormats{gpu::Device::PixelFormat::Rgba8Srgb, gpu::Device::PixelFormat::Rgba16Float};

    [[nodiscard]] std::uint32_t readMaxLayers() const;
    void readSpaces();
    void grantFeatures(const haylen::xr::RuntimeClient::Request& request);
    [[nodiscard]] bool grants(std::string_view name) const;
    [[nodiscard]] bool tracksHands() const;
    [[nodiscard]] bool hasFeature(std::string_view name) const noexcept;

    // Starts what follows the person for a feature that the session granted, or nothing for another. A runtime that refuses it, such as for an app without the permission that it needs, takes an optional feature out of the session with a line in the log, and throws `core::ContractError` with `unsupported` for a required one.
    template <typename T> [[nodiscard]] std::unique_ptr<T> startTracker(std::string_view feature, const haylen::xr::RuntimeClient::Request& request) {
        if (!hasFeature(feature)) {
            return nullptr;
        }

        try {
            return T::make(instance, system, session.get());
        } catch (const std::runtime_error& error) {
            withdrawFeature(feature, request, error.what());
            return nullptr;
        }
    }

    void withdrawFeature(std::string_view feature, const haylen::xr::RuntimeClient::Request& request, std::string_view reason);

    // Takes out what the session follows of the person, such as when it stops running.
    void dropPerson() noexcept;
    void readBlendModes(haylen::xr::RuntimeClient::Mode mode);
    void makeSwapchains(bool densityMaps, bool multiview);
    void makeSwapchain(const XrViewConfigurationView& configuration, std::uint32_t arraySize, bool densityMaps);
    void readFrameRates();
    [[nodiscard]] XrSpace findSpace(haylen::xr::SessionClient::Space value);
    void begin();
    void finish();
    void stopContainer();
    void locateViews();
    void acquireImages();
    void releaseImages();
    void readBounds();
    void report(haylen::xr::SessionClient::State value) noexcept;
    void fail(std::string_view message) noexcept;
    void send(const haylen::xr::SessionClient::Event& event) noexcept;
    [[nodiscard]] std::uint32_t getScaled(std::uint32_t size) const noexcept;

    Runtime& runtime;
    const Instance& instance;
    XrSystemId system;
    gpu::openxr::Binding& binding;
    core::ContractCallback events;
    haylen::xr::TrackingClient tracking;
    haylen::xr::SessionClient::Space space;
    haylen::xr::SessionClient::State state = haylen::xr::SessionClient::State::Idle;
    Handle<XrSession, &xrDestroySession> session;
    std::vector<XrReferenceSpaceType> offeredSpaces;
    std::array<Handle<XrSpace, &xrDestroySpace>, kSpaces> spaces;
    std::array<std::array<haylen::xr::SessionClient::Location, kSpaces>, kSpaces> locations;
    std::vector<std::string> features;
    std::vector<XrEnvironmentBlendMode> blendModes;
    XrEnvironmentBlendMode blendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba8Srgb;
    std::vector<Chain> chains;
    std::vector<Place> places;
    std::vector<XrView> views;
    std::uint32_t viewCount = 0;
    float viewScale = 1.0F;
    XrFrameState frame{.type = XR_TYPE_FRAME_STATE, .next = nullptr, .predictedDisplayTime = 0, .predictedDisplayPeriod = 0, .shouldRender = XR_FALSE};
    bool frameOpen = false;
    bool rendering = false;
    bool running = false;
    bool shown = false;
    bool closing = false;
    std::vector<XrCompositionLayerProjectionView> projected;
    std::vector<const XrCompositionLayerBaseHeader*> frameLayers;
    std::vector<haylen::math::Vec2> bounds;
    std::vector<float> frameRates;
    PFN_xrGetDisplayRefreshRateFB getRefreshRate = nullptr;
    PFN_xrRequestDisplayRefreshRateFB requestRefreshRate = nullptr;
    std::unique_ptr<Actions> actions;
    std::unique_ptr<Hands> hands;
    std::unique_ptr<Body> trackedBody;
    std::unique_ptr<Face> trackedFace;
    std::unique_ptr<Models> models;
    std::unique_ptr<Layers> layers;
    std::unique_ptr<Anchors> anchors;
    std::unique_ptr<Foveation> foveation;
    std::unique_ptr<Container> container;
};

} // namespace haylen::platform::openxr
