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
    if (!isRunning()) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The session of the runtime \"inline\" does not run, so it has no frame.");
    }

    const bool shown = state == SessionClient::State::Visible || state == SessionClient::State::Focused;
    return {.displayTime = clock, .shouldRender = shown, .viewCount = 1};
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

// The session reports its end in the next update, so the app that closes it hears the states on the frame thread outside its own call.
void InlineSession::close() noexcept {
    closing = true;
}

void InlineSession::release() noexcept {
    runtime.forget(*this);
}

void InlineSession::update(core::Engine::AppState app, float delta) {
    if (state == SessionClient::State::Ended) {
        return;
    }

    if (state == SessionClient::State::Stopping) {
        report(SessionClient::State::Ended);
        return;
    }

    if (closing) {
        report(SessionClient::State::Stopping);
        return;
    }

    if (state == SessionClient::State::Idle) {
        report(SessionClient::State::Ready);
        return;
    }

    SessionClient::State following = SessionClient::State::Running;
    if (app == core::Engine::AppState::Active) {
        following = SessionClient::State::Focused;
    } else if (app == core::Engine::AppState::Inactive) {
        following = SessionClient::State::Visible;
    }

    if (following != state) {
        report(following);
    }

    clock += delta;
}

bool InlineSession::isKnownSpace(SessionClient::Space value) noexcept {
    return value == SessionClient::Space::Viewer || value == SessionClient::Space::Local;
}

void InlineSession::report(SessionClient::State value) {
    state = value;
    const SessionClient::Event event{.kind = SessionClient::EventKind::StateChanged, .state = value};
    events.invoke(SessionClient::Event::toC(event).header);
}

bool InlineSession::isRunning() const noexcept {
    return state == SessionClient::State::Running || state == SessionClient::State::Visible || state == SessionClient::State::Focused;
}

} // namespace haylen::xr
