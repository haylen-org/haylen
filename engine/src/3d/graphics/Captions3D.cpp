#include "haylen/3d/graphics/Captions3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/GuiPanels3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/GuiPanel3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/editing/TextValue.hpp"

namespace haylen::graphics3d {

struct Captions3D::State {
    State(std::shared_ptr<GuiPanels3D> sharedPanels, const Options& value, core::Lifetime owner) : panels(std::move(sharedPanels)), options(value), panel(panels, makePanel(value), std::move(owner)) {}

    // A caption that shows, with the time of the UI when it leaves, which one that waits for the app never reaches.
    struct Entry {
        std::uint64_t id = 0;
        core::Json tree;
        double end = std::numeric_limits<double>::infinity();
    };

    // The turn of the captions around the viewer and over the horizon, in radians.
    struct Direction {
        float yaw = 0.0F;
        float pitch = 0.0F;
    };

    // The units of the UI in a meter of the panel, whose transform holds it a meter away, so the body text of the theme spans about 2 degrees, and the height of the panel there, in which the captions stack from the bottom.
    static constexpr float kUnitsPerMeter = 480.0F;
    static constexpr float kHeight = 0.6F;

    // The share of a view that the captions reach to its sides and to its bottom at most, the nearest that a point of the world counts as, the turn over the horizon where the way ahead of the head is lost, and the turn that the captions rest at.
    static constexpr float kViewShare = 0.9F;
    static constexpr float kNearest = 0.25F;
    static constexpr float kSteepest = 1.4F;
    static constexpr float kRest = 0.01F;

    [[nodiscard]] static GuiPanel3D::Options makePanel(const Options& value);
    [[nodiscard]] static Direction getDirection(math::Vec3 forward) noexcept;
    [[nodiscard]] static math::Vec3 getForward(Direction direction) noexcept;
    [[nodiscard]] double getTime() const;
    void expire();
    void rebuild();
    void place(const RenderWorld3D::View& view);
    void placeFlat(const RenderWorld3D::View& view, float fit, float lowest, float reach);
    void placeBeforeHead(const RenderWorld3D::View& view, float fit, float lowest);
    void follow(Direction target);
    void hold(math::Vec3 foot, math::Vec3 toViewer, math::Vec3 up, float scale);

    std::shared_ptr<GuiPanels3D> panels;
    Options options;
    GuiPanel3D panel;
    std::shared_ptr<ui::Gui> gui;
    std::vector<Entry> entries;
    std::uint64_t lastId = 0;
    std::uint64_t placed = 0;
    std::optional<Direction> direction;
    bool gliding = false;
};

void Captions3D::Options::check() const {
    if (!point.isFinite()) {
        throw std::invalid_argument("The point of the captions of a world must be of finite numbers.");
    }

    if (!(std::isfinite(distance) && distance > 0.0F)) {
        throw std::invalid_argument("The distance of the captions of a world must be a finite number of meters above 0.");
    }

    if (!math::AngleLimit::quarterTurn().holdsEitherWay(elevation)) {
        throw std::invalid_argument("The elevation of the captions of a world must be an angle within a quarter turn, in radians.");
    }

    if (!(width >= 0.1F && width <= 2.0F)) {
        throw std::invalid_argument("The width of the captions of a world must be an angle from 0.1 to 2 radians.");
    }

    if (!(std::isfinite(slack) && slack >= 0.0F && std::isfinite(followTime) && followTime >= 0.0F)) {
        throw std::invalid_argument("The slack and the time to follow of the captions of a world must be finite numbers of 0 or more.");
    }
}

// The captions draw after every surface of the world, over what they do not hide behind.
GuiPanel3D::Options Captions3D::State::makePanel(const Options& value) {
    value.check();
    return {
        .size = {2.0F * std::tan(value.width * 0.5F), kHeight},
        .unitsPerMeter = kUnitsPerMeter,
        .interactive = false,
        .depthTest = value.depthTest,
        .renderOrder = Material3D::kMaxRenderOrder,
        .layers = value.layers,
        .visible = false,
    };
}

Captions3D::State::Direction Captions3D::State::getDirection(math::Vec3 forward) noexcept {
    return {.yaw = std::atan2(-forward.x, -forward.z), .pitch = std::asin(std::clamp(forward.y, -1.0F, 1.0F))};
}

math::Vec3 Captions3D::State::getForward(Direction direction) noexcept {
    const float level = std::cos(direction.pitch);
    return {-std::sin(direction.yaw) * level, std::sin(direction.pitch), -std::cos(direction.yaw) * level};
}

double Captions3D::State::getTime() const {
    return panels->getUi().getContext().getTime();
}

void Captions3D::State::expire() {
    const double now = getTime();
    if (std::erase_if(entries, [now](const Entry& entry) { return entry.end <= now; }) > 0) {
        rebuild();
    }
}

// The panel shows only while a caption does, so a world without one draws nothing for them.
void Captions3D::State::rebuild() {
    core::Json trees = core::Json::array();
    for (const Entry& entry : entries) {
        trees.push_back(entry.tree);
    }

    gui->replaceChildren("captions", trees);
    GuiPanel3D::Options shown = panel.getOptions();
    shown.visible = options.visible && !entries.empty();
    if (!shown.visible) {
        direction.reset();
        gliding = false;
    }

    panel.setOptions(shown);
}

// The captions wait within the slack around the way ahead, and once they go, they go all the way.
void Captions3D::State::follow(Direction target) {
    core::Engine& engine = panels->getEngine();
    const bool reduced = engine.getAccessibility().getSettings().reducedMotion;
    if (!direction || reduced || options.followTime <= 0.0F) {
        direction = target;
        gliding = false;
        return;
    }

    const float yaw = math::Math::wrapAngle(target.yaw - direction->yaw);
    const float pitch = target.pitch - direction->pitch;
    const float turn = std::hypot(yaw * std::cos(target.pitch), pitch);
    gliding = turn > (gliding ? kRest : options.slack);
    if (!gliding) {
        return;
    }

    const float share = 1.0F - std::exp(-static_cast<float>(engine.getClock().getUnscaledDelta()) * 3.0F / options.followTime);
    direction->yaw = math::Math::wrapAngle(direction->yaw + yaw * share);
    direction->pitch += pitch * share;
}

// The foot is the middle of the lower edge of the captions, whose panel stands on it and faces the viewer.
void Captions3D::State::hold(math::Vec3 foot, math::Vec3 toViewer, math::Vec3 up, float scale) {
    const math::Vec3 right = math::Vec3::cross(up, toViewer).getNormalized();
    const math::Vec3 upright = math::Vec3::cross(toViewer, right);
    const math::Vec3 center = foot + upright * (kHeight * 0.5F * scale);
    panel.setTransform(math::Mat4::fromLinear(math::Mat3::fromColumns(right * scale, upright * scale, toViewer * scale), center));
}

// A view on the screen holds the captions still in its picture. A headset keeps them upright and lets the head turn before they follow, and they keep their way while the head looks straight up or down, where no way ahead is left.
void Captions3D::State::placeBeforeHead(const RenderWorld3D::View& view, float fit, float lowest) {
    const Camera3D& camera = view.camera;
    const float elevation = std::min(math::AngleLimit::quarterTurn().toExact(options.elevation), lowest);
    const math::Vec3 ahead = camera.getForward();
    if (view.screenOrder) {
        const math::Vec3 up = camera.getUp();
        const math::Vec3 forward = ahead * std::cos(elevation) - up * std::sin(elevation);
        hold(view.viewer + forward * options.distance, -forward, up, options.distance * fit);
        direction = getDirection(forward);
        return;
    }

    Direction target = getDirection(ahead);
    if (std::abs(target.pitch) > kSteepest && direction) {
        target.yaw = direction->yaw;
    }

    target.pitch = std::clamp(target.pitch - elevation, -kSteepest, kSteepest);
    follow(target);
    const math::Vec3 forward = getForward(*direction);
    hold(view.viewer + forward * options.distance, -forward, math::Vec3::up(), options.distance * fit);
}

// An orthographic view shows everything at one size however far it lies, so the captions face against the way the camera looks and take the size that they have at the reach, the distance at which a perspective shows as much of the world.
void Captions3D::State::placeFlat(const RenderWorld3D::View& view, float fit, float lowest, float reach) {
    const math::Vec3 ahead = view.camera.getForward();
    const math::Vec3 up = view.camera.getUp();
    if (options.placement == Placement::Head) {
        const float drop = std::tan(std::min(math::AngleLimit::quarterTurn().toExact(options.elevation), lowest)) * reach;
        hold(view.viewer + ahead * options.distance - up * drop, -ahead, up, reach * fit);
        return;
    }

    const bool steep = std::abs(ahead.y) > std::sin(kSteepest);
    hold(options.point, -ahead, steep ? up : math::Vec3::up(), reach * fit);
}

// The projection tells how much of a meter in front of the camera the view shows, so the captions of a narrow view shrink to fit into it. An orthographic view counts as the perspective with the field of view of its camera.
void Captions3D::State::place(const RenderWorld3D::View& view) {
    const math::Mat4 projection = view.camera.getProjectionMatrix(view.pixels, math::Mat4::DepthRange::ZeroToOne, false);
    const bool flat = view.camera.projection == Camera3D::Projection::Orthographic;
    const float aspect = view.pixels.x / view.pixels.y;
    const float tall = flat ? std::tan(view.camera.getVerticalFieldOfView(aspect) * 0.5F) : 1.0F / std::abs(projection.values[5]);
    const float wide = flat ? tall * aspect : 1.0F / std::abs(projection.values[0]);
    const float lowest = std::atan(kViewShare * tall);
    const float fit = std::min(1.0F, 2.0F * kViewShare * wide / panel.getOptions().size.x);
    if (flat) {
        placeFlat(view, fit, lowest, 1.0F / (std::abs(projection.values[5]) * tall));
        return;
    }

    if (options.placement == Placement::Head) {
        placeBeforeHead(view, fit, lowest);
        return;
    }

    const math::Vec3 away = options.point - view.viewer;
    const float distance = away.getLength();
    const math::Vec3 forward = distance > 0.0F ? away / distance : view.camera.getForward();
    const bool steep = std::abs(forward.y) > std::sin(kSteepest);
    hold(options.point, -forward, steep ? view.camera.getUp() : math::Vec3::up(), std::max(distance, kNearest) * fit);
}

Captions3D::Captions3D(std::shared_ptr<GuiPanels3D> sharedPanels, const Options& value, core::Lifetime owner) {
    if (!sharedPanels || !sharedPanels->isRunning()) {
        throw std::logic_error("The captions of a world need the UI and the 3D graphics, which run between the start and the stop of their plugins.");
    }

    state = std::make_unique<State>(std::move(sharedPanels), value, owner);
    ui::Ui& ui = state->panels->getUi();
    state->gui = ui.createGui({{"kind", "haylen.column"}, {"id", "captions"}, {"justify", "end"}, {"alignItems", "center"}});
    ui.mount(state->gui, {.surface = state->panel.getSurface().get(), .owner = std::move(owner)});
}

Captions3D::~Captions3D() = default;

std::uint64_t Captions3D::show(const Caption& caption) {
    State& current = *state;
    if (!current.panels->isRunning() || current.panel.getSurface()->isClosed()) {
        throw std::logic_error("These captions of a world ended with their owner or with the app. Add new ones to the world.");
    }

    const ui::TextValue text = ui::TextValue::fromJson(caption.text, "caption.text");
    if (text.isEmpty()) {
        throw std::invalid_argument("A caption needs a text.");
    }

    if (!caption.speaker.is_null()) {
        static_cast<void>(ui::TextValue::fromJson(caption.speaker, "caption.speaker"));
    }

    if (caption.duration && !(std::isfinite(*caption.duration) && *caption.duration >= 0.0F)) {
        throw std::invalid_argument("The duration of a caption must be a finite number of seconds of 0 or more.");
    }

    core::Json children = core::Json::array();
    if (!caption.speaker.is_null()) {
        children.push_back({{"kind", "haylen.label"}, {"text", caption.speaker}, {"font", "caption"}, {"color", "accentText"}, {"textAlign", "center"}});
    }

    children.push_back({{"kind", "haylen.label"}, {"text", caption.text}, {"textAlign", "center"}});
    const std::string_view spoken = current.panels->getUi().getContext(*current.gui).getText(text);
    const float reading = std::clamp(static_cast<float>(core::Utf8::countCodePoints(spoken)) / kReadingSpeed, kLeastDuration, kMostDuration);
    const float duration = caption.duration.value_or(reading);

    State::Entry entry{.id = current.lastId + 1, .tree = {{"kind", "haylen.card"}, {"gap", 2}, {"padding", {6, 12}}, {"children", std::move(children)}}};
    if (duration > 0.0F) {
        entry.end = current.getTime() + static_cast<double>(duration);
    }

    current.expire();
    if (current.entries.size() == kMaxShown) {
        current.entries.erase(current.entries.begin());
    }

    current.entries.push_back(std::move(entry));
    current.rebuild();
    return ++current.lastId;
}

bool Captions3D::remove(std::uint64_t caption) {
    State& current = *state;
    if (!current.panels->isRunning()) {
        return false;
    }

    current.expire();
    if (std::erase_if(current.entries, [caption](const State::Entry& entry) { return entry.id == caption; }) == 0) {
        return false;
    }

    current.rebuild();
    return true;
}

void Captions3D::clear() {
    state->entries.clear();
    state->rebuild();
}

std::size_t Captions3D::getCount() const noexcept {
    const State& current = *state;
    if (!current.panels->isRunning()) {
        return 0;
    }

    const double now = current.getTime();
    return static_cast<std::size_t>(std::ranges::count_if(current.entries, [now](const State::Entry& entry) { return entry.end > now; }));
}

const Captions3D::Options& Captions3D::getOptions() const noexcept {
    return state->options;
}

void Captions3D::setOptions(const Options& value) {
    State& current = *state;
    GuiPanel3D::Options shown = State::makePanel(value);
    shown.visible = value.visible && !current.entries.empty();
    shown.transform = current.panel.getOptions().transform;
    if (value.placement != current.options.placement) {
        current.direction.reset();
        current.gliding = false;
    }

    current.panel.setOptions(shown);
    current.options = value;
}

void Captions3D::setPoint(math::Vec3 value) {
    Options changed = state->options;
    changed.point = value;
    changed.check();
    state->options = changed;
}

bool Captions3D::owns(MeshInstance3D instance) const noexcept {
    return state->panel.owns(instance);
}

// The first view of a frame places the captions for every view of it, so both eyes of a headset see them at one place.
void Captions3D::see(const RenderWorld3D::View& view) {
    State& current = *state;
    if (!current.panels->isRunning() || current.entries.empty() || !current.options.visible || (view.camera.layers & current.options.layers) == 0) {
        return;
    }

    const std::uint64_t frame = current.panels->getFrame();
    if (std::exchange(current.placed, frame) != frame) {
        current.expire();
        if (current.entries.empty()) {
            return;
        }

        current.place(view);
        current.panels->keepMoving();
    }

    current.panel.see(view);
}

void Captions3D::prepare(RenderWorld3D& world) {
    state->panel.prepare(world);
}

void Captions3D::shiftOrigin(const math::DVec3& offset) {
    State& current = *state;
    current.options.point = offset.rebase(current.options.point);
    current.panel.shiftOrigin(offset);
}

void Captions3D::leave(RenderWorld3D& world) noexcept {
    state->panel.leave(world);
}

} // namespace haylen::graphics3d
