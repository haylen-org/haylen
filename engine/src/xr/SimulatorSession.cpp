#include "xr/SimulatorSession.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/xr/Session.hpp"
#include "xr/SimulatorRuntime.hpp"

namespace haylen::xr {

SimulatorSession::SimulatorSession(SimulatorRuntime& owner, core::Engine& host, SessionClient::Space space, core::ContractCallback callback) : runtime(owner), engine(host), base(space), states(std::move(callback)) {
    if (input::Input* input = engine.findService<input::Input>()) {
        input->listen([this](const platform::Event& event) { hear(event); }, lifetime.getLifetime());
    }
}

SessionClient::Frame SimulatorSession::beginFrame() {
    if (!states.isRunning()) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The session of the runtime \"simulator\" does not run, so it has no frame.");
    }

    return {.displayTime = clock, .shouldRender = states.isShown(), .viewCount = 2};
}

// Each eye looks from its side of the head, half the spacing of the eyes away from its middle, through the shape of its half of the window.
SessionClient::View SimulatorSession::getView(std::uint32_t index) {
    if (index > 1) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of the runtime \"simulator\" has two views, the views 0 and 1.");
    }

    const SessionClient::Pose eye{.position = getEyePosition(index), .orientation = getHeadRotation()};
    const math::Vec2 size = getEyeSize();
    return {.pose = toSpace(eye, base), .fov = getEdges(), .width = static_cast<std::uint32_t>(size.x), .height = static_cast<std::uint32_t>(size.y), .scale = 1.0F};
}

// The left eye draws into the left half of the window and the right eye into the right half.
SessionClient::Target SimulatorSession::getTarget(std::uint32_t index) {
    if (index > 1) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of the runtime \"simulator\" has two views, the views 0 and 1.");
    }

    const math::Vec2 size = engine.getWindow().getFramebufferSize();
    const math::Vec2 eye = getEyeSize();
    const auto width = static_cast<std::int32_t>(std::max(size.x, 0.0F));
    const auto height = static_cast<std::int32_t>(std::max(size.y, 0.0F));
    return {.kind = SessionClient::TargetKind::Window, .width = width, .height = height, .layers = 1, .viewport = {eye.x * static_cast<float>(index), 0.0F, eye.x, eye.y}};
}

SessionClient::Location SimulatorSession::locate(SessionClient::Space target, SessionClient::Space space) {
    return {.tracked = true, .pose = toSpace(getSpacePose(target), space)};
}

float SimulatorSession::getOfferedFrameRate(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"simulator\" offers no frame rates, since the window paces its sessions.");
}

void SimulatorSession::requestFrameRate(float) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"simulator\" takes no frame rate, since the window paces its sessions. Set the frame rate of the window instead.");
}

void SimulatorSession::requestViewScale(float) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"simulator\" draws its views at the size of the window. Set the pixel density of the window instead.");
}

void SimulatorSession::setFoveation(float) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"simulator\" draws into the window, which no lens blurs, so it has no foveation.");
}

// The simulator shows the views in the window as they are drawn, so it takes no depth of them.
void SimulatorSession::setDepthRange(float, float) noexcept {}

std::uint64_t SimulatorSession::addLayer(const SessionClient::LayerShape&) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"simulator\" composes no layers, so the 3D renderer draws them into its views.");
}

void SimulatorSession::updateLayer(std::uint64_t, const SessionClient::LayerShape&) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"simulator\" holds no layers.");
}

SessionClient::Target SimulatorSession::getLayerTarget(std::uint64_t, std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"simulator\" holds no layers.");
}

void SimulatorSession::removeLayer(std::uint64_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"simulator\" holds no layers.");
}

math::Vec2 SimulatorSession::getBoundsPoint(std::uint32_t index) {
    if (index >= kBounds.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The bounds of the runtime \"simulator\" have four points.");
    }

    return kBounds[index];
}

SessionClient::InputSource SimulatorSession::getInputSource(std::uint32_t index) {
    if (index >= getInputCount()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of the runtime \"simulator\" holds two controllers while it runs, the sources 0 and 1.");
    }

    return controllers[index];
}

std::string_view SimulatorSession::getInputProfile(std::uint32_t index) {
    if (index >= getInputCount()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of the runtime \"simulator\" holds two controllers while it runs, the sources 0 and 1.");
    }

    return kProfile;
}

void SimulatorSession::pulse(std::uint64_t, float, float) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The controllers of the runtime \"simulator\" have no motors.");
}

std::string_view SimulatorSession::getFeature(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"simulator\" enables no features.");
}

SessionClient::BlendMode SimulatorSession::getOfferedBlendMode(std::uint32_t index) {
    if (index > 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"simulator\" offers one blend mode, \"opaque\".");
    }

    return SessionClient::BlendMode::Opaque;
}

void SimulatorSession::setBlendMode(SessionClient::BlendMode mode) {
    if (mode != SessionClient::BlendMode::Opaque) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"simulator\" draws into the window, which shows no world behind it, so its blend mode is \"opaque\".");
    }
}

std::uint64_t SimulatorSession::addAnchor(const SessionClient::Pose&) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"simulator\" tracks no world, so the engine keeps its anchors where the app put them.");
}

void SimulatorSession::removeAnchor(std::uint64_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"simulator\" holds no anchors.");
}

std::uint64_t SimulatorSession::addHitTest(const SessionClient::HitTest&) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"simulator\" sees no world around the person, so it finds no surfaces for hit tests.");
}

void SimulatorSession::removeHitTest(std::uint64_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"simulator\" holds no hit tests.");
}

std::uint64_t SimulatorSession::getNative(std::string_view) {
    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The runtime \"simulator\" runs in the engine, so it has no handles of the system.");
}

void SimulatorSession::close() noexcept {
    states.close();
}

void SimulatorSession::release() noexcept {
    runtime.forget(*this);
}

// The session tells its bounds once it runs, and only an app that has the focus steers the head, since the keyboard and the mouse belong to another window otherwise.
void SimulatorSession::update(core::Engine::AppState app, float delta) {
    if (!states.update(app)) {
        return;
    }

    clock += delta;
    if (!boundsReported) {
        boundsReported = true;
        states.report({.kind = SessionClient::EventKind::BoundsChanged, .state = states.getState()});
    }

    const input::Input* input = app == core::Engine::AppState::Active ? engine.findService<input::Input>() : nullptr;
    if (input != nullptr) {
        steerHead(*input, delta);
    } else {
        turn = {};
    }

    holdControllers(input);
}

// The motion of the mouse adds up until the next update, since the input of a frame arrives after the session began it.
void SimulatorSession::hear(const platform::Event& event) {
    if (event.type == platform::Event::Type::MouseLeave) {
        lastPointer.reset();
        return;
    }

    if (event.type != platform::Event::Type::MouseMove) {
        return;
    }

    if (!event.delta.isZero()) {
        turn += event.delta;
    } else if (lastPointer) {
        turn += event.position - *lastPointer;
    }

    lastPointer = event.position;
}

// While the right mouse button is down, and in the frame it lets go in, the mouse turns the head and the keys move it along the floor where it looks and up and down.
void SimulatorSession::steerHead(const input::Input& input, float delta) {
    const math::Vec2 motion = std::exchange(turn, math::Vec2{});
    if (!input.isMouseDown(input::MouseButton::Right) && !input.isMouseReleased(input::MouseButton::Right)) {
        return;
    }

    yaw -= motion.x * kLookSpeed;
    pitch = std::clamp(pitch - motion.y * kLookSpeed, -kMaxPitch, kMaxPitch);

    const float sideways = getKeyAxis(input, input::Key::A, input::Key::D);
    const float backward = getKeyAxis(input, input::Key::W, input::Key::S);
    const float upward = getKeyAxis(input, input::Key::Q, input::Key::E);
    const math::Vec3 along = math::Quat::fromAxisAngle(math::Vec3::up(), yaw).rotate({sideways, 0.0F, backward});
    head += (along + math::Vec3{0.0F, upward, 0.0F}) * (kMoveSpeed * delta);
}

// The controllers stand below and in front of the head, turned with the body. The right one aims at what the pointer shows, and the keys and the mouse press their buttons and push their thumbsticks.
void SimulatorSession::holdControllers(const input::Input* input) {
    const math::Quat body = math::Quat::fromAxisAngle(math::Vec3::up(), yaw);
    for (std::uint32_t index = 0; index < controllers.size(); ++index) {
        SessionClient::InputSource& controller = controllers[index];
        const float side = index == 0 ? -1.0F : 1.0F;
        const math::Vec3 grip = head + body.rotate({kRightGrip.x * side, kRightGrip.y, kRightGrip.z});
        math::Quat aim = body;
        if (index == 1 && input != nullptr && input->isMouseInside()) {
            const math::Vec3 direction = findPointerTarget(*input) - grip;
            if (direction.x != 0.0F || direction.z != 0.0F) {
                aim = math::Quat::lookRotation(direction);
            }
        }

        controller.grip = {.tracked = true, .pose = toSpace({.position = grip, .orientation = body}, base)};
        controller.aim = {.tracked = true, .pose = toSpace({.position = grip, .orientation = aim}, base)};
    }

    SessionClient::InputSource& left = controllers[0];
    SessionClient::InputSource& right = controllers[1];
    if (input == nullptr) {
        for (SessionClient::InputSource& controller : controllers) {
            controller.trigger = 0.0F;
            controller.squeeze = 0.0F;
            controller.thumbstick = {};
            controller.buttons = 0;
        }

        return;
    }

    left.trigger = input->isKeyDown(input::Key::F) ? 1.0F : 0.0F;
    left.thumbstick = {getKeyAxis(*input, input::Key::Left, input::Key::Right), getKeyAxis(*input, input::Key::Down, input::Key::Up)};
    left.buttons = (left.trigger > 0.0F ? Session::kTrigger : 0U) | (input->isKeyDown(input::Key::M) ? Session::kMenu : 0U);
    right.trigger = input->isMouseDown(input::MouseButton::Left) || input->isMousePressed(input::MouseButton::Left) ? 1.0F : 0.0F;
    right.squeeze = input->isKeyDown(input::Key::G) ? 1.0F : 0.0F;
    right.thumbstick = {getKeyAxis(*input, input::Key::J, input::Key::L), getKeyAxis(*input, input::Key::K, input::Key::I)};
    right.buttons = (right.trigger > 0.0F ? Session::kTrigger : 0U) | (right.squeeze > 0.0F ? Session::kSqueeze : 0U) | (input->isKeyDown(input::Key::Digit1) ? Session::kPrimary : 0U) | (input->isKeyDown(input::Key::Digit2) ? Session::kSecondary : 0U);
}

// The pointer picks the eye of the half of the window it is over and a point at the distance of the aim along its ray through that eye.
math::Vec3 SimulatorSession::findPointerTarget(const input::Input& input) const {
    const math::Vec2 eye = getEyeSize();
    const math::Vec2 pointer = input.getMouseFramebufferPosition();
    const std::uint32_t index = pointer.x < eye.x ? 0 : 1;
    if (eye.x <= 0.0F || eye.y <= 0.0F) {
        return getEyePosition(index) + getHeadRotation().rotate(math::Vec3::forward()) * kAimDistance;
    }

    const math::Vec4 edges = getEdges();
    const float x = (pointer.x - eye.x * static_cast<float>(index)) / eye.x * 2.0F - 1.0F;
    const float y = 1.0F - pointer.y / eye.y * 2.0F;
    const math::Vec3 direction = math::Vec3{x * std::tan(edges.y), y * std::tan(edges.z), -1.0F}.getNormalized();
    return getEyePosition(index) + getHeadRotation().rotate(direction) * kAimDistance;
}

math::Vec3 SimulatorSession::getEyePosition(std::uint32_t index) const {
    const float side = index == 0 ? -0.5F : 0.5F;
    return head + getHeadRotation().rotate({side * kEyeSpacing, 0.0F, 0.0F});
}

math::Quat SimulatorSession::getHeadRotation() const {
    return math::Quat::fromAxisAngle(math::Vec3::up(), yaw) * math::Quat::fromAxisAngle(math::Vec3::right(), pitch);
}

// The floor holds the spaces `localFloor`, `stage` and `unbounded` at its origin, `local` at the height of the eyes above it and `viewer` at the head.
SessionClient::Pose SimulatorSession::getSpacePose(SessionClient::Space space) const {
    if (space == SessionClient::Space::Viewer) {
        return {.position = head, .orientation = getHeadRotation()};
    }

    if (space == SessionClient::Space::Local) {
        return {.position = {0.0F, kEyeHeight, 0.0F}, .orientation = math::Quat::identity()};
    }

    return {.position = math::Vec3(), .orientation = math::Quat::identity()};
}

SessionClient::Pose SimulatorSession::toSpace(const SessionClient::Pose& pose, SessionClient::Space space) const {
    const SessionClient::Pose origin = getSpacePose(space);
    const math::Quat inverse = origin.orientation.getInverse();
    return {.position = inverse.rotate(pose.position - origin.position), .orientation = inverse * pose.orientation};
}

// Each eye takes the vertical field of view and the shape of its half of the window.
math::Vec4 SimulatorSession::getEdges() const {
    const math::Vec2 eye = getEyeSize();
    const float aspect = eye.y > 0.0F ? eye.x / eye.y : 1.0F;
    const float top = kVerticalFieldOfView * 0.5F;
    const float right = std::atan(std::tan(top) * aspect);
    return {-right, right, top, -top};
}

math::Vec2 SimulatorSession::getEyeSize() const {
    const math::Vec2 size = engine.getWindow().getFramebufferSize();
    return {std::floor(std::max(size.x, 0.0F) * 0.5F), std::max(size.y, 0.0F)};
}

float SimulatorSession::getKeyAxis(const input::Input& input, input::Key negative, input::Key positive) noexcept {
    return (input.isKeyDown(positive) ? 1.0F : 0.0F) - (input.isKeyDown(negative) ? 1.0F : 0.0F);
}

// The runtime "simulator" draws no models of its own, so the controllers that it simulates show the model of Haylen.
void SimulatorSession::requestModels(std::span<const HaylenString>) noexcept {}

std::uint32_t SimulatorSession::getModelCount() noexcept {
    return 0;
}

SessionClient::Model SimulatorSession::getModel(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"simulator\" has no models of controllers.");
}

std::span<const std::byte> SimulatorSession::getModelData(std::uint64_t) {
    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The runtime \"simulator\" has no models of controllers.");
}

std::string_view SimulatorSession::getModelNodeName(std::uint64_t, std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The runtime \"simulator\" has no models of controllers.");
}

SessionClient::ModelNode SimulatorSession::getModelNode(std::uint64_t, std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The runtime \"simulator\" has no models of controllers.");
}

// The controllers that the runtime "simulator" simulates reach the actions through the controls of their sources of input.
std::uint32_t SimulatorSession::getActionCount() noexcept {
    return 0;
}

std::string_view SimulatorSession::getActionName(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"simulator\" reads no actions of the app itself.");
}

SessionClient::ActionState SimulatorSession::getActionState(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"simulator\" reads no actions of the app itself.");
}

} // namespace haylen::xr
