// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `96cd311ad0d4e1ccc0034e8092d1d80d3996f539a3059ac4132d3a8fc2b20308`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenXr.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::xr {

// The client of the interface `haylen.xr.Session`, which calls the table of its provider. A session of XR that a runtime opened, which reports its states through the callback that `open` took, on the frame thread. While the session runs, the platform plays the frames of the engine at the pace of the runtime, and in every frame the engine reads the frame of the runtime with `beginFrame` before the app updates, the views of that frame with `getView` and the places of its spaces with `locate`, all at the moment that the frame shows, and hands the frame back with `endFrame` once it drew. The one who opened it lets it go once with `release`, which ends the session without reporting anything more, and no call reaches it after that.
class SessionClient final {
  public:
    // What a ray of a hit test meets in the world around the person.
    enum class HitKind : std::uint32_t {
        Plane,
        Point,
        Mesh,
        Depth,
        Surface,
    };

    // Where the session is in its life.
    enum class State : std::uint32_t {
        Idle,
        Ready,
        Running,
        Visible,
        Focused,
        Stopping,
        Lost,
        Ended,
    };

    // A space of reference in meters, whose origin and axes the runtime tracks.
    enum class Space : std::uint32_t {
        Local,
        LocalFloor,
        Stage,
        Unbounded,
        Viewer,
    };

    // What happened to the session.
    enum class EventKind : std::uint32_t {
        StateChanged,
        Denied,
        Unsupported,
        Failed,
        BoundsChanged,
    };

    // What the image of a view is.
    enum class TargetKind : std::uint32_t {
        Window,
        Texture,
        Framebuffer,
        Cube,
    };

    // The shape that a composition layer shows its image on, which the runtime draws over the views of the session with the image sampled once, so text and pictures on it stay sharper than in the views.
    enum class LayerKind : std::uint32_t {
        Quad,
        Cylinder,
        Equirect,
        Cube,
    };

    // How the image of a composition layer gives the eyes what they see.
    enum class LayerLayout : std::uint32_t {
        Mono,
        SideBySide,
        TopAndBottom,
    };

    // The hand that holds a source of input.
    enum class Handedness : std::uint32_t {
        None,
        Left,
        Right,
    };

    // Where the ray that a source of input aims with comes from.
    enum class TargetRayMode : std::uint32_t {
        Gaze,
        TrackedPointer,
        Screen,
        TransientPointer,
    };

    // How the display of the device mixes the views with the world around the person.
    enum class BlendMode : std::uint32_t {
        Opaque,
        Additive,
        AlphaBlend,
    };

    // The pixels of the color of the image of a view.
    enum class ColorFormat : std::uint32_t {
        Rgba8,
        Rgba8Srgb,
        Bgra8,
        Rgba16Float,
    };

    // The pixels of the depth of the image of a view, which the runtime reads to reproject the frame.
    enum class DepthFormat : std::uint32_t {
        None,
        Depth16,
        Depth24Stencil8,
        Depth32Float,
        Depth32FloatStencil8,
    };

    // What happened to the session, which stays valid while the callback runs.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_XR_SESSION_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Session.Event";

        SessionClient::EventKind kind{};
        SessionClient::State state{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionEvent toC(const Event& value) noexcept {
            HaylenXrSessionEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.state = static_cast<std::uint32_t>(value.state);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenXrSessionEvent& value) noexcept {
            Event result;
            result.kind = static_cast<SessionClient::EventKind>(value.kind);
            result.state = static_cast<SessionClient::State>(value.state);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // A place and a turn in meters.
    struct Pose {
        static constexpr std::uint64_t kType = HAYLEN_XR_SESSION_POSE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Session.Pose";

        haylen::math::Vec3 position{};
        haylen::math::Quat orientation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionPose toC(const Pose& value) noexcept {
            HaylenXrSessionPose result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.orientation = haylen::core::ContractValues::toC(value.orientation);
            return result;
        }
        [[nodiscard]] static Pose fromC(const HaylenXrSessionPose& value) noexcept {
            Pose result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.orientation = haylen::core::ContractValues::fromC(value.orientation);
            result.next = value.header.next;
            return result;
        }
    };

    // A ray that the runtime casts into the world around the person in every frame from the moment that `addHitTest` took it, such as the middle of the screen of a phone where the app shows where a model lands.
    struct HitTest {
        static constexpr std::uint64_t kType = HAYLEN_XR_SESSION_HIT_TEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Session.HitTest";

        SessionClient::Space space{};
        haylen::math::Vec3 origin{};
        haylen::math::Vec3 direction{};
        std::uint32_t kinds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionHitTest toC(const HitTest& value) noexcept {
            HaylenXrSessionHitTest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.space = static_cast<std::uint32_t>(value.space);
            result.origin = haylen::core::ContractValues::toC(value.origin);
            result.direction = haylen::core::ContractValues::toC(value.direction);
            result.kinds = value.kinds;
            return result;
        }
        [[nodiscard]] static HitTest fromC(const HaylenXrSessionHitTest& value) noexcept {
            HitTest result;
            result.space = static_cast<SessionClient::Space>(value.space);
            result.origin = haylen::core::ContractValues::fromC(value.origin);
            result.direction = haylen::core::ContractValues::fromC(value.direction);
            result.kinds = value.kinds;
            result.next = value.header.next;
            return result;
        }
    };

    // The frame of the runtime that the frame of the engine draws.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_XR_SESSION_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Session.Frame";

        double displayTime{};
        bool shouldRender{};
        std::uint32_t viewCount{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionFrame toC(const Frame& value) noexcept {
            HaylenXrSessionFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.displayTime = value.displayTime;
            result.shouldRender = value.shouldRender;
            result.viewCount = value.viewCount;
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenXrSessionFrame& value) noexcept {
            Frame result;
            result.displayTime = value.displayTime;
            result.shouldRender = value.shouldRender;
            result.viewCount = value.viewCount;
            result.next = value.header.next;
            return result;
        }
    };

    // One view of a frame, such as an eye of a headset. The views of two or more eyes alternate from the left eye, so each view at an even index belongs to the left eye and each view at an odd index to the right eye.
    struct View {
        static constexpr std::uint64_t kType = HAYLEN_XR_SESSION_VIEW_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Session.View";

        SessionClient::Pose pose{};
        haylen::math::Vec4 fov{};
        std::uint32_t width{};
        std::uint32_t height{};
        float scale{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionView toC(const View& value) noexcept {
            HaylenXrSessionView result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.pose = SessionClient::Pose::toC(value.pose);
            result.fov = haylen::core::ContractValues::toC(value.fov);
            result.width = value.width;
            result.height = value.height;
            result.scale = value.scale;
            return result;
        }
        [[nodiscard]] static View fromC(const HaylenXrSessionView& value) noexcept {
            View result;
            result.pose = SessionClient::Pose::fromC(value.pose);
            result.fov = haylen::core::ContractValues::fromC(value.fov);
            result.width = value.width;
            result.height = value.height;
            result.scale = value.scale;
            result.next = value.header.next;
            return result;
        }
    };

    // The image that the engine draws a view of a frame into, which the runtime owns, shows and reprojects, and which stays valid until `endFrame`. Several views may share one image, each in its own viewport, such as the two eyes of the WebGL layer of a session of WebXR.
    struct Target {
        static constexpr std::uint64_t kType = HAYLEN_XR_SESSION_TARGET_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Session.Target";

        SessionClient::TargetKind kind{};
        haylen::gpu::Api api{};
        std::uint64_t color{};
        std::uint64_t depth{};
        SessionClient::ColorFormat colorFormat{};
        SessionClient::DepthFormat depthFormat{};
        std::int32_t width{};
        std::int32_t height{};
        std::uint32_t layer{};
        std::uint32_t layers{};
        haylen::math::Rect2D viewport{};
        std::uint64_t foveation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionTarget toC(const Target& value) noexcept {
            HaylenXrSessionTarget result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.api = static_cast<std::uint32_t>(value.api);
            result.color = value.color;
            result.depth = value.depth;
            result.colorFormat = static_cast<std::uint32_t>(value.colorFormat);
            result.depthFormat = static_cast<std::uint32_t>(value.depthFormat);
            result.width = value.width;
            result.height = value.height;
            result.layer = value.layer;
            result.layers = value.layers;
            result.viewport = haylen::core::ContractValues::toC(value.viewport);
            result.foveation = value.foveation;
            return result;
        }
        [[nodiscard]] static Target fromC(const HaylenXrSessionTarget& value) noexcept {
            Target result;
            result.kind = static_cast<SessionClient::TargetKind>(value.kind);
            result.api = static_cast<haylen::gpu::Api>(value.api);
            result.color = value.color;
            result.depth = value.depth;
            result.colorFormat = static_cast<SessionClient::ColorFormat>(value.colorFormat);
            result.depthFormat = static_cast<SessionClient::DepthFormat>(value.depthFormat);
            result.width = value.width;
            result.height = value.height;
            result.layer = value.layer;
            result.layers = value.layers;
            result.viewport = haylen::core::ContractValues::fromC(value.viewport);
            result.foveation = value.foveation;
            result.next = value.header.next;
            return result;
        }
    };

    // The shape and the image of a composition layer, whose fields of other kinds stay unread. A layer of a session lies in a space that the session asked for, such as the space of the session for a panel that stays in the room or `viewer` for one that follows the head.
    struct LayerShape {
        static constexpr std::uint64_t kType = HAYLEN_XR_SESSION_LAYER_SHAPE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Session.LayerShape";

        SessionClient::LayerKind kind{};
        SessionClient::LayerLayout layout{};
        SessionClient::Space space{};
        SessionClient::Pose pose{};
        float width{};
        float height{};
        float radius{};
        float centralAngle{};
        float aspectRatio{};
        float centralHorizontalAngle{};
        float upperVerticalAngle{};
        float lowerVerticalAngle{};
        std::uint32_t pixelWidth{};
        std::uint32_t pixelHeight{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionLayerShape toC(const LayerShape& value) noexcept {
            HaylenXrSessionLayerShape result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.layout = static_cast<std::uint32_t>(value.layout);
            result.space = static_cast<std::uint32_t>(value.space);
            result.pose = SessionClient::Pose::toC(value.pose);
            result.width = value.width;
            result.height = value.height;
            result.radius = value.radius;
            result.centralAngle = value.centralAngle;
            result.aspectRatio = value.aspectRatio;
            result.centralHorizontalAngle = value.centralHorizontalAngle;
            result.upperVerticalAngle = value.upperVerticalAngle;
            result.lowerVerticalAngle = value.lowerVerticalAngle;
            result.pixelWidth = value.pixelWidth;
            result.pixelHeight = value.pixelHeight;
            return result;
        }
        [[nodiscard]] static LayerShape fromC(const HaylenXrSessionLayerShape& value) noexcept {
            LayerShape result;
            result.kind = static_cast<SessionClient::LayerKind>(value.kind);
            result.layout = static_cast<SessionClient::LayerLayout>(value.layout);
            result.space = static_cast<SessionClient::Space>(value.space);
            result.pose = SessionClient::Pose::fromC(value.pose);
            result.width = value.width;
            result.height = value.height;
            result.radius = value.radius;
            result.centralAngle = value.centralAngle;
            result.aspectRatio = value.aspectRatio;
            result.centralHorizontalAngle = value.centralHorizontalAngle;
            result.upperVerticalAngle = value.upperVerticalAngle;
            result.lowerVerticalAngle = value.lowerVerticalAngle;
            result.pixelWidth = value.pixelWidth;
            result.pixelHeight = value.pixelHeight;
            result.next = value.header.next;
            return result;
        }
    };

    // Where a space is in another one.
    struct Location {
        static constexpr std::uint64_t kType = HAYLEN_XR_SESSION_LOCATION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Session.Location";

        bool tracked{};
        SessionClient::Pose pose{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionLocation toC(const Location& value) noexcept {
            HaylenXrSessionLocation result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tracked = value.tracked;
            result.pose = SessionClient::Pose::toC(value.pose);
            return result;
        }
        [[nodiscard]] static Location fromC(const HaylenXrSessionLocation& value) noexcept {
            Location result;
            result.tracked = value.tracked;
            result.pose = SessionClient::Pose::fromC(value.pose);
            result.next = value.header.next;
            return result;
        }
    };

    // A model of a controller that the runtime draws for a source of input, in a file of glTF that `getModelData` reads, whose nodes that move, such as the trigger or a button, `getModelNode` places in the frame that `beginFrame` read.
    struct Model {
        static constexpr std::uint64_t kType = HAYLEN_XR_SESSION_MODEL_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Session.Model";

        std::uint64_t id{};
        SessionClient::Handedness handedness{};
        SessionClient::Location location{};
        std::uint32_t nodeCount{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionModel toC(const Model& value) noexcept {
            HaylenXrSessionModel result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.handedness = static_cast<std::uint32_t>(value.handedness);
            result.location = SessionClient::Location::toC(value.location);
            result.nodeCount = value.nodeCount;
            return result;
        }
        [[nodiscard]] static Model fromC(const HaylenXrSessionModel& value) noexcept {
            Model result;
            result.id = value.id;
            result.handedness = static_cast<SessionClient::Handedness>(value.handedness);
            result.location = SessionClient::Location::fromC(value.location);
            result.nodeCount = value.nodeCount;
            result.next = value.header.next;
            return result;
        }
    };

    // The state of a node of a model that moves.
    struct ModelNode {
        static constexpr std::uint64_t kType = HAYLEN_XR_SESSION_MODEL_NODE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Session.ModelNode";

        bool visible{};
        SessionClient::Pose pose{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionModelNode toC(const ModelNode& value) noexcept {
            HaylenXrSessionModelNode result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.visible = value.visible;
            result.pose = SessionClient::Pose::toC(value.pose);
            return result;
        }
        [[nodiscard]] static ModelNode fromC(const HaylenXrSessionModelNode& value) noexcept {
            ModelNode result;
            result.visible = value.visible;
            result.pose = SessionClient::Pose::fromC(value.pose);
            result.next = value.header.next;
            return result;
        }
    };

    // The state of an action of the app that the runtime reads itself.
    struct ActionState {
        static constexpr std::uint64_t kType = HAYLEN_XR_SESSION_ACTION_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Session.ActionState";

        float value{};
        haylen::math::Vec2 vector{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionActionState toC(const ActionState& value) noexcept {
            HaylenXrSessionActionState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.value = value.value;
            result.vector = haylen::core::ContractValues::toC(value.vector);
            return result;
        }
        [[nodiscard]] static ActionState fromC(const HaylenXrSessionActionState& value) noexcept {
            ActionState result;
            result.value = value.value;
            result.vector = haylen::core::ContractValues::fromC(value.vector);
            result.next = value.header.next;
            return result;
        }
    };

    // The state of a source of input, such as a controller, a hand, the gaze or a finger on a screen, at the moment that the frame of `beginFrame` shows, whose buttons follow the standard mapping of XR controllers: the trigger, the squeeze, the touchpad, the thumbstick, the primary and the secondary buttons of the face and the menu button.
    struct InputSource {
        static constexpr std::uint64_t kType = HAYLEN_XR_SESSION_INPUT_SOURCE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Session.InputSource";

        std::uint64_t id{};
        SessionClient::Handedness handedness{};
        SessionClient::TargetRayMode targetRayMode{};
        bool hand{};
        SessionClient::Location aim{};
        bool hasGrip{};
        SessionClient::Location grip{};
        float trigger{};
        float squeeze{};
        haylen::math::Vec2 thumbstick{};
        haylen::math::Vec2 touchpad{};
        std::uint32_t buttons{};
        std::uint32_t touches{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionInputSource toC(const InputSource& value) noexcept {
            HaylenXrSessionInputSource result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.handedness = static_cast<std::uint32_t>(value.handedness);
            result.targetRayMode = static_cast<std::uint32_t>(value.targetRayMode);
            result.hand = value.hand;
            result.aim = SessionClient::Location::toC(value.aim);
            result.hasGrip = value.hasGrip;
            result.grip = SessionClient::Location::toC(value.grip);
            result.trigger = value.trigger;
            result.squeeze = value.squeeze;
            result.thumbstick = haylen::core::ContractValues::toC(value.thumbstick);
            result.touchpad = haylen::core::ContractValues::toC(value.touchpad);
            result.buttons = value.buttons;
            result.touches = value.touches;
            return result;
        }
        [[nodiscard]] static InputSource fromC(const HaylenXrSessionInputSource& value) noexcept {
            InputSource result;
            result.id = value.id;
            result.handedness = static_cast<SessionClient::Handedness>(value.handedness);
            result.targetRayMode = static_cast<SessionClient::TargetRayMode>(value.targetRayMode);
            result.hand = value.hand;
            result.aim = SessionClient::Location::fromC(value.aim);
            result.hasGrip = value.hasGrip;
            result.grip = SessionClient::Location::fromC(value.grip);
            result.trigger = value.trigger;
            result.squeeze = value.squeeze;
            result.thumbstick = haylen::core::ContractValues::fromC(value.thumbstick);
            result.touchpad = haylen::core::ContractValues::fromC(value.touchpad);
            result.buttons = value.buttons;
            result.touches = value.touches;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.xr.Session";

    SessionClient() = default;
    explicit SessionClient(HaylenObject object) noexcept : table(static_cast<const HaylenXrSessionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getState == nullptr) {
            return "the function \"getState\"";
        }
        if (table->beginFrame == nullptr) {
            return "the function \"beginFrame\"";
        }
        if (table->getView == nullptr) {
            return "the function \"getView\"";
        }
        if (table->getTarget == nullptr) {
            return "the function \"getTarget\"";
        }
        if (table->addLayer == nullptr) {
            return "the function \"addLayer\"";
        }
        if (table->updateLayer == nullptr) {
            return "the function \"updateLayer\"";
        }
        if (table->getLayerTarget == nullptr) {
            return "the function \"getLayerTarget\"";
        }
        if (table->removeLayer == nullptr) {
            return "the function \"removeLayer\"";
        }
        if (table->locate == nullptr) {
            return "the function \"locate\"";
        }
        if (table->getBoundsCount == nullptr) {
            return "the function \"getBoundsCount\"";
        }
        if (table->getBoundsPoint == nullptr) {
            return "the function \"getBoundsPoint\"";
        }
        if (table->getInputCount == nullptr) {
            return "the function \"getInputCount\"";
        }
        if (table->getInputSource == nullptr) {
            return "the function \"getInputSource\"";
        }
        if (table->getInputProfile == nullptr) {
            return "the function \"getInputProfile\"";
        }
        if (table->pulse == nullptr) {
            return "the function \"pulse\"";
        }
        if (table->requestModels == nullptr) {
            return "the function \"requestModels\"";
        }
        if (table->getModelCount == nullptr) {
            return "the function \"getModelCount\"";
        }
        if (table->getModel == nullptr) {
            return "the function \"getModel\"";
        }
        if (table->getModelData == nullptr) {
            return "the function \"getModelData\"";
        }
        if (table->getModelNodeName == nullptr) {
            return "the function \"getModelNodeName\"";
        }
        if (table->getModelNode == nullptr) {
            return "the function \"getModelNode\"";
        }
        if (table->getActionCount == nullptr) {
            return "the function \"getActionCount\"";
        }
        if (table->getActionName == nullptr) {
            return "the function \"getActionName\"";
        }
        if (table->getActionState == nullptr) {
            return "the function \"getActionState\"";
        }
        if (table->getFeatureCount == nullptr) {
            return "the function \"getFeatureCount\"";
        }
        if (table->getFeature == nullptr) {
            return "the function \"getFeature\"";
        }
        if (table->getBlendModeCount == nullptr) {
            return "the function \"getBlendModeCount\"";
        }
        if (table->getOfferedBlendMode == nullptr) {
            return "the function \"getOfferedBlendMode\"";
        }
        if (table->getBlendMode == nullptr) {
            return "the function \"getBlendMode\"";
        }
        if (table->setBlendMode == nullptr) {
            return "the function \"setBlendMode\"";
        }
        if (table->addAnchor == nullptr) {
            return "the function \"addAnchor\"";
        }
        if (table->removeAnchor == nullptr) {
            return "the function \"removeAnchor\"";
        }
        if (table->addHitTest == nullptr) {
            return "the function \"addHitTest\"";
        }
        if (table->removeHitTest == nullptr) {
            return "the function \"removeHitTest\"";
        }
        if (table->getNative == nullptr) {
            return "the function \"getNative\"";
        }
        if (table->endFrame == nullptr) {
            return "the function \"endFrame\"";
        }
        if (table->getFrameRateCount == nullptr) {
            return "the function \"getFrameRateCount\"";
        }
        if (table->getOfferedFrameRate == nullptr) {
            return "the function \"getOfferedFrameRate\"";
        }
        if (table->getFrameRate == nullptr) {
            return "the function \"getFrameRate\"";
        }
        if (table->requestFrameRate == nullptr) {
            return "the function \"requestFrameRate\"";
        }
        if (table->requestViewScale == nullptr) {
            return "the function \"requestViewScale\"";
        }
        if (table->getFoveation == nullptr) {
            return "the function \"getFoveation\"";
        }
        if (table->setFoveation == nullptr) {
            return "the function \"setFoveation\"";
        }
        if (table->setDepthRange == nullptr) {
            return "the function \"setDepthRange\"";
        }
        if (table->close == nullptr) {
            return "the function \"close\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] SessionClient::State getState() const noexcept {
        return static_cast<SessionClient::State>(table->getState(self));
    }

    [[nodiscard]] SessionClient::Frame beginFrame() const {
        HaylenXrSessionFrame result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginFrame(self, &result, failure.getError());
        failure.check(code, kName, "beginFrame");
        return SessionClient::Frame::fromC(result);
    }

    [[nodiscard]] SessionClient::View getView(std::uint32_t index) const {
        HaylenXrSessionView result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getView(self, index, &result, failure.getError());
        failure.check(code, kName, "getView");
        return SessionClient::View::fromC(result);
    }

    [[nodiscard]] SessionClient::Target getTarget(std::uint32_t index) const {
        HaylenXrSessionTarget result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTarget(self, index, &result, failure.getError());
        failure.check(code, kName, "getTarget");
        return SessionClient::Target::fromC(result);
    }

    [[nodiscard]] std::uint64_t addLayer(const SessionClient::LayerShape& shape) const {
        const HaylenXrSessionLayerShape shapeValue = SessionClient::LayerShape::toC(shape);
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addLayer(self, &shapeValue, &result, failure.getError());
        failure.check(code, kName, "addLayer");
        return result;
    }

    void updateLayer(std::uint64_t layer, const SessionClient::LayerShape& shape) const {
        const HaylenXrSessionLayerShape shapeValue = SessionClient::LayerShape::toC(shape);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->updateLayer(self, layer, &shapeValue, failure.getError());
        failure.check(code, kName, "updateLayer");
    }

    [[nodiscard]] SessionClient::Target getLayerTarget(std::uint64_t layer, std::uint32_t face) const {
        HaylenXrSessionTarget result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getLayerTarget(self, layer, face, &result, failure.getError());
        failure.check(code, kName, "getLayerTarget");
        return SessionClient::Target::fromC(result);
    }

    void removeLayer(std::uint64_t layer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeLayer(self, layer, failure.getError());
        failure.check(code, kName, "removeLayer");
    }

    [[nodiscard]] SessionClient::Location locate(SessionClient::Space space, SessionClient::Space base) const {
        HaylenXrSessionLocation result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->locate(self, static_cast<std::uint32_t>(space), static_cast<std::uint32_t>(base), &result, failure.getError());
        failure.check(code, kName, "locate");
        return SessionClient::Location::fromC(result);
    }

    [[nodiscard]] std::uint32_t getBoundsCount() const noexcept {
        return table->getBoundsCount(self);
    }

    [[nodiscard]] haylen::math::Vec2 getBoundsPoint(std::uint32_t index) const {
        HaylenVec2 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBoundsPoint(self, index, &result, failure.getError());
        failure.check(code, kName, "getBoundsPoint");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::uint32_t getInputCount() const noexcept {
        return table->getInputCount(self);
    }

    [[nodiscard]] SessionClient::InputSource getInputSource(std::uint32_t index) const {
        HaylenXrSessionInputSource result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInputSource(self, index, &result, failure.getError());
        failure.check(code, kName, "getInputSource");
        return SessionClient::InputSource::fromC(result);
    }

    [[nodiscard]] std::string_view getInputProfile(std::uint32_t index) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInputProfile(self, index, &result, failure.getError());
        failure.check(code, kName, "getInputProfile");
        return haylen::core::ContractValues::fromC(result);
    }

    void pulse(std::uint64_t input, float strength, float seconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pulse(self, input, strength, seconds, failure.getError());
        failure.check(code, kName, "pulse");
    }

    void requestModels(std::span<const HaylenString> extensions) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->requestModels(self, extensions.data(), extensions.size(), failure.getError());
        failure.check(code, kName, "requestModels");
    }

    [[nodiscard]] std::uint32_t getModelCount() const noexcept {
        return table->getModelCount(self);
    }

    [[nodiscard]] SessionClient::Model getModel(std::uint32_t index) const {
        HaylenXrSessionModel result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getModel(self, index, &result, failure.getError());
        failure.check(code, kName, "getModel");
        return SessionClient::Model::fromC(result);
    }

    [[nodiscard]] std::span<const std::byte> getModelData(std::uint64_t model) const {
        HaylenBytes result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getModelData(self, model, &result, failure.getError());
        failure.check(code, kName, "getModelData");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::string_view getModelNodeName(std::uint64_t model, std::uint32_t node) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getModelNodeName(self, model, node, &result, failure.getError());
        failure.check(code, kName, "getModelNodeName");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] SessionClient::ModelNode getModelNode(std::uint64_t model, std::uint32_t node) const {
        HaylenXrSessionModelNode result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getModelNode(self, model, node, &result, failure.getError());
        failure.check(code, kName, "getModelNode");
        return SessionClient::ModelNode::fromC(result);
    }

    [[nodiscard]] std::uint32_t getActionCount() const noexcept {
        return table->getActionCount(self);
    }

    [[nodiscard]] std::string_view getActionName(std::uint32_t index) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getActionName(self, index, &result, failure.getError());
        failure.check(code, kName, "getActionName");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] SessionClient::ActionState getActionState(std::uint32_t index) const {
        HaylenXrSessionActionState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getActionState(self, index, &result, failure.getError());
        failure.check(code, kName, "getActionState");
        return SessionClient::ActionState::fromC(result);
    }

    [[nodiscard]] std::uint32_t getFeatureCount() const noexcept {
        return table->getFeatureCount(self);
    }

    [[nodiscard]] std::string_view getFeature(std::uint32_t index) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getFeature(self, index, &result, failure.getError());
        failure.check(code, kName, "getFeature");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::uint32_t getBlendModeCount() const noexcept {
        return table->getBlendModeCount(self);
    }

    [[nodiscard]] SessionClient::BlendMode getOfferedBlendMode(std::uint32_t index) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getOfferedBlendMode(self, index, &result, failure.getError());
        failure.check(code, kName, "getOfferedBlendMode");
        return static_cast<SessionClient::BlendMode>(result);
    }

    [[nodiscard]] SessionClient::BlendMode getBlendMode() const noexcept {
        return static_cast<SessionClient::BlendMode>(table->getBlendMode(self));
    }

    void setBlendMode(SessionClient::BlendMode mode) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBlendMode(self, static_cast<std::uint32_t>(mode), failure.getError());
        failure.check(code, kName, "setBlendMode");
    }

    [[nodiscard]] std::uint64_t addAnchor(const SessionClient::Pose& pose) const {
        const HaylenXrSessionPose poseValue = SessionClient::Pose::toC(pose);
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addAnchor(self, &poseValue, &result, failure.getError());
        failure.check(code, kName, "addAnchor");
        return result;
    }

    void removeAnchor(std::uint64_t anchor) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeAnchor(self, anchor, failure.getError());
        failure.check(code, kName, "removeAnchor");
    }

    [[nodiscard]] std::uint64_t addHitTest(const SessionClient::HitTest& test) const {
        const HaylenXrSessionHitTest testValue = SessionClient::HitTest::toC(test);
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addHitTest(self, &testValue, &result, failure.getError());
        failure.check(code, kName, "addHitTest");
        return result;
    }

    void removeHitTest(std::uint64_t test) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeHitTest(self, test, failure.getError());
        failure.check(code, kName, "removeHitTest");
    }

    [[nodiscard]] std::uint64_t getNative(std::string_view name) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getNative(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "getNative");
        return result;
    }

    void endFrame() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->endFrame(self, failure.getError());
        failure.check(code, kName, "endFrame");
    }

    [[nodiscard]] std::uint32_t getFrameRateCount() const noexcept {
        return table->getFrameRateCount(self);
    }

    [[nodiscard]] float getOfferedFrameRate(std::uint32_t index) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getOfferedFrameRate(self, index, &result, failure.getError());
        failure.check(code, kName, "getOfferedFrameRate");
        return result;
    }

    [[nodiscard]] float getFrameRate() const noexcept {
        return table->getFrameRate(self);
    }

    void requestFrameRate(float rate) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->requestFrameRate(self, rate, failure.getError());
        failure.check(code, kName, "requestFrameRate");
    }

    void requestViewScale(float scale) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->requestViewScale(self, scale, failure.getError());
        failure.check(code, kName, "requestViewScale");
    }

    [[nodiscard]] float getFoveation() const noexcept {
        return table->getFoveation(self);
    }

    void setFoveation(float level) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setFoveation(self, level, failure.getError());
        failure.check(code, kName, "setFoveation");
    }

    void setDepthRange(float nearPlane, float farPlane) const noexcept {
        table->setDepthRange(self, nearPlane, farPlane);
    }

    void close() const noexcept {
        table->close(self);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenXrSessionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::xr

namespace haylen::core {

template <> struct EnumNames<haylen::xr::SessionClient::HitKind> : EnumTable<haylen::xr::SessionClient::HitKind> {
    static constexpr std::array<Entry, 5> kNames{{{"plane", Value::Plane}, {"point", Value::Point}, {"mesh", Value::Mesh}, {"depth", Value::Depth}, {"surface", Value::Surface}}};
};

template <> struct EnumNames<haylen::xr::SessionClient::State> : EnumTable<haylen::xr::SessionClient::State> {
    static constexpr std::array<Entry, 8> kNames{{{"idle", Value::Idle}, {"ready", Value::Ready}, {"running", Value::Running}, {"visible", Value::Visible}, {"focused", Value::Focused}, {"stopping", Value::Stopping}, {"lost", Value::Lost}, {"ended", Value::Ended}}};
};

template <> struct EnumNames<haylen::xr::SessionClient::Space> : EnumTable<haylen::xr::SessionClient::Space> {
    static constexpr std::array<Entry, 5> kNames{{{"local", Value::Local}, {"localFloor", Value::LocalFloor}, {"stage", Value::Stage}, {"unbounded", Value::Unbounded}, {"viewer", Value::Viewer}}};
};

template <> struct EnumNames<haylen::xr::SessionClient::EventKind> : EnumTable<haylen::xr::SessionClient::EventKind> {
    static constexpr std::array<Entry, 5> kNames{{{"stateChanged", Value::StateChanged}, {"denied", Value::Denied}, {"unsupported", Value::Unsupported}, {"failed", Value::Failed}, {"boundsChanged", Value::BoundsChanged}}};
};

template <> struct EnumNames<haylen::xr::SessionClient::TargetKind> : EnumTable<haylen::xr::SessionClient::TargetKind> {
    static constexpr std::array<Entry, 4> kNames{{{"window", Value::Window}, {"texture", Value::Texture}, {"framebuffer", Value::Framebuffer}, {"cube", Value::Cube}}};
};

template <> struct EnumNames<haylen::xr::SessionClient::LayerKind> : EnumTable<haylen::xr::SessionClient::LayerKind> {
    static constexpr std::array<Entry, 4> kNames{{{"quad", Value::Quad}, {"cylinder", Value::Cylinder}, {"equirect", Value::Equirect}, {"cube", Value::Cube}}};
};

template <> struct EnumNames<haylen::xr::SessionClient::LayerLayout> : EnumTable<haylen::xr::SessionClient::LayerLayout> {
    static constexpr std::array<Entry, 3> kNames{{{"mono", Value::Mono}, {"sideBySide", Value::SideBySide}, {"topAndBottom", Value::TopAndBottom}}};
};

template <> struct EnumNames<haylen::xr::SessionClient::Handedness> : EnumTable<haylen::xr::SessionClient::Handedness> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"left", Value::Left}, {"right", Value::Right}}};
};

template <> struct EnumNames<haylen::xr::SessionClient::TargetRayMode> : EnumTable<haylen::xr::SessionClient::TargetRayMode> {
    static constexpr std::array<Entry, 4> kNames{{{"gaze", Value::Gaze}, {"trackedPointer", Value::TrackedPointer}, {"screen", Value::Screen}, {"transientPointer", Value::TransientPointer}}};
};

template <> struct EnumNames<haylen::xr::SessionClient::BlendMode> : EnumTable<haylen::xr::SessionClient::BlendMode> {
    static constexpr std::array<Entry, 3> kNames{{{"opaque", Value::Opaque}, {"additive", Value::Additive}, {"alphaBlend", Value::AlphaBlend}}};
};

template <> struct EnumNames<haylen::xr::SessionClient::ColorFormat> : EnumTable<haylen::xr::SessionClient::ColorFormat> {
    static constexpr std::array<Entry, 4> kNames{{{"rgba8", Value::Rgba8}, {"rgba8Srgb", Value::Rgba8Srgb}, {"bgra8", Value::Bgra8}, {"rgba16Float", Value::Rgba16Float}}};
};

template <> struct EnumNames<haylen::xr::SessionClient::DepthFormat> : EnumTable<haylen::xr::SessionClient::DepthFormat> {
    static constexpr std::array<Entry, 5> kNames{{{"none", Value::None}, {"depth16", Value::Depth16}, {"depth24Stencil8", Value::Depth24Stencil8}, {"depth32Float", Value::Depth32Float}, {"depth32FloatStencil8", Value::Depth32FloatStencil8}}};
};

} // namespace haylen::core
