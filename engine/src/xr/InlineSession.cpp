#include "xr/InlineSession.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "haylen/core/ContractError.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/platform/Window.hpp"
#include "xr/InlineRuntime.hpp"

namespace haylen::xr {

SessionClient::Frame InlineSession::beginFrame() {
    if (!states.isRunning()) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The session of the runtime \"inline\" does not run, so it has no frame.");
    }

    return {.displayTime = clock, .shouldRender = states.isShown(), .viewCount = 1};
}

// The one view looks along the negative z axis from the origin, with the vertical field of view and the shape of the window.
SessionClient::View InlineSession::getView(std::uint32_t index) {
    if (index != 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of the runtime \"inline\" has one view, the view 0.");
    }

    const math::Vec2 size = engine.getWindow().getFramebufferSize();
    const float aspect = size.y > 0.0F ? size.x / size.y : 1.0F;
    const float top = kVerticalFieldOfView * 0.5F;
    const float right = std::atan(std::tan(top) * aspect);
    const SessionClient::Pose pose{.position = math::Vec3(), .orientation = math::Quat::identity()};
    const auto width = static_cast<std::uint32_t>(std::max(size.x, 0.0F));
    const auto height = static_cast<std::uint32_t>(std::max(size.y, 0.0F));
    return {.pose = pose, .fov = math::Vec4{-right, right, top, -top}, .width = width, .height = height, .scale = 1.0F};
}

// The one view draws into the whole window, as every view of the screen does.
SessionClient::Target InlineSession::getTarget(std::uint32_t index) {
    if (index != 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of the runtime \"inline\" has one view, the view 0.");
    }

    const math::Vec2 size = engine.getWindow().getFramebufferSize();
    const auto width = static_cast<std::int32_t>(std::max(size.x, 0.0F));
    const auto height = static_cast<std::int32_t>(std::max(size.y, 0.0F));
    return {.kind = SessionClient::TargetKind::Window, .width = width, .height = height, .layers = 1, .viewport = {0.0F, 0.0F, size.x, size.y}};
}

SessionClient::Location InlineSession::locate(SessionClient::Space target, SessionClient::Space base) {
    if (!isKnownSpace(target) || !isKnownSpace(base)) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"inline\" tracks nothing, so it locates only the spaces \"viewer\" and \"local\".");
    }

    return {.tracked = true, .pose = {.position = math::Vec3(), .orientation = math::Quat::identity()}};
}

float InlineSession::getOfferedFrameRate(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"inline\" offers no frame rates, since the window paces its sessions.");
}

void InlineSession::requestFrameRate(float) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"inline\" takes no frame rate, since the window paces its sessions. Set the frame rate of the window instead.");
}

void InlineSession::requestViewScale(float) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"inline\" draws its view at the size of the window. Set the pixel density of the window instead.");
}

void InlineSession::setFoveation(float) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"inline\" draws into the window, which no lens blurs, so it has no foveation.");
}

// The window shows the view as it is drawn, so the runtime "inline" takes no depth of it.
void InlineSession::setDepthRange(float, float) noexcept {}

std::uint64_t InlineSession::addLayer(const SessionClient::LayerShape&) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"inline\" composes no layers, so the 3D renderer draws them into its view.");
}

void InlineSession::updateLayer(std::uint64_t, const SessionClient::LayerShape&) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"inline\" holds no layers.");
}

SessionClient::Target InlineSession::getLayerTarget(std::uint64_t, std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"inline\" holds no layers.");
}

void InlineSession::removeLayer(std::uint64_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"inline\" holds no layers.");
}

math::Vec2 InlineSession::getBoundsPoint(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"inline\" has no bounds.");
}

SessionClient::InputSource InlineSession::getInputSource(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"inline\" has no sources of input.");
}

std::string_view InlineSession::getInputProfile(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"inline\" has no sources of input.");
}

void InlineSession::pulse(std::uint64_t, float, float) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"inline\" has no sources of input.");
}

std::string_view InlineSession::getFeature(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"inline\" enables no features.");
}

SessionClient::BlendMode InlineSession::getOfferedBlendMode(std::uint32_t index) {
    if (index > 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"inline\" offers one blend mode, \"opaque\".");
    }

    return SessionClient::BlendMode::Opaque;
}

void InlineSession::setBlendMode(SessionClient::BlendMode mode) {
    if (mode != SessionClient::BlendMode::Opaque) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"inline\" draws into the window, which shows no world behind it, so its blend mode is \"opaque\".");
    }
}

std::uint64_t InlineSession::addAnchor(const SessionClient::Pose&) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"inline\" tracks no world, so the engine keeps its anchors where the app put them.");
}

void InlineSession::removeAnchor(std::uint64_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"inline\" holds no anchors.");
}

std::uint64_t InlineSession::addHitTest(const SessionClient::HitTest&) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"inline\" sees no world around the person, so it finds no surfaces for hit tests.");
}

void InlineSession::removeHitTest(std::uint64_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"inline\" holds no hit tests.");
}

std::uint64_t InlineSession::getNative(std::string_view) {
    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The runtime \"inline\" runs in the engine, so it has no handles of the system.");
}

void InlineSession::close() noexcept {
    states.close();
}

void InlineSession::release() noexcept {
    runtime.forget(*this);
}

void InlineSession::update(core::Engine::AppState app, float delta) {
    if (states.update(app)) {
        clock += delta;
    }
}

bool InlineSession::isKnownSpace(SessionClient::Space value) noexcept {
    return value == SessionClient::Space::Viewer || value == SessionClient::Space::Local;
}

// The runtime "inline" has no controllers, so it draws no models of them.
void InlineSession::requestModels(std::span<const HaylenString>) noexcept {}

std::uint32_t InlineSession::getModelCount() noexcept {
    return 0;
}

SessionClient::Model InlineSession::getModel(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"inline\" has no models of controllers.");
}

std::span<const std::byte> InlineSession::getModelData(std::uint64_t) {
    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The runtime \"inline\" has no models of controllers.");
}

std::string_view InlineSession::getModelNodeName(std::uint64_t, std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The runtime \"inline\" has no models of controllers.");
}

SessionClient::ModelNode InlineSession::getModelNode(std::uint64_t, std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The runtime \"inline\" has no models of controllers.");
}

// The runtime "inline" has no controllers, so the action map reads no action through it.
std::uint32_t InlineSession::getActionCount() noexcept {
    return 0;
}

std::string_view InlineSession::getActionName(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"inline\" reads no actions of the app itself.");
}

SessionClient::ActionState InlineSession::getActionState(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"inline\" reads no actions of the app itself.");
}

} // namespace haylen::xr
