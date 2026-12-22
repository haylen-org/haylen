#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/SessionProvider.hpp"
#include "xr/WindowSessionStates.hpp"

namespace haylen::xr {

class SimulatorRuntime;

// A session of the runtime `simulator`, a headset that the keyboard and the mouse drive in the window: the two eyes draw side by side into the window, the mouse turns the head while the right mouse button is down and moves with the keys W, A, S, D, Q and E, and two controllers stand in front of the person, the right one aiming at the pointer. Its spaces stand on a floor whose `stage` holds bounds of 4 by 3 meters, and its states follow the app as `WindowSessionStates` describes.
class SimulatorSession final : public SessionProvider {
  public:
    static constexpr float kEyeHeight = 1.6F;
    static constexpr float kEyeSpacing = 0.064F;
    static constexpr float kVerticalFieldOfView = 1.5707963267948966F;
    static constexpr float kLookSpeed = 0.004F;
    static constexpr float kMaxPitch = 1.5F;
    static constexpr float kMoveSpeed = 1.5F;
    static constexpr float kAimDistance = 2.0F;
    static constexpr math::Vec3 kRightGrip{0.2F, -0.4F, -0.35F};
    static constexpr std::array<math::Vec2, 4> kBounds{math::Vec2{-2.0F, -1.5F}, math::Vec2{2.0F, -1.5F}, math::Vec2{2.0F, 1.5F}, math::Vec2{-2.0F, 1.5F}};
    static constexpr std::string_view kProfile = "generic-trigger-squeeze-thumbstick";

    // Hears the motion of the mouse from the input of the engine, where the app keeps the input plugin.
    SimulatorSession(SimulatorRuntime& owner, core::Engine& host, SessionClient::Space space, core::ContractCallback callback);

    [[nodiscard]] SessionClient::State getState() noexcept override {
        return states.getState();
    }

    [[nodiscard]] SessionClient::Frame beginFrame() override;
    [[nodiscard]] SessionClient::View getView(std::uint32_t index) override;
    [[nodiscard]] SessionClient::Target getTarget(std::uint32_t index) override;
    [[nodiscard]] SessionClient::Location locate(SessionClient::Space target, SessionClient::Space space) override;
    void endFrame() override {}

    [[nodiscard]] std::uint32_t getFrameRateCount() noexcept override {
        return 0;
    }

    [[nodiscard]] float getOfferedFrameRate(std::uint32_t index) override;

    [[nodiscard]] float getFrameRate() noexcept override {
        return 0.0F;
    }

    void requestFrameRate(float rate) override;
    void requestViewScale(float scale) override;

    [[nodiscard]] float getFoveation() noexcept override {
        return 0.0F;
    }

    void setFoveation(float level) override;
    void setDepthRange(float nearPlane, float farPlane) noexcept override;
    void requestModels(std::span<const HaylenString> extensions) noexcept override;
    [[nodiscard]] std::uint32_t getModelCount() noexcept override;
    [[nodiscard]] SessionClient::Model getModel(std::uint32_t index) override;
    [[nodiscard]] std::span<const std::byte> getModelData(std::uint64_t model) override;
    [[nodiscard]] std::string_view getModelNodeName(std::uint64_t model, std::uint32_t node) override;
    [[nodiscard]] SessionClient::ModelNode getModelNode(std::uint64_t model, std::uint32_t node) override;
    [[nodiscard]] std::uint32_t getActionCount() noexcept override;
    [[nodiscard]] std::string_view getActionName(std::uint32_t index) override;
    [[nodiscard]] SessionClient::ActionState getActionState(std::uint32_t index) override;
    [[nodiscard]] std::uint64_t addLayer(const SessionClient::LayerShape& shape) override;
    void updateLayer(std::uint64_t layer, const SessionClient::LayerShape& shape) override;
    [[nodiscard]] SessionClient::Target getLayerTarget(std::uint64_t layer, std::uint32_t face) override;
    void removeLayer(std::uint64_t layer) override;

    [[nodiscard]] std::uint32_t getBoundsCount() noexcept override {
        return static_cast<std::uint32_t>(kBounds.size());
    }

    [[nodiscard]] math::Vec2 getBoundsPoint(std::uint32_t index) override;

    [[nodiscard]] std::uint32_t getInputCount() noexcept override {
        return states.isRunning() ? static_cast<std::uint32_t>(controllers.size()) : 0;
    }

    [[nodiscard]] SessionClient::InputSource getInputSource(std::uint32_t index) override;
    [[nodiscard]] std::string_view getInputProfile(std::uint32_t index) override;
    void pulse(std::uint64_t input, float strength, float seconds) override;

    [[nodiscard]] std::uint32_t getFeatureCount() noexcept override {
        return 0;
    }

    [[nodiscard]] std::string_view getFeature(std::uint32_t index) override;

    [[nodiscard]] std::uint32_t getBlendModeCount() noexcept override {
        return 1;
    }

    [[nodiscard]] SessionClient::BlendMode getOfferedBlendMode(std::uint32_t index) override;

    [[nodiscard]] SessionClient::BlendMode getBlendMode() noexcept override {
        return SessionClient::BlendMode::Opaque;
    }

    void setBlendMode(SessionClient::BlendMode mode) override;
    [[nodiscard]] std::uint64_t addAnchor(const SessionClient::Pose& pose) override;
    void removeAnchor(std::uint64_t anchor) override;
    [[nodiscard]] std::uint64_t addHitTest(const SessionClient::HitTest& test) override;
    void removeHitTest(std::uint64_t test) override;
    [[nodiscard]] std::uint64_t getNative(std::string_view name) override;
    void close() noexcept override;
    void release() noexcept override;

    // Moves the session toward the state of the app and, while the app has the focus, the head and the controllers by the keyboard and the mouse of the last frame.
    void update(core::Engine::AppState app, float delta);

  private:
    void hear(const platform::Event& event);
    void steerHead(const input::Input& input, float delta);
    void holdControllers(const input::Input* input);
    [[nodiscard]] math::Vec3 findPointerTarget(const input::Input& input) const;
    [[nodiscard]] math::Vec3 getEyePosition(std::uint32_t index) const;
    [[nodiscard]] math::Quat getHeadRotation() const;
    [[nodiscard]] SessionClient::Pose getSpacePose(SessionClient::Space space) const;
    [[nodiscard]] SessionClient::Pose toSpace(const SessionClient::Pose& pose, SessionClient::Space space) const;
    [[nodiscard]] math::Vec4 getEdges() const;
    [[nodiscard]] math::Vec2 getEyeSize() const;
    [[nodiscard]] static float getKeyAxis(const input::Input& input, input::Key negative, input::Key positive) noexcept;

    SimulatorRuntime& runtime;
    core::Engine& engine;
    SessionClient::Space base;
    WindowSessionStates states;
    math::Vec3 head{0.0F, kEyeHeight, 0.0F};
    float yaw = 0.0F;
    float pitch = 0.0F;
    double clock = 0.0;
    bool boundsReported = false;
    math::Vec2 turn{};
    std::optional<math::Vec2> lastPointer;
    core::LifetimeSource lifetime;
    std::array<SessionClient::InputSource, 2> controllers{SessionClient::InputSource{.id = 1, .handedness = SessionClient::Handedness::Left, .targetRayMode = SessionClient::TargetRayMode::TrackedPointer, .hasGrip = true}, SessionClient::InputSource{.id = 2, .handedness = SessionClient::Handedness::Right, .targetRayMode = SessionClient::TargetRayMode::TrackedPointer, .hasGrip = true}};
};

} // namespace haylen::xr
