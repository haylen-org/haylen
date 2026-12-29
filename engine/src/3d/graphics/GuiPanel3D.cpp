#include "haylen/3d/graphics/GuiPanel3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "3d/graphics/BillboardInstance3D.hpp"
#include "3d/graphics/BillboardKit3D.hpp"
#include "3d/graphics/GuiPanelShape3D.hpp"
#include "3d/graphics/GuiPanels3D.hpp"
#include "3d/graphics/WorldPointers3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/xr/Layer.hpp"
#include "haylen/xr/Session.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

struct GuiPanel3D::State {
    State(std::shared_ptr<GuiPanels3D> sharedPanels, const Options& value) : panels(std::move(sharedPanels)), options(value), shape(value.size, value.curveRadius), inverse(invert(value.transform)) {}

    // How the view of the last frame that lies on top on the screen shows the panel.
    struct Sight {
        Camera3D camera;
        math::Rect2D destination{};
        int order = 0;
        std::uint64_t frame = 0;
    };

    // The most pixels of a unit of the UI that a panel takes before a view showed it.
    static constexpr float kFirstDensity = 1.0F;

    // The least pixels of a unit of the UI, which a panel keeps however far it lies.
    static constexpr float kLeastDensity = 0.125F;

    // The size of the surface in units of the UI.
    [[nodiscard]] math::Vec2 getUnits() const noexcept {
        return options.size * options.unitsPerMeter;
    }
    [[nodiscard]] float limit(float wanted) const noexcept;
    [[nodiscard]] ui::Surface::Options makeSurface(float wanted) const noexcept;
    [[nodiscard]] Billboard3D makeBillboard() const noexcept;
    [[nodiscard]] math::Vec3 toWorld(math::Vec2 point) const noexcept;

    // The inverse of the transform of a panel, or nothing for a transform that squashes it flat, as a panel that grows from a scale of 0 has.
    [[nodiscard]] static std::optional<math::Mat4> invert(const math::Mat4& transform);

    // Where the ray meets the front of the panel in meters from its top left corner, or nothing, as on a panel that is squashed flat.
    [[nodiscard]] std::optional<math::Vec2> findPlace(const math::Ray3D& ray, bool unbounded) const noexcept;

    std::shared_ptr<GuiPanels3D> panels;
    Options options;
    GuiPanelShape3D shape;
    std::optional<math::Mat4> inverse;
    std::shared_ptr<ui::Surface> surface;
    core::LifetimeSource life;
    Mesh3D mesh;
    BillboardInstance3D instance;
    std::shared_ptr<const Material3D> material;
    std::uint32_t texture = 0;
    std::optional<Sight> sight;
    float density = kFirstDensity;
    float seenDensity = 0.0F;
    bool seen = false;
    bool changed = true;
    std::shared_ptr<xr::Layer> layer;
};

void GuiPanel3D::Options::check() const {
    GuiPanelShape3D::check(size, curveRadius);
    if (!(std::isfinite(unitsPerMeter) && unitsPerMeter > 0.0F)) {
        throw std::invalid_argument("The units per meter of a panel of the world must be a finite number above 0.");
    }

    if (!(std::isfinite(resolution) && resolution >= 0.0F)) {
        throw std::invalid_argument("The resolution of a panel of the world, the pixels in a unit of the UI, must be a finite number above 0, or 0 for the pixels that the views show.");
    }

    if (maxSide < 1 || maxSide > ui::Surface::kMaxSide) {
        throw std::invalid_argument(std::format("The longest side of the image of a panel of the world must be from 1 to {} pixels.", ui::Surface::kMaxSide));
    }

    if (renderOrder < Material3D::kMinRenderOrder || renderOrder > Material3D::kMaxRenderOrder) {
        throw std::invalid_argument(std::format("The render order of a panel of the world must be from {} to {}.", Material3D::kMinRenderOrder, Material3D::kMaxRenderOrder));
    }

    math::ColorCheck::check(clearColor, "clearColor", "a panel of the world");
    math::ColorCheck::check(color, "color", "a panel of the world");
    RenderWorld3D::checkTransform(transform);
}

float GuiPanel3D::State::limit(float wanted) const noexcept {
    const math::Vec2 units = getUnits();
    return std::min(std::max(wanted, kLeastDensity), static_cast<float>(options.maxSide) / std::max(units.x, units.y));
}

// The scale takes the whole pixels of the longer side, so the GUIs lay out in the same units along it at every resolution.
ui::Surface::Options GuiPanel3D::State::makeSurface(float wanted) const noexcept {
    const math::Vec2 units = getUnits();
    const float longest = std::max(units.x, units.y);
    const float scale = std::max(1.0F, std::round(longest * limit(wanted))) / longest;
    return {
        .width = std::max(1, static_cast<int>(std::round(units.x * scale))),
        .height = std::max(1, static_cast<int>(std::round(units.y * scale))),
        .pixelDensity = scale,
        .clear = options.clearColor,
        .mipmaps = panels->getEngine().getGraphics().getGpu().getCapabilities().getFormat(gpu::Device::PixelFormat::Rgba8).mipmaps,
    };
}

Billboard3D GuiPanel3D::State::makeBillboard() const noexcept {
    return {.depthTest = options.depthTest, .lit = options.lit, .toneMapped = options.toneMapped, .fog = options.fog, .renderOrder = options.renderOrder, .layers = options.layers, .castsShadows = options.castsShadows && !layer, .receivesShadows = options.receivesShadows, .visible = options.visible};
}

math::Vec3 GuiPanel3D::State::toWorld(math::Vec2 point) const noexcept {
    return options.transform.apply(shape.getPoint(point / options.unitsPerMeter));
}

std::optional<math::Mat4> GuiPanel3D::State::invert(const math::Mat4& transform) {
    return transform.isAffine() && transform.getLinear().isInvertible() ? std::optional(transform.getAffineInverse()) : std::nullopt;
}

std::optional<math::Vec2> GuiPanel3D::State::findPlace(const math::Ray3D& ray, bool unbounded) const noexcept {
    return inverse ? shape.findPlace({.origin = inverse->apply(ray.origin), .direction = inverse->applyVector(ray.direction)}, unbounded) : std::nullopt;
}

GuiPanel3D::GuiPanel3D(std::shared_ptr<GuiPanels3D> sharedPanels, const Options& value, core::Lifetime owner) {
    value.check();
    if (!sharedPanels || !sharedPanels->isRunning()) {
        throw std::logic_error("A panel of the world needs the UI and the 3D graphics, which run between the start and the stop of their plugins.");
    }

    state = std::make_unique<State>(std::move(sharedPanels), value);
    State& current = *state;
    current.surface = current.panels->getUi().createSurface(current.makeSurface(value.resolution > 0.0F ? value.resolution : State::kFirstDensity), std::move(owner));
    current.surface->setDecorative(value.decorative);
    current.surface->setScreenMap([this](math::Vec2 point) { return getScreenPoint(point); });
    current.density = current.surface->getPixelDensity();
    current.panels->add(*this);
}

GuiPanel3D::~GuiPanel3D() {
    removeLayer();
    state->surface->setScreenMap(nullptr);
    state->surface->close();
    state->panels->remove(*this);
}

const std::shared_ptr<ui::Surface>& GuiPanel3D::getSurface() const noexcept {
    return state->surface;
}

const GuiPanel3D::Options& GuiPanel3D::getOptions() const noexcept {
    return state->options;
}

void GuiPanel3D::setOptions(const Options& value) {
    value.check();
    State& current = *state;
    const Options before = std::exchange(current.options, value);
    current.inverse = State::invert(value.transform);
    current.surface->setDecorative(value.decorative);
    current.changed = true;
    if (before.size != value.size || before.curveRadius != value.curveRadius || before.interactive != value.interactive) {
        current.shape = GuiPanelShape3D(value.size, value.curveRadius);
        current.mesh = {};
    }

    if (current.panels->isRunning()) {
        const ui::Surface::Options shown = current.makeSurface(value.resolution > 0.0F ? value.resolution : current.density);
        current.surface->reshape(shown);
        current.density = shown.pixelDensity;
    }
}

void GuiPanel3D::setTransform(const math::Mat4& value) {
    RenderWorld3D::checkTransform(value);
    state->options.transform = value;
    state->inverse = State::invert(value);
    state->changed = true;
}

math::Vec3 GuiPanel3D::getWorldPoint(math::Vec2 point) const noexcept {
    return state->toWorld(point);
}

std::optional<math::Vec2> GuiPanel3D::findPoint(const math::Ray3D& ray) const {
    const std::optional<math::Vec2> place = state->findPlace(ray, false);
    return place ? std::optional(*place * state->options.unitsPerMeter) : std::nullopt;
}

std::optional<math::Vec2> GuiPanel3D::getScreenPoint(math::Vec2 point) const {
    const std::optional<State::Sight>& sight = state->sight;
    if (!sight || !state->panels->isRunning()) {
        return std::nullopt;
    }

    const math::Vec3 shown = sight->camera.project(state->toWorld(point), sight->destination);
    return shown.z > 0.0F && shown.isFinite() ? std::optional(math::Vec2{shown.x, shown.y}) : std::nullopt;
}

void GuiPanel3D::see(const RenderWorld3D::View& view) {
    State& current = *state;
    const Camera3D& camera = view.camera;
    if (!current.options.visible || (camera.layers & current.options.layers) == 0 || !current.panels->isRunning()) {
        return;
    }

    // An orthographic view shows a meter with the same pixels at every distance, so it has no nearest one.
    const bool flat = camera.projection == Camera3D::Projection::Orthographic;
    const math::Mat4 clip = camera.getProjectionMatrix(view.pixels, math::Mat4::DepthRange::ZeroToOne, false) * camera.getViewMatrix() * current.options.transform;
    const std::optional<float> pixels = current.shape.measure(clip, view.pixels, flat ? 0.0F : camera.nearPlane);
    if (!pixels) {
        return;
    }

    if (!current.surface->isVisible()) {
        current.panels->noticeStale();
    }

    current.seen = true;
    current.seenDensity = std::max(current.seenDensity, *pixels / current.options.unitsPerMeter);
    if (!view.screenOrder) {
        return;
    }

    current.panels->getPointers().noticeView(view);
    const std::uint64_t frame = current.panels->getFrame();
    if (!current.sight || current.sight->frame != frame || current.sight->order <= *view.screenOrder) {
        current.sight = State::Sight{.camera = camera, .destination = view.destination, .order = *view.screenOrder, .frame = frame};
    }
}

void GuiPanel3D::endViews() noexcept {
    std::optional<State::Sight>& sight = state->sight;
    if (sight && sight->frame != state->panels->getFrame()) {
        sight.reset();
    }
}

// The resolution moves in steps, up as soon as a view shows more pixels than the image has and down only once it shows less than half of them, so a camera that moves makes few images.
bool GuiPanel3D::settle() {
    State& current = *state;
    if (current.surface->isClosed()) {
        return false;
    }

    const bool seen = std::exchange(current.seen, false);
    const float wanted = std::exchange(current.seenDensity, 0.0F);
    const bool turned = current.surface->isVisible() != seen;
    current.surface->setVisible(seen);
    if (!seen || current.options.resolution > 0.0F) {
        return turned && seen;
    }

    const float step = std::exp2(std::ceil(2.0F * std::log2(std::max(wanted, State::kLeastDensity))) * 0.5F);
    const float chosen = current.limit(step);
    if (chosen <= current.density * 1.001F && chosen > current.density * 0.5F) {
        return turned;
    }

    const ui::Surface::Options shown = current.makeSurface(chosen);
    if (shown.width == static_cast<int>(current.surface->getPixelSize().x) && shown.height == static_cast<int>(current.surface->getPixelSize().y)) {
        return turned;
    }

    current.surface->reshape(shown);
    current.density = shown.pixelDensity;
    current.changed = true;
    return true;
}

bool GuiPanel3D::owns(MeshInstance3D instance) const noexcept {
    return state->instance.holds(instance);
}

bool GuiPanel3D::takesPointers(MeshInstance3D instance) const noexcept {
    return state->options.interactive && state->instance.holds(instance);
}

// A drag that left the panel goes on along its plane or its curve. A release that points nowhere on them, such as one toward the back, presses nothing.
bool GuiPanel3D::handlePointer(const ui::PointerEvent& event, const math::Ray3D& ray, const RenderWorld3D::Hit* hit) {
    using Kind = ui::PointerEvent::Kind;
    State& current = *state;
    if (!current.options.interactive || !current.panels->isRunning() || current.surface->isClosed()) {
        return false;
    }

    ui::Ui& ui = current.panels->getUi();
    ui::PointerEvent placed = event;
    if (event.kind != Kind::Leave && event.kind != Kind::Cancel) {
        const std::optional<math::Vec2> place = current.findPlace(ray, hit == nullptr);
        if (!place && (hit != nullptr || event.kind != Kind::Up)) {
            return false;
        }

        placed.kind = place ? event.kind : Kind::Cancel;
        placed.position = place.value_or(math::Vec2{}) * current.options.unitsPerMeter;
    }

    // A press that no item takes belongs to the app, so the surface hears that it ended.
    const bool taken = ui.pointer(*current.surface, placed);
    if (!taken && event.kind == Kind::Down && !current.surface->isClosed()) {
        placed.kind = Kind::Cancel;
        static_cast<void>(ui.pointer(*current.surface, placed));
    }

    if (taken && event.kind == Kind::Down && current.options.focusOnPress && !current.surface->isClosed()) {
        current.panels->focus(*current.surface);
    }

    return taken;
}

bool GuiPanel3D::updateLayer(xr::Session& session, const Camera3D& camera) {
    State& current = *state;
    if (current.options.curveRadius < 0.0F) {
        throw std::invalid_argument("A panel of the world that bends away from the viewer has no layer of XR. Give it a curve radius of 0 or above.");
    }

    if (!session.isRunning() || !current.options.visible || !current.inverse || current.surface->isClosed()) {
        removeLayer();
        return false;
    }

    // The axes of the transform give the turn of the layer and stretch its sizes, since a layer takes no scale.
    const math::Mat4 placed = camera.getWorldMatrix().getAffineInverse() * current.options.transform;
    const std::array<float, 16>& values = placed.values;
    const math::Vec3 right{values[0], values[1], values[2]};
    const math::Vec3 up{values[4], values[5], values[6]};
    const math::Vec3 scale{right.getLength(), up.getLength(), 0.0F};
    const math::Vec3 x = right / scale.x;
    const math::Vec3 z = math::Vec3::cross(x, up / scale.y).getNormalized();
    const math::Vec3 y = math::Vec3::cross(z, x);
    const bool curved = current.options.curveRadius > 0.0F;
    const math::Vec2 size{current.options.size.x * scale.x, current.options.size.y * scale.y};
    const math::Vec2 pixels = current.surface->getPixelSize();

    xr::Layer::Shape shape = xr::Layer::getDefaultShape(curved ? xr::Layer::Kind::Cylinder : xr::Layer::Kind::Quad, session.getSpace());
    shape.pose.position = {values[12], values[13], values[14]};
    shape.pose.orientation = math::Quat::fromMatrix(math::Mat3::fromColumns(x, y, z));
    shape.pixelWidth = static_cast<std::uint32_t>(pixels.x);
    shape.pixelHeight = static_cast<std::uint32_t>(pixels.y);
    if (curved) {
        // The pose of a cylinder is that of its axis, which stands a radius in front of the middle of the panel.
        shape.radius = current.options.curveRadius * scale.x;
        shape.centralAngle = current.options.size.x / current.options.curveRadius;
        shape.aspectRatio = size.x / size.y;
        shape.pose.position = shape.pose.position + z * shape.radius;
    } else {
        shape.width = size.x;
        shape.height = size.y;
    }

    const bool fits = current.layer && !current.layer->isRemoved() && current.layer->getShape().kind == shape.kind && current.layer->getShape().space == shape.space && current.layer->getShape().pixelWidth == shape.pixelWidth && current.layer->getShape().pixelHeight == shape.pixelHeight;
    if (fits) {
        current.layer->setShape(shape);
    } else {
        removeLayer();
        std::shared_ptr<xr::Layer> added = session.addLayer(shape, current.life.getLifetime());
        if (!added->isComposed()) {
            added->remove();
            return false;
        }

        current.layer = std::move(added);
        current.changed = true;
    }

    current.surface->setSharedTarget(current.layer->getTarget());
    return true;
}

void GuiPanel3D::removeLayer() noexcept {
    State& current = *state;
    if (!current.layer) {
        return;
    }

    current.layer->remove();
    current.layer.reset();
    current.surface->setSharedTarget(std::nullopt);
    current.changed = true;
}

bool GuiPanel3D::isLayer() const noexcept {
    return state->layer != nullptr;
}

// A panel that shows as a layer of XR keeps its instance in the world for the rays that point at it, with every pixel cut out.
void GuiPanel3D::prepare(RenderWorld3D& world) {
    State& current = *state;
    if (!current.panels->isRunning()) {
        return;
    }

    const graphics::Texture& picture = current.surface->getTarget().getTexture();
    const bool swapped = !current.layer && picture.isValid() && picture.getId() != current.texture;
    if (!current.changed && !swapped) {
        return;
    }

    BillboardKit3D& kit = current.panels->getKit();
    if (!current.mesh.isValid()) {
        current.mesh = Mesh3D::create(current.panels->getEngine().getGraphics(), current.shape.makeMesh(), {.pickable = current.options.interactive});
    }

    const Billboard3D billboard = current.makeBillboard();
    const Options& options = current.options;
    if (!current.layer && picture.isValid()) {
        const bool opaque = options.clearColor.a >= 1.0F && options.color.a >= 1.0F;
        current.material = kit.getSpriteMaterial({.billboard = billboard, .alphaMode = opaque ? Material3D::AlphaMode::Opaque : Material3D::AlphaMode::Blend}, picture);
        current.texture = picture.getId();
    } else if (current.layer) {
        // The instance of a layer only takes the rays, so its clear tint cuts every pixel, whatever texture it holds.
        const graphics::Texture& white = current.panels->getEngine().getGraphics().getWhiteTexture();
        current.material = kit.getSpriteMaterial({.billboard = billboard, .alphaMode = Material3D::AlphaMode::Mask, .alphaCutoff = 1.0F}, white);
        current.texture = 0;
    }

    if (!current.material) {
        return;
    }

    RenderWorld3D::InstanceOptions shown;
    shown.mesh = current.mesh;
    shown.transform = options.transform;
    shown.tint = current.layer ? math::Color::transparent() : options.color;
    shown.customData = {0.0F, 0.0F, 1.0F, 1.0F};
    current.instance.show(world, billboard, std::span(current.material.get(), 1), std::move(shown));
    current.changed = false;
}

void GuiPanel3D::shiftOrigin(const math::DVec3& offset) {
    State& current = *state;
    setTransform(offset.rebase(current.options.transform));
    if (current.sight) {
        current.sight->camera.shiftOrigin(offset);
    }
}

void GuiPanel3D::leave(RenderWorld3D& world) noexcept {
    state->instance.remove(world);
    state->changed = true;
}

} // namespace haylen::graphics3d
