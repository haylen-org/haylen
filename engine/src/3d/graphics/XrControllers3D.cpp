#include "haylen/3d/graphics/XrControllers3D.hpp"

#include <cmath>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/graphics/XrRuntimeModels3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

void XrControllers3D::Options::check() const {
    if (!std::isfinite(rayLength) || rayLength <= 0.0F) {
        throw std::invalid_argument("The rays of the controllers need a length in meters above 0.");
    }

    math::ColorCheck::check(color, "color", "the controllers of XR");
    math::ColorCheck::check(activeColor, "activeColor", "the controllers of XR");
    math::ColorCheck::check(beamColor, "beamColor", "the controllers of XR");
}

XrControllers3D::XrControllers3D(graphics::Device& graphics, core::JobSystem& jobs, const graphics::ImageDecoders& decoders, const Shaders3D& shaders, std::shared_ptr<RenderWorld3D> target, const Options& value) : device(graphics), world(std::move(target)), options(value) {
    if (world == nullptr) {
        throw std::invalid_argument("The controllers of XR need a world to draw into.");
    }

    options.check();
    runtimeModels = std::make_unique<XrRuntimeModels3D>(device, jobs, decoders, shaders, world);
}

XrControllers3D::~XrControllers3D() {
    for (const Controller& controller : controllers) {
        removeController(controller);
    }
}

void XrControllers3D::setOptions(const Options& value) {
    value.check();
    options = value;
}

// The model is made of simple shapes in the space of the grip, where the controller runs along the negative z axis and its face points up, with the buttons on the side of the thumb of its hand.
void XrControllers3D::prepare() {
    if (meshes[0].isValid()) {
        return;
    }

    const auto make = [this](const MeshData3D& data) { return Mesh3D::create(device, data, {.contour = false}); };
    meshes[static_cast<std::size_t>(Part::Body)] = make(Primitives3D::capsule({.radius = 0.017F, .height = 0.12F, .radialSegments = 24, .capSegments = 6}));
    meshes[static_cast<std::size_t>(Part::Ring)] = make(Primitives3D::torus({.radius = 0.04F, .tube = 0.005F, .radialSegments = 12, .tubularSegments = 40}));
    meshes[static_cast<std::size_t>(Part::Trigger)] = make(Primitives3D::box({.size = {0.01F, 0.022F, 0.014F}}));
    meshes[static_cast<std::size_t>(Part::Squeeze)] = make(Primitives3D::box({.size = {0.008F, 0.03F, 0.04F}}));
    meshes[static_cast<std::size_t>(Part::Thumbstick)] = make(Primitives3D::cylinder({.topRadius = 0.007F, .bottomRadius = 0.005F, .height = 0.012F, .radialSegments = 20}));
    meshes[static_cast<std::size_t>(Part::Primary)] = make(Primitives3D::cylinder({.topRadius = 0.005F, .bottomRadius = 0.005F, .height = 0.004F, .radialSegments = 16}));
    meshes[static_cast<std::size_t>(Part::Secondary)] = meshes[static_cast<std::size_t>(Part::Primary)];
    meshes[static_cast<std::size_t>(Part::Menu)] = make(Primitives3D::cylinder({.topRadius = 0.0035F, .bottomRadius = 0.0035F, .height = 0.003F, .radialSegments = 12}));
    beamMesh = make(Primitives3D::cylinder({.topRadius = kBeamRadius, .bottomRadius = kBeamRadius, .height = 1.0F, .radialSegments = 8, .capped = false}));
    dotMesh = make(Primitives3D::icosphere({.radius = kDotRadius, .subdivisions = 2}));
    material = Material3D::create({.model = Material3D::Model::Unlit, .baseColor = math::Color::white()});
    beamMaterial = Material3D::create({.model = Material3D::Model::Unlit, .baseColor = math::Color::white(), .alphaMode = Material3D::AlphaMode::Blend});
}

void XrControllers3D::update(xr::Session& session, const Camera3D& camera) {
    if (delivering) {
        throw std::logic_error("The controllers of XR update once in a frame, never from a listener of their rays.");
    }

    for (Controller& controller : controllers) {
        controller.seen = false;
    }

    rays.clear();
    aims.clear();
    events.clear();
    if (session.isRunning()) {
        prepare();
        runtimeModels->update(session, camera, options.models, options.layers);
        for (const xr::Session::InputSource& source : session.getInputSources()) {
            const xr::Session::Pose& aim = source.state.aim.pose;
            const math::Vec3 origin = camera.position + camera.rotation.rotate(aim.position);
            const math::Vec3 direction = camera.rotation.rotate(aim.orientation.rotate(math::Vec3::forward()));
            Ray& cast = rays.emplace_back(Ray{.source = source.state.id, .ray = {origin, direction, options.rayLength}});
            cast.hit = world->raycast(cast.ray, {.layers = options.rayLayers});
            Controller& controller = findController(source.state.id);
            controller.seen = true;
            place(controller, source, camera, cast);
            trackRay(controller, source, cast);
        }
    }

    // The instances of a source that left leave the world with it, and its ray leaves its mesh and lets go of its presses.
    for (Controller& controller : controllers) {
        if (!controller.seen) {
            leaveRay(controller);
            removeController(controller);
        }
    }

    std::erase_if(controllers, [](const Controller& controller) { return !controller.seen; });
    if (!session.isRunning()) {
        runtimeModels->clear();
    }

    deliver();
}

core::Connection XrControllers3D::onRay(RaySignal::Slot slot, RaySignal::Options connection) {
    return listeners.connect(std::move(slot), std::move(connection));
}

// The listeners hear a copy of the events, which the next update reuses, so they never see a list that changes under them.
void XrControllers3D::deliver() {
    delivering = true;
    try {
        point();
        delivered.assign(events.begin(), events.end());
        for (const RayEvent& event : delivered) {
            listeners.emit(event);
        }
    } catch (...) {
        delivering = false;
        throw;
    }

    delivering = false;
}

bool XrControllers3D::send(const Aim& aim, ui::PointerEvent::Kind kind, bool hovering) const {
    return world->point({.id = aim.source, .kind = kind, .device = ui::PointerEvent::Device::Pen, .hovering = hovering}, aim.ray, {.layers = options.rayLayers});
}

// The rays reach the parts of the world before the listeners hear of them, so the event of a press tells whether a part took it.
void XrControllers3D::point() {
    using Kind = ui::PointerEvent::Kind;
    for (std::size_t index = 0; index < aims.size(); ++index) {
        const Aim aim = aims[index];
        if (aim.gone) {
            static_cast<void>(send(aim, Kind::Leave, true));
            continue;
        }

        static_cast<void>(send(aim, Kind::Move, !aim.wasDown));
        if (aim.down == aim.wasDown) {
            continue;
        }

        const bool taken = send(aim, aim.down ? Kind::Down : Kind::Up, false);
        for (RayEvent& event : events) {
            if (event.source == aim.source && event.type == RayEvent::Type::Press && event.button == RayEvent::Button::Trigger) {
                event.taken = taken;
            }
        }
    }
}

void XrControllers3D::trackRay(Controller& controller, const xr::Session::InputSource& source, const Ray& cast) {
    controller.ray = cast.ray;
    const MeshInstance3D met = cast.hit ? cast.hit->instance : MeshInstance3D{};
    if (controller.hovered.isValid() && controller.hovered != met) {
        events.push_back({.type = RayEvent::Type::Leave, .source = controller.source, .ray = cast.ray, .instance = controller.hovered});
        controller.hovered = {};
    }

    if (met.isValid()) {
        const bool entered = controller.hovered != met;
        if (entered || controller.hoveredPoint != cast.hit->point) {
            events.push_back({.type = entered ? RayEvent::Type::Enter : RayEvent::Type::Move, .source = controller.source, .ray = cast.ray, .instance = met, .hit = cast.hit});
        }

        controller.hovered = met;
        controller.hoveredPoint = cast.hit->point;
    }

    const std::uint32_t buttons = source.state.buttons;
    aims.push_back({.source = controller.source, .ray = cast.ray, .wasDown = (controller.buttons & xr::Session::kTrigger) != 0, .down = (buttons & xr::Session::kTrigger) != 0});
    for (std::size_t index = 0; index < kRayButtons.size(); ++index) {
        const std::uint32_t button = kRayButtons[index];
        const bool down = (buttons & button) != 0;
        const bool wasDown = (controller.buttons & button) != 0;
        if (down && !wasDown) {
            controller.pressed[index] = met;
            events.push_back({.type = RayEvent::Type::Press, .source = controller.source, .button = static_cast<RayEvent::Button>(index), .ray = cast.ray, .instance = met, .hit = cast.hit});
        } else if (!down && wasDown) {
            const MeshInstance3D held = std::exchange(controller.pressed[index], MeshInstance3D{});
            const std::optional<RenderWorld3D::Hit> still = held.isValid() && held == met ? cast.hit : std::nullopt;
            events.push_back({.type = RayEvent::Type::Release, .source = controller.source, .button = static_cast<RayEvent::Button>(index), .ray = cast.ray, .instance = held, .hit = still});
        }
    }

    controller.buttons = buttons & (xr::Session::kTrigger | xr::Session::kSqueeze);
}

void XrControllers3D::leaveRay(Controller& controller) {
    aims.push_back({.source = controller.source, .ray = controller.ray, .gone = true});
    if (controller.hovered.isValid()) {
        events.push_back({.type = RayEvent::Type::Leave, .source = controller.source, .ray = controller.ray, .instance = controller.hovered});
        controller.hovered = {};
    }

    for (std::size_t index = 0; index < kRayButtons.size(); ++index) {
        if ((controller.buttons & kRayButtons[index]) != 0) {
            const MeshInstance3D held = std::exchange(controller.pressed[index], MeshInstance3D{});
            events.push_back({.type = RayEvent::Type::Release, .source = controller.source, .button = static_cast<RayEvent::Button>(index), .ray = controller.ray, .instance = held});
        }
    }

    controller.buttons = 0;
}

XrControllers3D::Controller& XrControllers3D::findController(std::uint64_t source) {
    for (Controller& controller : controllers) {
        if (controller.source == source) {
            return controller;
        }
    }

    Controller& added = controllers.emplace_back(Controller{.source = source});
    for (std::size_t index = 0; index < kParts; ++index) {
        added.parts[index] = world->add({.mesh = meshes[index], .materials = {material}, .tint = options.color, .layers = options.layers, .castsShadows = false, .visible = false});
    }

    added.beam = world->add({.mesh = beamMesh, .materials = {beamMaterial}, .tint = options.beamColor, .layers = options.layers, .castsShadows = false, .visible = false});
    added.dot = world->add({.mesh = dotMesh, .materials = {material}, .tint = options.activeColor, .layers = options.layers, .castsShadows = false, .visible = false});
    return added;
}

void XrControllers3D::place(Controller& controller, const xr::Session::InputSource& source, const Camera3D& camera, const Ray& cast) {
    const xr::Session::Pose& pose = source.state.grip.pose;
    const math::Vec3 position = camera.position + camera.rotation.rotate(pose.position);
    const math::Mat4 grip = math::Mat4::compose(position, camera.rotation * pose.orientation, {1.0F, 1.0F, 1.0F});
    placeModel(controller, source, grip);
    placeRay(controller, source, cast);
}

// A tracked hand, a source without a grip, a source whose grip the runtime lost and a source whose hand shows the model of the runtime show no model of Haylen.
void XrControllers3D::placeModel(Controller& controller, const xr::Session::InputSource& source, const math::Mat4& grip) {
    const bool shown = options.models && source.state.hasGrip && source.state.grip.tracked && !source.state.hand && !runtimeModels->hasModel(source.state.handedness);
    for (std::size_t index = 0; index < kParts; ++index) {
        const MeshInstance3D part = controller.parts[index];
        world->setVisible(part, shown);
        if (!shown) {
            continue;
        }

        const auto kind = static_cast<Part>(index);
        world->setLayers(part, options.layers);
        world->setTransform(part, grip * getPartTransform(kind, source));
        world->setTint(part, isPartActive(kind, source) ? options.activeColor : options.color);
    }
}

// Only a controller or a hand that points draws its beam, while the head and a finger on a screen show the dot alone, where their ray meets a mesh.
void XrControllers3D::placeRay(Controller& controller, const xr::Session::InputSource& source, const Ray& cast) {
    const bool pointing = source.state.targetRayMode == xr::Session::TargetRayMode::TrackedPointer && source.state.aim.tracked;
    const bool beam = options.beams && pointing;
    world->setVisible(controller.beam, beam);
    if (beam) {
        world->setLayers(controller.beam, options.layers);
        world->setTint(controller.beam, options.beamColor);
        const float length = cast.hit ? cast.hit->distance : cast.ray.length;
        const math::Vec3 middle = cast.ray.origin + cast.ray.direction * (length * 0.5F);
        world->setTransform(controller.beam, math::Mat4::compose(middle, math::Quat::between(math::Vec3::up(), cast.ray.direction), {1.0F, length, 1.0F}));
    }

    const bool dot = options.beams && cast.hit.has_value();
    world->setVisible(controller.dot, dot);
    if (dot) {
        world->setLayers(controller.dot, options.layers);
        world->setTint(controller.dot, options.activeColor);
        world->setTransform(controller.dot, math::Mat4::compose(cast.hit->point, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    }
}

math::Mat4 XrControllers3D::getPartTransform(Part part, const xr::Session::InputSource& source) {
    const xr::SessionClient::InputSource& state = source.state;
    const float side = state.handedness == xr::Session::Handedness::Left ? 1.0F : -1.0F;
    const auto at = [](math::Vec3 position, math::Quat rotation) { return math::Mat4::compose(position, rotation, {1.0F, 1.0F, 1.0F}); };
    const auto pressed = [&state](std::uint32_t button) { return (state.buttons & button) != 0 ? kButtonTravel : 0.0F; };
    switch (part) {
    case Part::Body:
        return at({0.0F, -0.012F, 0.02F}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi * 0.5F));
    case Part::Ring:
        return at({0.0F, 0.01F, -0.055F}, math::Quat::fromAxisAngle(math::Vec3::right(), -0.6F));
    case Part::Trigger:
        return at({0.0F, -0.024F, -0.04F}, math::Quat::fromAxisAngle(math::Vec3::right(), state.trigger * kTriggerTurn));
    case Part::Squeeze:
        return at({side * (0.016F - state.squeeze * 0.003F), -0.02F, 0.012F}, math::Quat::identity());
    case Part::Thumbstick: {
        const math::Quat tilt = math::Quat::fromAxisAngle(math::Vec3::right(), -state.thumbstick.y * kThumbstickTilt) * math::Quat::fromAxisAngle(math::Vec3::forward(), state.thumbstick.x * kThumbstickTilt);
        return at({0.0F, 0.02F - pressed(xr::Session::kThumbstick), -0.025F}, tilt);
    }
    case Part::Primary:
        return at({side * 0.012F, 0.017F - pressed(xr::Session::kPrimary), -0.004F}, math::Quat::identity());
    case Part::Secondary:
        return at({side * 0.012F, 0.017F - pressed(xr::Session::kSecondary), 0.009F}, math::Quat::identity());
    case Part::Menu:
        return at({-side * 0.012F, 0.016F - pressed(xr::Session::kMenu), 0.002F}, math::Quat::identity());
    }

    return math::Mat4::identity();
}

// A part lights up while a finger presses or touches its control.
bool XrControllers3D::isPartActive(Part part, const xr::Session::InputSource& source) const noexcept {
    const xr::SessionClient::InputSource& state = source.state;
    const auto down = [&state](std::uint32_t button) { return ((state.buttons | state.touches) & button) != 0; };
    switch (part) {
    case Part::Body:
    case Part::Ring:
        return false;
    case Part::Trigger:
        return state.trigger > 0.0F || down(xr::Session::kTrigger);
    case Part::Squeeze:
        return state.squeeze > 0.0F || down(xr::Session::kSqueeze);
    case Part::Thumbstick:
        return state.thumbstick.x != 0.0F || state.thumbstick.y != 0.0F || down(xr::Session::kThumbstick);
    case Part::Primary:
        return down(xr::Session::kPrimary);
    case Part::Secondary:
        return down(xr::Session::kSecondary);
    case Part::Menu:
        return down(xr::Session::kMenu);
    }

    return false;
}

void XrControllers3D::removeController(const Controller& controller) {
    for (const MeshInstance3D part : controller.parts) {
        removeInstance(part);
    }

    removeInstance(controller.beam);
    removeInstance(controller.dot);
}

void XrControllers3D::removeInstance(MeshInstance3D instance) {
    if (world->contains(instance)) {
        world->remove(instance);
    }
}

} // namespace haylen::graphics3d
