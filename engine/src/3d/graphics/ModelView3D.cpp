#include "3d/graphics/ModelView3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/graphics/CameraControl3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/ModelSounds3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/LoadState.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"

namespace haylen::graphics3d {

// A view that outlives the 3D graphics plugin lets its world, its model and its picture go as the plugin stops, so nothing of 3D outlives the renderer.
ModelView3D::ModelView3D(core::Engine& running) : engine(running), graphics(running.getService<Graphics3DPlugin>()) {
    stopping = graphics.getLifetime().onEnd([this] { release(); });
}

ModelView3D::~ModelView3D() {
    stopping.disconnect();
}

void ModelView3D::describe(ui::KindBuilder<ModelView3D>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("ModelView3D");
    builder.property<&ModelView3D::model>("model", {.invalidation = ui::Invalidation::kPaint, .flags = inspected});
    builder.property<&ModelView3D::anisotropy>("anisotropy", {.invalidation = ui::Invalidation::kPaint, .flags = inspected});
    builder.property<&ModelView3D::animation>("animation", {.flags = inspected});
    builder.property<&ModelView3D::background>("background", {.invalidation = ui::Invalidation::kPaint, .flags = inspected});
    builder.property<&ModelView3D::text>("text", {.invalidation = ui::Invalidation::kAccessibility});
}

// The picture of the model holds no transparent parts, since the colors of a render target are premultiplied by their alpha and its soft edges would show darker over what lies behind the view.
void ModelView3D::completeProperties(const ui::PropertyReader& reader) {
    if (background.a < 1.0F) {
        reader.fail("background", "must be an opaque color, since the model view draws its picture without transparent parts");
    }
}

math::Vec2 ModelView3D::measureContent(ui::LayoutContext&, const ui::Constraints&) {
    return {kNaturalSide, kNaturalSide};
}

// The mouse, a pen and a finger turn the camera from the moment they press the view, and two fingers pinch it.
ui::GestureInterest ModelView3D::getGestureInterest(const ui::PointerEvent&) const {
    return {.tap = true, .claim = true, .pinches = true};
}

void ModelView3D::render(ui::Context& context, const math::Rect2D& bounds) {
    if (model != shown || anisotropy != shownAnisotropy) {
        show(context);
    }

    if (!world) {
        return;
    }

    place();
    play();

    // A view that the clip of its pane hides takes no pointer and draws no model.
    const std::optional<math::Rect2D> clip = context.getClip();
    const bool visible = clip && clip->intersects(bounds);
    followItem(context, bounds, visible);

    CameraControl3D::Input input{.rotate = takeDrag(), .zoom = takeWheelSteps(context, bounds) + takePinchSteps()};
    if (const std::optional<ui::FocusDirection> direction = takeFocusDirection(context)) {
        input.rotate.x += direction == ui::FocusDirection::Right ? kKeyTurn : -kKeyTurn;
        context.playSound(ui::Theme::Sound::Step);
    }

    if (!visible) {
        return;
    }

    // A model that still loads or waits for its first placement in the render world keeps the frame incomplete, so the splash screen stays.
    if (!frame()) {
        engine.getFrames().markIncomplete();
        context.requestFrame();
        return;
    }

    draw(context, bounds, input);
}

// Every model shows in a world of its own, so a change of model drops the world of the one before it with everything it held.
void ModelView3D::show(ui::Context& context) {
    release();
    shown = model;
    shownAnisotropy = anisotropy;
    if (model.empty()) {
        invalidatePaint();
        return;
    }

    world = engine.getService<nodes::NodesPlugin>().createWorld();
    renderWorld = graphics.getRenderWorld(*world);
    renderWorld->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = math::Color::fromHex(0xFF9EBDFFU), .groundColor = math::Color::fromHex(0xFF524538U), .intensity = 0.9F});
    renderWorld->addLight({.type = lighting3d::Light3D::Type::Directional, .color = math::Color::fromHex(0xFFFFF2DBU), .intensity = 3.0F, .direction = {-0.6F, -2.0F, -0.9F}, .castsShadows = true});
    camera = graphics.makeCamera();
    camera.fieldOfView = kFieldOfView;
    camera.clear = Camera3D::Clear::Depth;

    const core::Json options = anisotropy ? core::Json{{"anisotropy", *anisotropy}} : core::Json::object();
    loading = engine.getAssets().loadAsync<Model3D>("model3d", model, {.options = options, .cancellation = getLifetime()});
    // clang-format off
    loading->onDone([&context](const assets::Handle<Model3D>&) {
        context.requestFrame();
    }, getLifetime());
    // clang-format on
    invalidatePaint();
}

void ModelView3D::place() {
    if (!loading || loading->getState() == assets::LoadState::Loading) {
        return;
    }

    const assets::Handle<Model3D> done = *std::exchange(loading, std::nullopt);
    if (const assets::LoadError* error = done.getError()) {
        throw std::runtime_error(std::format("The model view could not show the model \"{}\". {}", model, error->what()));
    }

    const Model3D& loaded = done.get();
    root = graphics.instantiate(loaded, *world->getTree<nodes3d::NodeTree3D>(), {}, {});
    if (const std::shared_ptr<ModelSounds3D> sounds = graphics.getSounds(root)) {
        sounds->setVolume(0.0F);
    }

    if (loaded.getMeshes().empty()) {
        framed = math::Sphere3D{.center = {}, .radius = 1.0F};
    }
}

// The animation that the view names plays in a loop, or the first one of the model while it names none, and a model without animations holds still.
void ModelView3D::play() {
    if (!root.isValid() || animation == played) {
        return;
    }

    const animation3d::Animation3DPlugin* animations = engine.findService<animation3d::Animation3DPlugin>();
    const nodes::Component component = animations != nullptr ? root.findComponent(animations->getAnimatorType()) : nodes::Component();
    played = animation;
    if (!component.isValid()) {
        return;
    }

    animation3d::Animator3D animator(component);
    const std::string clip = animation.empty() && !animator.getClips().empty() ? animator.getClips().front()->getName() : animation;
    animator.setLoop(animation::Loop::Loop);
    animator.setClip(clip);
}

// The sphere holds the spheres of every instance of the model as the render world first placed them, so the camera frames the whole model at any turn.
bool ModelView3D::frame() {
    if (framed) {
        return true;
    }

    const RenderWorld3D::Instances instances = renderWorld->getInstances();
    if (!root.isValid() || instances.bounds.empty()) {
        return false;
    }

    math::Box3D box = instances.bounds.front().getBounds();
    for (const math::Sphere3D& sphere : instances.bounds) {
        box = box.merged(sphere.getBounds());
    }

    framed = math::Sphere3D{.center = box.getCenter(), .radius = std::max(box.getHalfExtents().getLength(), 0.001F)};
    return true;
}

// The orbit starts above the front right of the model at the distance that frames it whole, and a new aspect frames it again at the zoom and the turn that the camera had.
void ModelView3D::orbit(float aspect) {
    if (control && aspect == orbitAspect) {
        return;
    }

    const float framing = CameraControl3D::getFramingDistance(camera, *framed, aspect, kPadding);
    const float zoom = control ? control->getDistance() / framingDistance : 1.0F;
    if (!control) {
        camera.position = framed->center + kStartSide.getNormalized() * framing;
        camera.lookAt(framed->center);
    }

    const OrbitControl3D::Options options{
        .target = framed->center,
        .distance = framing * zoom,
        .minDistance = framing / kMaxZoom,
        .maxDistance = framing / kMinZoom,
        .minPitch = -kMaxPitch,
        .maxPitch = kMaxPitch,
    };
    control.emplace(options);
    control->attach(camera);
    control->setDistance(framing * zoom);
    orbitAspect = aspect;
    framingDistance = framing;
}

void ModelView3D::release() noexcept {
    loading.reset();
    root = {};
    renderWorld.reset();
    world.reset();
    framed.reset();
    played.reset();
    control.reset();
    target = {};
}

// The view takes the focus as one item, which a press of the view focuses, and stays a target of the focus while a scroll hides it, so the focus scrolls it into view.
void ModelView3D::followItem(ui::Context& context, const math::Rect2D& bounds, bool visible) {
    const ui::ItemStack::Id viewId = context.getId("##modelView3d");
    ui::FocusNavigator& focus = context.getFocus();
    focus.addTarget(viewId, bounds);
    if (visible) {
        context.addPointerPart(bounds, viewId, true);
    }

    const std::optional<ui::PointerState::Press>& press = getPointerState().getPress();
    if (press) {
        context.focusPress(*press, viewId, bounds);
    }

    if (takeFocusRequest()) {
        focus.focus(viewId, bounds);
    }
}

// The vertical wheel and the trackpad zoom in as they scroll up and out as they scroll down, and the area of the wheel reaches its top end at the nearest distance.
float ModelView3D::takeWheelSteps(ui::Context& context, const math::Rect2D& bounds) {
    if (!control || control->getOptions().zoomSpeed <= 0.0F) {
        return 0.0F;
    }

    const OrbitControl3D::Options& options = control->getOptions();
    const double step = -std::log(1.0 - static_cast<double>(options.zoomSpeed));
    const double maximum = std::log(static_cast<double>(options.maxDistance / options.minDistance)) / step * kWheelStep;
    const double position = std::log(static_cast<double>(control->getDistance() / options.minDistance)) / step * kWheelStep;
    const ui::ItemStack::Id zoomId = context.getId("##zoom");
    const ui::Context::WheelScroll wheel = context.takeWheel(zoomId, bounds, false, position, maximum, getPointerState().isOver());
    return wheel.distance / kWheelStep;
}

// Two fingers zoom by how much farther apart they are than in the last frame, so the model grows as the fingers spread.
float ModelView3D::takePinchSteps() {
    const ui::PointerState& state = getPointerState();
    if (!state.isPinched() || !control || control->getOptions().zoomSpeed <= 0.0F) {
        pinched.reset();
        return 0.0F;
    }

    const std::array<math::Vec2, 2> fingers{state.getPress()->position, state.getPartner()->position};
    const std::optional<std::array<math::Vec2, 2>> last = std::exchange(pinched, fingers);
    if (!last) {
        return 0.0F;
    }

    const float before = ((*last)[1] - (*last)[0]).getLength();
    const float after = (fingers[1] - fingers[0]).getLength();
    if (before <= 0.0F || after <= 0.0F) {
        return 0.0F;
    }

    return std::log(before / after) / std::log(1.0F - control->getOptions().zoomSpeed);
}

// A pointer that holds the view turns the camera by the distance it moved since the last frame, or since it went down in the first one: across around the model, and down to look from higher above it.
math::Vec2 ModelView3D::takeDrag() {
    const std::optional<ui::PointerState::Press>& press = getPointerState().getPress();
    if (!press || !press->isHeld() || getPointerState().isPinched()) {
        grabbed.reset();
        return {};
    }

    const math::Vec2 moved = grabbed ? press->position - *grabbed : (press->began ? press->position - press->start : math::Vec2{});
    grabbed = press->position;
    return moved;
}

// The picture takes the pixels that the view covers on the screen, up to `kMaxSide` on a side, and the view asks for frames while the camera eases toward where the input sent it.
void ModelView3D::draw(ui::Context& context, const math::Rect2D& bounds, const CameraControl3D::Input& input) {
    const math::Vec2 scale = context.getReshape().scale;
    const math::Vec2 density = context.getBackend().getDensity();
    const int width = std::clamp(static_cast<int>(std::lround(bounds.width * std::fabs(scale.x) * density.x)), 1, kMaxSide);
    const int height = std::clamp(static_cast<int>(std::lround(bounds.height * std::fabs(scale.y) * density.y)), 1, kMaxSide);
    if (!target.isValid() || target.getTexture().getSize() != math::Vec2{static_cast<float>(width), static_cast<float>(height)}) {
        target = engine.getGraphics().createRenderTarget(width, height, {.filter = graphics::Texture::Filter::Linear}, {.announcesLoss = false});
        invalidatePaint();
    }

    orbit(static_cast<float>(width) / static_cast<float>(height));
    const math::Vec3 position = camera.position;
    const math::Quat rotation = camera.rotation;
    control->update(camera, input, context.getDeltaSeconds());
    if (camera.position != position || camera.rotation != rotation) {
        context.requestFrame();
    }

    const float distance = (camera.position - framed->center).getLength();
    camera.nearPlane = distance * 0.01F;
    camera.farPlane = distance + framed->radius * 2.0F;

    graphics::FrameComposer& composer = engine.getFrameComposer();
    composer.beginCapture(target, background);
    try {
        engine.getService<Renderer3D>().render(renderWorld, camera);
    } catch (...) {
        composer.endCapture();
        throw;
    }

    composer.endCapture();
}

bool ModelView3D::describeAccessibility(ui::Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Image;
    element.label.assign(context.getText(text));
    return true;
}

// The background covers the view while the model loads, and the picture of the model covers it once drawn.
void ModelView3D::paint(ui::PaintContext& paintContext, ui::Painter& painter) {
    const math::Rect2D& bounds = paintContext.getContent();
    painter.drawShape({.bounds = bounds, .color = background});
    if (target.isValid()) {
        painter.drawImage(target.getTexture(), bounds);
    }
}

} // namespace haylen::graphics3d
