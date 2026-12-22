#pragma once

#include <cstdint>
#include <string_view>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/SessionProvider.hpp"
#include "xr/WindowSessionStates.hpp"

namespace haylen::xr {

class InlineRuntime;

// A session of the runtime `inline`, whose one view fills the window of the app with the vertical field of view that a camera of a window takes by default, and whose states follow the app as `WindowSessionStates` describes.
class InlineSession final : public SessionProvider {
  public:
    static constexpr float kVerticalFieldOfView = 1.5707963267948966F;

    InlineSession(InlineRuntime& owner, core::Engine& host, core::ContractCallback callback) : runtime(owner), engine(host), states(std::move(callback)) {}

    [[nodiscard]] SessionClient::State getState() noexcept override {
        return states.getState();
    }

    [[nodiscard]] SessionClient::Frame beginFrame() override;
    [[nodiscard]] SessionClient::View getView(std::uint32_t index) override;
    [[nodiscard]] SessionClient::Target getTarget(std::uint32_t index) override;
    [[nodiscard]] SessionClient::Location locate(SessionClient::Space target, SessionClient::Space base) override;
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

    // An inline session shows in the window and has no space `stage`, so it has no bounds.
    [[nodiscard]] std::uint32_t getBoundsCount() noexcept override {
        return 0;
    }

    [[nodiscard]] math::Vec2 getBoundsPoint(std::uint32_t index) override;

    // An inline session shows in the window, whose own input reaches the app, so it has no sources of input.
    [[nodiscard]] std::uint32_t getInputCount() noexcept override {
        return 0;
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

    void update(core::Engine::AppState app, float delta);

    // Tells whether the runtime takes the space, which is the viewer or the origin of the window, both at the same place.
    [[nodiscard]] static bool isKnownSpace(SessionClient::Space value) noexcept;

  private:
    InlineRuntime& runtime;
    core::Engine& engine;
    WindowSessionStates states;
    double clock = 0.0;
};

} // namespace haylen::xr
