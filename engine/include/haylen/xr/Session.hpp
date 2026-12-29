#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/input/ActionSources.hpp"
#include "haylen/input/ControlKind.hpp"
#include "haylen/input/DevicesClient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/Anchor.hpp"
#include "haylen/xr/Body.hpp"
#include "haylen/xr/ExtensionClient.hpp"
#include "haylen/xr/Face.hpp"
#include "haylen/xr/Hand.hpp"
#include "haylen/xr/HitTest.hpp"
#include "haylen/xr/Layer.hpp"
#include "haylen/xr/Plane.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/RuntimeImages.hpp"
#include "haylen/xr/SceneMesh.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::graphics {
class Device;
class ExternalTexture;
} // namespace haylen::graphics

namespace haylen::platform {
class VideoStream;
} // namespace haylen::platform

namespace haylen::xr {

class InputDevice;
class TrackingSource;
class Xr;

// A session of XR that a runtime opened for the app, which `Xr::requestSession` answers once the system made it. It keeps what the runtime reports, its state and, in every frame while it runs, the frame of the runtime with its views, all predicted for the moment that the frame shows, and the images that the views draw into, which the XR plugin reads before the app updates, so the app never draws with a pose of the frame before. The session ends when the runtime ends it, when the app closes it, when its owner ends, when its runtime leaves the engine or when the engine stops, and lets its runtime go once it ended.
class Session final {
  public:
    using Mode = RuntimeClient::Mode;
    using State = SessionClient::State;
    using Space = SessionClient::Space;
    using Pose = SessionClient::Pose;
    using View = SessionClient::View;
    using Location = SessionClient::Location;
    using Target = SessionClient::Target;
    using Handedness = SessionClient::Handedness;
    using TargetRayMode = SessionClient::TargetRayMode;
    using BlendMode = SessionClient::BlendMode;

    // What happened to a hand, the body, the face, a plane, a mesh or an anchor that the session tracks in the frame that began last.
    enum class Change : std::uint8_t {
        Added,
        Changed,
        Removed,
    };

    // A source of input of the session, such as a controller, a hand, the gaze or a finger on a screen, in the frame that the app updates: its state from the runtime, the profile of its controller and the input device of `haylen.input.Devices` that the action map reads its buttons, triggers, sticks and touches through, 0 where the app runs without the input plugin.
    struct InputSource {
        SessionClient::InputSource state;
        std::string profile;
        HaylenHandle device = 0;
    };

    // A model of a controller that the runtime draws, in the frame that the app updates: its number, the hand of its source, where its root is in the space of the session, and the names and states of its nodes that move, at the same places.
    struct Model {
        SessionClient::Model state;
        std::vector<std::string> nodeNames;
        std::vector<SessionClient::ModelNode> nodes;
    };

    // The bits of the buttons and touches of a source of input, which follow the standard mapping of XR controllers.
    static constexpr std::uint32_t kTrigger = 1U << 0U;
    static constexpr std::uint32_t kSqueeze = 1U << 1U;
    static constexpr std::uint32_t kTouchpad = 1U << 2U;
    static constexpr std::uint32_t kThumbstick = 1U << 3U;
    static constexpr std::uint32_t kPrimary = 1U << 4U;
    static constexpr std::uint32_t kSecondary = 1U << 5U;
    static constexpr std::uint32_t kMenu = 1U << 6U;

    // The session that an app asks for: its mode, the space that the poses of its views are in, `viewer` for an inline session and `local` for an immersive one when it names none, and the features of the runtime that it needs or uses where the runtime has them.
    struct Options {
        Mode mode = Mode::Inline;
        std::optional<Space> space{};
        std::vector<std::string> required{};
        std::vector<std::string> optional{};
    };

    ~Session();

    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    [[nodiscard]] Mode getMode() const noexcept {
        return mode;
    }

    [[nodiscard]] Space getSpace() const noexcept {
        return space;
    }

    [[nodiscard]] State getState() const noexcept {
        return state;
    }

    // The name of the runtime that runs the session, such as `inline`.
    [[nodiscard]] const std::string& getRuntime() const noexcept {
        return runtime;
    }

    // Whether the runtime paces the frames of the session, which it does while the session runs, is visible or has the focus.
    [[nodiscard]] bool isRunning() const noexcept;

    // The seconds on the clock of the runtime when the frame that the app updates shows, 0 before the first frame.
    [[nodiscard]] double getDisplayTime() const noexcept {
        return displayTime;
    }

    // Whether the person sees the frame that the app updates.
    [[nodiscard]] bool isShown() const noexcept {
        return shown;
    }

    // The views of the frame that the app updates, in the space of the session, empty before the first frame.
    [[nodiscard]] std::span<const View> getViews() const noexcept {
        return views;
    }

    // The images that the views of the frame that the app updates draw into, one for each view, which the runtime owns and which stay valid until the frame ends, empty while the person sees nothing of the frame.
    [[nodiscard]] std::span<const Target> getTargets() const noexcept {
        return targets;
    }

    // The sources of input of the frame that the app updates, in the order the runtime lists them, empty while the session does not run.
    [[nodiscard]] std::span<const InputSource> getInputSources() const noexcept {
        return inputs;
    }

    // Asks the runtime for the models of the controllers that the person holds, which `getModels` lists from the next frame on where the runtime draws them, in files of glTF that need no extension of glTF but those named. A request with the extensions of the one before it changes nothing. Throws `core::ContractError` for a runtime that fails, and `std::logic_error` for a session that ended.
    void requestModels(std::span<const std::string_view> extensions);

    // The models of the controllers of the frame that the app updates, in the order the runtime lists them, empty before `requestModels`, on a runtime without models of its own and while the session does not run.
    [[nodiscard]] std::span<const Model> getModels() const noexcept {
        return models;
    }

    // Copies the file of a model of `getModels`, a binary file of glTF, which stays the same while the runtime offers the model. Throws `core::ContractError` for a model that the runtime no longer offers or a file that it fails to give, and `std::logic_error` for a session that ended.
    [[nodiscard]] std::vector<std::uint8_t> readModelData(std::uint64_t model) const;

    // The layout of the input devices of the sources of a hand, `xrLeftHand` or `xrRightHand`, or `xrPointer` for a source without a hand, such as the gaze or a finger on a screen.
    [[nodiscard]] static std::string_view getInputLayout(Handedness handedness) noexcept;

    // A control of the input devices of the sources of input, by its name in their layouts and its kind.
    struct InputControl {
        std::string_view name;
        input::ControlKind kind;
    };

    // The controls of the input devices of the sources of input, in the order of their values, which follow the standard mapping of XR controllers.
    static constexpr std::size_t kInputControls = 14;
    static constexpr std::array<InputControl, kInputControls> kControls{{
        {.name = "trigger", .kind = input::ControlKind::Button},
        {.name = "squeeze", .kind = input::ControlKind::Button},
        {.name = "thumbstick", .kind = input::ControlKind::Vector2},
        {.name = "touchpad", .kind = input::ControlKind::Vector2},
        {.name = "thumbstickPress", .kind = input::ControlKind::Button},
        {.name = "touchpadPress", .kind = input::ControlKind::Button},
        {.name = "primary", .kind = input::ControlKind::Button},
        {.name = "secondary", .kind = input::ControlKind::Button},
        {.name = "menu", .kind = input::ControlKind::Button},
        {.name = "triggerTouch", .kind = input::ControlKind::Button},
        {.name = "thumbstickTouch", .kind = input::ControlKind::Button},
        {.name = "touchpadTouch", .kind = input::ControlKind::Button},
        {.name = "primaryTouch", .kind = input::ControlKind::Button},
        {.name = "secondaryTouch", .kind = input::ControlKind::Button},
    }};

    // Where the head of the person is in the space of the session in the frame that the app updates: the middle of the views, turned as the first view, empty before the first frame.
    [[nodiscard]] std::optional<Pose> getViewerPose() const noexcept;

    // The bounds of the area that the person set up to walk in, a polygon on the floor of the space `stage` whose points are its `x` and its `z` in meters, empty where the runtime knows none or the session did not ask for `stage`. The session reads them when the runtime reports them, such as once it runs and after the person set the area up again.
    [[nodiscard]] std::span<const math::Vec2> getBounds() const noexcept {
        return bounds;
    }

    // How far a point of the space of the session lies inside the bounds, along the floor to their nearest edge, and how far outside them as a negative distance. Throws `std::logic_error` for a session without bounds, and what `locate` throws where the space of the session is not `stage`.
    [[nodiscard]] float getBoundsDistance(math::Vec3 point) const;

    // Tells where a space is in the space of the session at the moment that the frame shows. Throws `core::ContractError` with `unsupported` for a space that the session did not ask for, and `std::logic_error` for a session that does not run.
    [[nodiscard]] Location locate(Space target) const;

    // The frame rates that the runtime offers the session, empty where it picks the rate itself.
    [[nodiscard]] std::vector<float> getFrameRates() const;

    // The frame rate that the session runs at, or 0 where the runtime does not tell it.
    [[nodiscard]] float getFrameRate() const noexcept;

    // Asks the runtime for one of the frame rates that it offers. Throws `core::ContractError` for a rate that it does not offer.
    void requestFrameRate(float rate) const;

    // Asks the runtime to draw the views of the next frames at a share of their recommended size, above 0 and at most 1, which the `scale` of each view tells once the runtime took it. Throws `core::ContractError` for a scale outside that range or a runtime that keeps the size of its views, and `std::logic_error` for a session that ended.
    void requestViewScale(float scale) const;

    // How much the edges of the views lose of their resolution, from 0 for none to 1 for the most that the runtime offers, 0 where the runtime has no foveation.
    [[nodiscard]] float getFoveation() const noexcept;

    // Sets the foveation of the views, from 0 to 1. Throws `core::ContractError` for a level outside that range or a runtime without foveation, and `std::logic_error` for a session that ended.
    void setFoveation(float level) const;

    // Tells the runtime the distances in meters of the near and far planes that the depth of the views of this frame spans, which a runtime that reprojects the frame by that depth reads. The renderer that draws the views calls it in every frame it draws them.
    void setDepthRange(float nearPlane, float farPlane) const noexcept;

    // The timing of the frames of the session since it began, from the times that the runtime shows them at.
    struct FrameStats {
        std::uint64_t frames = 0;
        std::uint64_t missedFrames = 0;
        double frameSeconds = 0.0;
    };

    // The frames that the session began, the frames of its frame rate that the runtime showed no new frame in, and the seconds between the last two frames that it showed.
    [[nodiscard]] const FrameStats& getFrameStats() const noexcept {
        return stats;
    }

    // The features that the runtime enabled for the session by their names in the runtime, of those that the app and the extensions of plugins asked for, empty once the session ended.
    [[nodiscard]] std::vector<std::string> getFeatures() const;

    // The ways of mixing the views with the world that the device of the session offers, empty once the session ended.
    [[nodiscard]] std::vector<BlendMode> getBlendModes() const;

    // How the device mixes the views of the frames with the world, so an app clears its views with a transparent color where the world shows through, `opaque` once the session ended.
    [[nodiscard]] BlendMode getBlendMode() const noexcept;

    // Mixes the views of the next frames with the world in another of the ways that the device offers. Throws `core::ContractError` for a mode that the device does not offer, and `std::logic_error` for a session that ended.
    void setBlendMode(BlendMode value) const;

    // The two hands of the person, the left one first, which are tracked while a runtime or an extension of a plugin publishes them.
    [[nodiscard]] std::span<const Hand> getHands() const noexcept {
        return hands;
    }

    // The body that the runtime or an extension of a plugin tracks, of the person who wears the headset or whom the camera of a phone sees, which is tracked while one of them publishes it.
    [[nodiscard]] const Body& getBody() const noexcept {
        return body;
    }

    // The face that the runtime or an extension of a plugin tracks, with how far it makes each expression, which is tracked while one of them publishes it.
    [[nodiscard]] const Face& getFace() const noexcept {
        return face;
    }

    // The planes of the world that the runtime and the extensions publish, in the order they found them.
    [[nodiscard]] std::span<const Plane> getPlanes() const noexcept {
        return planes;
    }

    // The meshes of the world that the runtime and the extensions publish, in the order they found them.
    [[nodiscard]] std::span<const SceneMesh> getSceneMeshes() const noexcept {
        return meshes;
    }

    // The anchors that the app added and those that the runtime and the extensions publish, in the order they came.
    [[nodiscard]] std::span<const std::shared_ptr<Anchor>> getAnchors() const noexcept {
        return anchors;
    }

    // Fixes a pose of the space of the session at the moment that the frame shows to the world, which the runtime follows where it tracks anchors and which stays where it is otherwise. The anchor belongs to the owner and ends with it, with the session or once the app removes it. Throws `std::invalid_argument` for a session that holds `kMaxAnchors` anchors already and for a pose without a finite position and a normalized orientation, `core::ContractError` for a pose that the runtime refuses, and `std::logic_error` for a session that does not run.
    [[nodiscard]] std::shared_ptr<Anchor> addAnchor(const Pose& pose, core::Lifetime holder);

    // The most anchors of one session, as the runtimes of headsets keep them.
    static constexpr std::size_t kMaxAnchors = 256;

    // Adds a composition layer of the shape over the views of the session and over its layers, which the runtime composes where it composes layers and the 3D renderer draws into the views otherwise. The layer belongs to the owner and ends with it, with the session or once the app removes it. Throws what `Layer::check` throws, `std::invalid_argument` for a session that holds `Layer::kMaxLayers` layers already, `core::ContractError` for a shape that the runtime refuses, and `std::logic_error` for a session that ended.
    [[nodiscard]] std::shared_ptr<Layer> addLayer(const Layer::Shape& shape, core::Lifetime holder);

    // The layers of the session that were not removed, in the order they were added, the lowest first.
    [[nodiscard]] std::span<const std::shared_ptr<Layer>> getLayers() const noexcept {
        return layers;
    }

    // The image of the camera of a view that a runtime of augmented reality publishes, which the 3D renderer shows behind what the view draws: the view, the texture that shows the newest image, and the terms of the texture coordinates of the image at a point of the viewport of the view, from 0 at its top left to 1 at its bottom right, `u.x * x + u.y * y + u.z` across and `v.x * x + v.y * y + v.z` down.
    struct Camera {
        std::uint32_t view = 0;
        std::shared_ptr<graphics::ExternalTexture> texture;
        math::Vec3 u{};
        math::Vec3 v{};
    };

    // The depth of the room of a view that a runtime of augmented reality publishes, which the 3D renderer hides what the view draws behind the world with: the view, the distances in meters along the axis of the view in rows of `width` floats, 0 where the camera measured nothing, the terms of its texture coordinates as those of the camera, and a number that grows with every image.
    struct Depth {
        std::uint32_t view = 0;
        int width = 0;
        int height = 0;
        std::vector<float> meters{};
        math::Vec3 u{};
        math::Vec3 v{};
        std::uint64_t revision = 0;

        // The distance in meters at a point of the viewport of the view, from 0 at its top left to 1 at its bottom right, read from the nearest pixel, and 0 where the camera measured nothing or the point falls outside the image.
        [[nodiscard]] float getDistance(math::Vec2 point) const noexcept;
    };

    // The light around the person that a runtime of augmented reality estimates, in the units of the lights of 3D: the illuminance in lux and the sRGB color of the light from every side, with the nine spherical harmonics of its radiance in linear light where the runtime gives them, and those of the strongest light with the direction it travels, whose intensity is 0 where the runtime finds none.
    struct Light {
        float ambientIntensity = 0.0F;
        math::Color ambientColor = math::Color::white();
        std::optional<std::array<math::Vec3, 9>> harmonics;
        float mainIntensity = 0.0F;
        math::Color mainColor = math::Color::white();
        math::Vec3 mainDirection{0.0F, -1.0F, 0.0F};
    };

    // The images of the cameras of the views, which the runtime publishes in the frame that the app updates, in the order they came.
    [[nodiscard]] std::span<const Camera> getCameras() const noexcept {
        return cameras;
    }

    // The depths of the room of the views, which the runtime publishes in the frame that the app updates, in the order they came.
    [[nodiscard]] std::span<const Depth> getDepths() const noexcept {
        return depths;
    }

    // The light around the person in the frame that the app updates, empty where the runtime estimates none.
    [[nodiscard]] const std::optional<Light>& getLight() const noexcept {
        return light;
    }

    // Casts a ray into the world around the person in every frame, whose hits the hit test holds from the next frame on. The hit test belongs to the owner and ends with it, with the session or once the app removes it. Throws `std::invalid_argument` for a direction without a length, kinds that name none of `HitTest::Kind` or a session that holds `kMaxHitTests` hit tests already, `core::ContractError` with `unsupported` for a runtime that finds no surfaces of the world, and `std::logic_error` for a session that does not run.
    [[nodiscard]] std::shared_ptr<HitTest> addHitTest(const HitTest::Options& options, core::Lifetime holder);

    // The hit tests of the session that were not removed, in the order they were added.
    [[nodiscard]] std::span<const std::shared_ptr<HitTest>> getHitTests() const noexcept {
        return hitTests;
    }

    // The most hit tests of one session.
    static constexpr std::size_t kMaxHitTests = 64;

    // The bits of every kind of `HitTest::Kind`.
    static constexpr std::uint32_t kHitKinds = (1U << 4U) - 1U;

    // Asks the runtime to end the session, which reports `stopping` and then `ended`.
    void close() noexcept;

  private:
    friend class Xr;
    friend class Layer;

    friend class Anchor;
    friend class HitTest;
    friend class TrackingSource;

    // What the session tells the service that opened it: each event of the runtime, after the session applied it, and each failure of an extension, which leaves the session.
    using Listener = std::function<void(Session&, const SessionClient::Event&)>;
    using Reporter = std::function<void(const std::string& message)>;

    // What happened to something that the session tracks, which the XR plugin publishes once every session began its frame.
    struct TrackingChange {
        enum class Kind : std::uint8_t {
            Hand,
            Body,
            Face,
            Plane,
            SceneMesh,
            Anchor,
        };

        Kind kind = Kind::Hand;
        Change change = Change::Added;
        std::uint64_t id = 0;
        Handedness handedness = Handedness::None;
    };

    // Where a plane, a mesh or an anchor comes from: the runtime, source 0, or an extension, and the number that it publishes it under.
    using Origin = Anchor::Origin;

    // The source that publishes the camera of a view, and the stream that turns its images into the texture of the camera.
    struct CameraFeed {
        std::uint32_t source = 0;
        std::shared_ptr<platform::VideoStream> stream;
    };

    // An extension of a plugin that the session told it opened, with the source that it publishes through.
    struct Attachment {
        HaylenHandle handle = 0;
        ExtensionClient client;
        std::unique_ptr<TrackingSource> tracking;
    };

    // The registry that the input sources join as devices, with the owner that they join under, which outlives every session.
    struct InputDevices {
        input::DevicesClient registry;
        HaylenOwner owner = 0;
    };

    Session(Mode value, Space place, HaylenHandle handle, std::string name, core::Lifetime holder, graphics::Device& device, const InputDevices& inputRegistry, input::ActionSources* sources);

    [[nodiscard]] static HaylenCallback makeEvents(const std::shared_ptr<Session>& session);

    static void open(const std::shared_ptr<Session>& session, const RuntimeClient& source, const RuntimeClient::Request& request, Listener value, Reporter failures);
    void apply(const SessionClient::Event& event);

    // Tells an extension that the session opened, which publishes through a source of its own from then on. Throws what the extension throws.
    void attach(HaylenHandle handle, const ExtensionClient& extension);

    // Tells an extension that the session ended for it and takes out what it published.
    void detach(HaylenHandle handle) noexcept;
    void updateExtensions(const SessionClient::Frame& frame);

    void trackHand(std::uint32_t source, const TrackingClient::Hand& hand, std::span<const HaylenXrTrackingJoint> joints);
    void loseHand(std::uint32_t source, Handedness handedness) noexcept;
    void trackBody(std::uint32_t source, std::span<const HaylenXrTrackingBodyJoint> joints);
    void loseBody(std::uint32_t source) noexcept;
    void trackFace(std::uint32_t source, const TrackingClient::Face& published, std::span<const float> weights);
    void loseFace(std::uint32_t source) noexcept;
    void trackPlane(std::uint32_t source, const TrackingClient::Plane& plane, std::span<const HaylenVec2> polygon);
    void losePlane(std::uint32_t source, std::uint64_t key);
    void trackMesh(std::uint32_t source, const TrackingClient::SceneMesh& mesh, std::span<const HaylenVec3> vertices, std::span<const std::uint32_t> indices);
    void loseMesh(std::uint32_t source, std::uint64_t key);
    void trackAnchor(std::uint32_t source, const TrackingClient::Anchor& anchor);
    void loseAnchor(std::uint32_t source, std::uint64_t key);
    void trackHits(std::uint32_t source, std::uint64_t key, std::span<const HaylenXrTrackingHit> published);
    void trackCamera(std::uint32_t source, const TrackingClient::CameraImage& image, const gpu::PlatformFrame& frame, double timestamp, HaylenCallback released);
    void trackCameraPixels(std::uint32_t source, const TrackingClient::CameraImage& image, const TrackingClient::CameraPixels& pixels);
    [[nodiscard]] platform::VideoStream& findCamera(std::uint32_t source, const TrackingClient::CameraImage& image);
    void loseCamera(std::uint32_t source, std::uint32_t view);
    void trackLight(std::uint32_t source, const TrackingClient::Light& estimate, std::span<const HaylenVec3> harmonics);
    void loseLight(std::uint32_t source);
    void trackDepth(std::uint32_t source, const TrackingClient::Depth& depth);
    void loseDepth(std::uint32_t source, std::uint32_t view);
    [[nodiscard]] static float readDepth(const std::byte* pixel, TrackingClient::DepthUnit unit) noexcept;
    void dropSource(std::uint32_t source) noexcept;
    void reportFailure(const std::string& message) const noexcept;
    void removeAnchor(Anchor& anchor) noexcept;
    void collectAnchors() noexcept;
    void removeHitTest(HitTest& test) noexcept;
    void collectHitTests() noexcept;
    void updateCameras();
    void dropTracking() noexcept;

    // The changes of what the session tracks since the XR plugin took them last, which it takes to publish them.
    [[nodiscard]] std::vector<TrackingChange>& getTrackingChanges() noexcept {
        return changes;
    }
    void beginFrame();
    void countFrame(double shownAt) noexcept;
    void readLayers();
    void readInputs();
    void readModels();
    void readBounds();
    void followBounds();
    [[nodiscard]] Location locateStage() const;
    [[nodiscard]] float measureBounds(const Pose& stage, math::Vec3 point) const;

    // Whether the head of the person left or entered the bounds in the frame that began last, which the XR plugin publishes, and takes it.
    [[nodiscard]] std::optional<bool> takeBoundsCrossing() noexcept {
        return std::exchange(crossing, std::nullopt);
    }

    void addInputDevice(InputSource& source);
    void writeInputDevice(const InputSource& source);

    // Returns the values of a stick or a touchpad of a runtime as the controls and the actions of the input take them.
    [[nodiscard]] static math::Vec2 toInput(math::Vec2 stick) noexcept;
    void removeInputDevice(HaylenHandle device) noexcept;
    void dropInputs() noexcept;
    void readActions();
    void dropActions() noexcept;
    void endFrame();
    void updateLayer(const Layer& layer, const Layer::Shape& shape) const;
    void removeLayer(Layer& layer) noexcept;
    void collectLayers() noexcept;
    void dropLayers() noexcept;

    // Lets the runtime go without hearing anything more of it, which leaves the session ended.
    void release() noexcept;

    // Ends the session once its runtime left the registry, and then tells the app that it ended.
    void dismiss();

    [[nodiscard]] const core::Lifetime& getOwner() const noexcept {
        return owner;
    }

    // The handle of the runtime of the session in the registry of the runtimes.
    [[nodiscard]] HaylenHandle getRuntimeHandle() const noexcept {
        return runtimeHandle;
    }

    [[nodiscard]] bool hasBegunFrame() const noexcept {
        return begun;
    }

    Mode mode;
    Space space;
    HaylenHandle runtimeHandle = 0;
    std::string runtime;
    core::Lifetime owner;
    graphics::Device& graphics;
    RuntimeImages images;
    input::DevicesClient devices;
    HaylenOwner devicesOwner = 0;
    input::ActionSources* actionSources;
    std::vector<std::uint64_t> actions;
    SessionClient client;
    Listener listener;
    Reporter reporter;
    State state = State::Idle;
    double displayTime = 0.0;
    bool shown = false;
    bool begun = false;
    std::vector<View> views;
    std::vector<Target> targets;
    std::vector<std::shared_ptr<Layer>> layers;
    std::vector<InputSource> inputs;
    std::vector<InputSource> arriving;
    std::vector<Model> models;
    std::vector<Model> arrivingModels;
    std::optional<std::vector<std::string>> modelExtensions;
    std::vector<math::Vec2> bounds;
    std::optional<bool> insideBounds;
    std::optional<bool> crossing;
    bool boundsWaiting = false;
    std::map<HaylenHandle, std::unique_ptr<InputDevice>> inputDevices;
    FrameStats stats;
    std::unique_ptr<TrackingSource> runtimeTracking;
    std::vector<Attachment> attachments;
    std::uint32_t nextSource = 1;
    std::uint64_t nextId = 1;
    std::array<Hand, 2> hands{};
    std::array<std::uint32_t, 2> handSources{};
    Body body;
    std::uint32_t bodySource = 0;
    Face face;
    std::uint32_t faceSource = 0;
    std::vector<Plane> planes;
    std::vector<Origin> planeOrigins;
    std::vector<SceneMesh> meshes;
    std::vector<Origin> meshOrigins;
    std::vector<std::shared_ptr<Anchor>> anchors;
    std::vector<std::shared_ptr<HitTest>> hitTests;
    std::vector<Camera> cameras;
    std::vector<CameraFeed> cameraFeeds;
    std::vector<Depth> depths;
    std::vector<std::uint32_t> depthSources;
    std::uint64_t depthRevision = 0;
    std::optional<Light> light;
    std::uint32_t lightSource = 0;
    std::vector<TrackingChange> changes;
};

} // namespace haylen::xr

namespace haylen::core {

template <> struct EnumNames<haylen::xr::Session::Change> : EnumTable<haylen::xr::Session::Change> {
    static constexpr std::array<Entry, 3> kNames{{{"added", Value::Added}, {"changed", Value::Changed}, {"removed", Value::Removed}}};
};

} // namespace haylen::core
