#include "haylen/ui/Context.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>
#include <variant>

#include "haylen/core/Utf8.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/RichTextRegistry.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/DisplayList.hpp"
#include "haylen/ui/DragSession.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/input/PointerFrame.hpp"
#include "localization/EngineText.hpp"
#include "ui/ScrollArbiter.hpp"

namespace haylen::ui {

Context::PaintScale::PaintScale(Context& painting, math::Vec2 value) noexcept : context(painting), previous(painting.paintScale), scale(value) {
    context.paintScale = this;
}

Context::PaintScale::~PaintScale() {
    context.paintScale = previous;
}

Context::EventRedirect::EventRedirect(Context& drawing, Collection& drawnCollection, CollectionCell& drawnCell) noexcept : context(drawing), collection(drawnCollection), cell(drawnCell), previous(drawing.redirect) {
    context.redirect = this;
}

Context::EventRedirect::~EventRedirect() {
    context.redirect = previous;
}

Context::Context(Backend& uiBackend, FocusNavigator& focusNavigator, DragSession& dragSession, ItemStack& itemStack, GuiInspector& guiInspector, localization::CatalogsClient textCatalogs, const input::Input& devices, core::JobSystem& jobSystem, Sources contextSources, std::shared_ptr<text::RichTextRegistry> registry) : backend(uiBackend), focus(focusNavigator), drag(dragSession), items(itemStack), inspector(guiInspector), catalogs(textCatalogs), input(devices), jobs(jobSystem), sources(std::move(contextSources)), textRegistry(std::move(registry)) {}

template <typename Value, typename FromStyle, typename FromTheme> Value Context::resolve(const FromStyle& fromStyle, const FromTheme& fromTheme) const {
    for (auto layer = layers.rbegin(); layer != layers.rend(); ++layer) {
        if (layer->style != nullptr) {
            if (const auto found = fromStyle(*layer->style)) {
                return *found;
            }
        }

        if (layer->theme != nullptr) {
            return fromTheme(*layer->theme);
        }
    }

    return fromTheme(*layers.front().theme);
}

void Context::noticeScreen(math::Vec2 density, float pointsPerUnit) noexcept {
    if (density == screenDensity && pointsPerUnit == screenPointsPerUnit) {
        return;
    }

    screenDensity = density;
    screenPointsPerUnit = pointsPerUnit;
    changeLayoutEnvironment();
}

void Context::pushStyle(std::string_view themeName, const Style* style, bool drawing) {
    const Theme* theme = nullptr;
    if (!themeName.empty()) {
        theme = sources.themes(themeName);
        if (theme == nullptr) {
            throw std::invalid_argument("The UI has no theme named \"" + std::string(themeName) + "\".");
        }
    }

    layers.push_back({.theme = theme, .style = style});
    if (drawing && style != nullptr) {
        style->loadSounds(sources.soundFiles);
    }
}

void Context::popStyle() {
    if (layers.size() <= 1) {
        return;
    }

    layers.pop_back();
}

math::Color Context::getColor(Theme::Color role) const noexcept {
    noteRead(role);
    return findColor(role, layers.size());
}

// A role that a style names for a color takes the color of that role from the theme of its node or from the layers outside it, never from the same style, so names never go round in a loop.
math::Color Context::findColor(Theme::Color role, std::size_t end) const noexcept {
    for (std::size_t index = end; index-- > 0;) {
        const Layer& layer = layers[index];
        if (layer.style != nullptr) {
            if (const std::optional<Style::RoleColor>& color = layer.style->findColor(role)) {
                if (const auto* own = std::get_if<math::Color>(&*color)) {
                    return *own;
                }

                const Theme::Color named = *std::get_if<Theme::Color>(&*color);
                noteRead(named);
                return layer.theme != nullptr ? layer.theme->getColor(named) : findColor(named, index);
            }
        }

        if (layer.theme != nullptr) {
            return layer.theme->getColor(role);
        }
    }

    return layers.front().theme->getColor(role);
}

const Theme& Context::getTheme() const noexcept {
    for (std::size_t index = layers.size(); index-- > 0;) {
        if (layers[index].theme != nullptr) {
            return *layers[index].theme;
        }
    }

    return *layers.front().theme;
}

float Context::getMetric(Theme::Metric role) const noexcept {
    noteRead(role);
    const float value = resolve<float>([role](const Style& style) { return style.findMetric(role); }, [role](const Theme& theme) { return theme.getMetric(role); });
    return growWithText(role, value);
}

float Context::growWithText(Theme::Metric role, float value) const noexcept {
    const std::optional<Theme::Font> line = Theme::findLineFont(role);
    if (role == Theme::Metric::IconSize) {
        return value * getWidthGrowth();
    }

    return line ? value + getLineGrowth(*line) : value;
}

float Context::getLongPressDuration() const noexcept {
    const bool named = getTheme().namesMetric(Theme::Metric::LongPressDuration);
    return named ? getMetric(Theme::Metric::LongPressDuration) : longPressDuration;
}

float Context::getTouchTarget() const noexcept {
    const bool named = getTheme().namesMetric(Theme::Metric::TouchTarget);
    return named ? getMetric(Theme::Metric::TouchTarget) : touchTarget / screenPointsPerUnit;
}

float Context::getWidthGrowth() const noexcept {
    const float base = getBaseFontSize(Theme::Font::Body);
    return getTextScale() == 1.0F || base <= 0.0F ? 1.0F : std::max(1.0F, getFontSize(Theme::Font::Body) / base);
}

float Context::getLineGrowth(Theme::Font role) const noexcept {
    return getTextScale() == 1.0F ? 0.0F : std::max(0.0F, getFontSize(role) - getBaseFontSize(role)) * kLineShare;
}

// Apple platforms bounce and Android stretches whatever moves the content, while the wheels and trackpads of the other systems stop at the ends and their touch screens bounce, since a finger expects an edge it can feel.
ScrollPhysics Context::getScrollPhysics(std::optional<ScrollPhysics> value, bool finger) const noexcept {
    const ScrollPhysics named = value.value_or(getTheme().getScrollPhysics());
    if (named != ScrollPhysics::Auto) {
        return named;
    }

    using Condition = StyleKey::Condition;
    const StyleKey conditions = getConditions();
    if (conditions.has(Condition::Ios) || conditions.has(Condition::Ipados) || conditions.has(Condition::Tvos) || conditions.has(Condition::Visionos) || conditions.has(Condition::Macos)) {
        return ScrollPhysics::Bounce;
    }

    if (conditions.has(Condition::Android) || conditions.has(Condition::AndroidTv)) {
        return ScrollPhysics::Stretch;
    }

    return finger ? ScrollPhysics::Bounce : ScrollPhysics::Clamp;
}

math::Vec2 Context::getWheelDistance() const noexcept {
    const ScrollArbiter::Wheel& wheel = getBackend().getScrollArbiter().getWheel();
    return wheel.lines * getMetric(Theme::Metric::ScrollLine) + (wheel.points + wheel.momentum) / getBackend().getPointsPerUnit();
}

// The crown and the bezel of a watch scroll the area at the center of the window that nothing covers there, as a pointer at that place would.
Context::WheelScroll Context::takeWheel(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal, double position, double maximum, bool hovered) {
    using Motion = WheelScroll::Motion;
    const math::Vec2 center = getBackend().getDisplayRect().getCenter();
    const bool centered = bounds.contains(center) && getBackend().findPointerPane(center) == getPointerPane();
    const ScrollArbiter::AxisWheel wheel = getBackend().getScrollArbiter().takeWheel(area, bounds, horizontal, position, maximum, hovered, centered);
    Motion motion = Motion::None;
    if (wheel.lines != 0.0F) {
        motion = Motion::Glide;
    } else if (wheel.held) {
        motion = Motion::Drag;
    } else if (wheel.points != 0.0F) {
        motion = Motion::Free;
    }

    const float pointsPerUnit = getBackend().getPointsPerUnit();
    const float distance = wheel.lines * getMetric(Theme::Metric::ScrollLine) + wheel.points / pointsPerUnit;
    return {.distance = distance, .momentum = wheel.momentum / pointsPerUnit, .velocity = wheel.velocity / pointsPerUnit, .motion = motion, .touched = wheel.touched, .lifted = wheel.lifted, .late = wheel.late};
}

bool Context::takeDrag(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal) {
    return getBackend().getScrollArbiter().takeDrag(area, bounds, horizontal, std::nullopt);
}

float Context::takeEdgeScroll(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal, double position, double maximum) {
    const float edge = std::min((horizontal ? bounds.width : bounds.height) * 0.25F, getMetric(Theme::Metric::ListRowHeight));
    return getBackend().getScrollArbiter().takeEdgeScroll(area, bounds, horizontal, position, maximum, edge);
}

void Context::focusPress(const PointerState::Press& press, ItemStack::Id item, const math::Rect2D& bounds) {
    const ScrollArbiter& arbiter = getBackend().getScrollArbiter();
    const bool mayScroll = press.fingerLike && press.inScroll;
    const bool pressed = press.began && !mayScroll && !arbiter.isFollowingFinger();
    const bool kept = mayScroll && press.rested;
    const bool tapped = (mayScroll || arbiter.hasHeldTap()) && press.tapped && press.over == press.part;
    if ((pressed || kept || tapped) && focus.isFocusable()) {
        focus.focusPressed(item, bounds);
    }
}

void Context::nameItem(std::string_view item, const math::Rect2D& area) {
    using Notice = Component::Notice;
    if (drawingNode != nullptr && (drawingNode->isListening(Notice::Press) || drawingNode->isListening(Notice::LongPress))) {
        namedItems.push_back({.node = drawingNode, .item = item, .area = area});
    }
}

std::string_view Context::findItem(const Component& node, math::Vec2 point) const noexcept {
    for (auto entry = namedItems.rbegin(); entry != namedItems.rend() && entry->node == &node; ++entry) {
        if (entry->area.contains(point)) {
            return entry->item;
        }
    }

    return {};
}

void Context::dropItems(const Component& node) noexcept {
    while (!namedItems.empty() && namedItems.back().node == &node) {
        namedItems.pop_back();
    }
}

void Context::carryItem() noexcept {
    getBackend().getScrollArbiter().carryItem();
}

// A style that sets a surface paints it with its image, or with flat colors while the image loads or when the style asks for them.
const Theme::Image* Context::getSurface(Theme::Surface role) const {
    noteRead(role);
    for (auto layer = layers.rbegin(); layer != layers.rend(); ++layer) {
        if (layer->style != nullptr && layer->style->hasSurface(role)) {
            return layer->style->findSurface(role, sources.textures);
        }

        if (layer->theme != nullptr) {
            return layer->theme->getSurface(role);
        }
    }

    return layers.front().theme->getSurface(role);
}

void Context::playSound(Theme::Sound role) const {
    if (const Theme::Cue* cue = findSound(role)) {
        sources.sounds(role, *cue);
    }
}

// A style that sets the sound of an interaction gives its cue, or silence when it sets the interaction to play nothing.
const Theme::Cue* Context::findSound(Theme::Sound role) const noexcept {
    for (auto layer = layers.rbegin(); layer != layers.rend(); ++layer) {
        if (layer->style != nullptr && layer->style->hasSound(role)) {
            return layer->style->findSound(role);
        }

        if (layer->theme != nullptr) {
            return layer->theme->getSound(role);
        }
    }

    return layers.front().theme->getSound(role);
}

const std::string& Context::getFontName(Theme::Font role) const noexcept {
    noteRead(role);
    // clang-format off
    const auto fromStyle = [role](const Style& style) -> std::optional<const std::string*> {
        const std::optional<std::string>& font = style.getFont(role).font;
        if (!font) {
            return std::nullopt;
        }

        return &*font;
    };
    // clang-format on

    const auto fromTheme = [role](const Theme& theme) { return &theme.getFont(role).font; };
    return *resolve<const std::string*>(fromStyle, fromTheme);
}

float Context::getFontSize(Theme::Font role) const noexcept {
    return scaleText(getBaseFontSize(role), Theme::getFamily(role));
}

float Context::getBaseFontSize(Theme::Font role) const noexcept {
    noteRead(role);
    return resolve<float>([role](const Style& style) { return style.getFont(role).size; }, [role](const Theme& theme) { return theme.getFont(role).size; });
}

// The curves of the platforms are in points of the screen, so the size goes into points and back, and the bound of the nodes around it keeps the size within its share of the size without the text scale.
float Context::scaleText(float size, platform::TextCurve::Family family) const noexcept {
    const float pointsPerUnit = backend.getPointsPerUnit();
    if (!(pointsPerUnit > 0.0F)) {
        return size * std::min(textCurve.getFactor(), maxTextScale);
    }

    const float scaled = textCurve.apply(family, size * pointsPerUnit) / pointsPerUnit;
    return std::min(scaled, size * maxTextScale);
}

float Context::getLength(Theme::Length token) const noexcept {
    noteRead(token);
    return getTheme().getLength(token);
}

math::Color Context::getPaletteColor(std::string_view name) const {
    noteRead(Theme::Tokens::kPalette);
    const Theme& theme = getTheme();
    const math::Color* color = theme.findPaletteColor(name);
    if (color == nullptr) {
        throw std::invalid_argument("A style names the palette color \"" + std::string(Theme::kPalettePrefix) + std::string(name) + "\", which the palette of the theme \"" + theme.getName() + "\" does not hold.");
    }

    return *color;
}

// A level the theme leaves to the metrics casts one shadow in the color `shadow` that grows with the level, nearer and lighter at a lower level, so level 2 casts the shadow of a dialog. A level between two levels takes the line between their shadows.
Theme::Elevation Context::getElevation(float level) const noexcept {
    const float bounded = std::clamp(level, 0.0F, static_cast<float>(Theme::kElevationCount - 1));
    const auto lower = static_cast<std::size_t>(std::floor(bounded));
    const std::size_t upper = std::min(lower + 1, Theme::kElevationCount - 1);
    noteRead(Theme::Tokens::kElevationStart + lower);
    noteRead(Theme::Tokens::kElevationStart + upper);
    const Theme& theme = getTheme();
    const std::optional<Theme::Elevation>& first = theme.getElevation(lower);
    const std::optional<Theme::Elevation>& second = theme.getElevation(upper);
    if (first && second) {
        const float share = bounded - static_cast<float>(lower);
        return Theme::lerpElevation(*first, *second, share);
    }

    const float lift = bounded * 0.5F;
    const float size = getMetric(Theme::Metric::ShadowSize) * lift;
    const Theme::Cast key{.x = 0.0F, .y = getMetric(Theme::Metric::ShadowOffset) * lift, .blur = size * 2.0F, .spread = 0.0F, .opacity = lift, .color = Theme::Color::Shadow};
    return {.key = key, .ambient = {}, .tint = 0.0F};
}

const Theme::TypeStyle& Context::getType(Theme::TypeRole role) const noexcept {
    noteRead(role);
    return getTheme().getType(role);
}

void Context::changeTheme(const Theme::Changes& changes, ComponentRegistry& components) {
    if (changes.images) {
        changeLayoutEnvironment();
    }

    if (changes.classes) {
        ++classRevision;
    }

    if (changes.layout || changes.tokens.getLayout().any()) {
        ++layoutRevision;
    }

    components.changeTheme(changes);
}

bool Context::isFontBold(Theme::Font role) const noexcept {
    noteRead(role);
    return resolve<bool>([role](const Style& style) { return style.getFont(role).bold; }, [role](const Theme& theme) { return theme.getFont(role).bold; });
}

bool Context::isFontItalic(Theme::Font role) const noexcept {
    noteRead(role);
    return resolve<bool>([role](const Style& style) { return style.getFont(role).italic; }, [role](const Theme& theme) { return theme.getFont(role).italic; });
}

bool Context::hasLigatures(Theme::Font role) const noexcept {
    noteRead(role);
    return resolve<bool>([role](const Style& style) { return style.getFont(role).ligatures; }, [role](const Theme& theme) { return theme.getFont(role).ligatures; });
}

std::string_view Context::getText(const TextValue& value) {
    if (value.key.empty()) {
        return value.literal;
    }

    // A text keeps its translation until the catalog changes, so a text that the frame before drew reaches no catalog and allocates nothing.
    const std::uint64_t revision = getTextRevision();
    if (value.translation.revision != revision) {
        translate(value);
        value.translation.revision = revision;
    }

    std::string& translated = getFrameText();
    translated.assign(value.translation.text);
    return translated;
}

// A key of the UI itself that the app never wrote shows its English text, and any other missing key shows as it is.
void Context::translate(const TextValue& value) const {
    std::string& text = value.translation.text;
    if (const std::optional<std::string_view> english = EngineTexts::findDefault(value.key)) {
        localization::EngineText::write(text, catalogs, value.key, *english, value.arguments);
    } else {
        text.assign(catalogs.isPresent() ? catalogs.getText(value.key, value.arguments) : std::string_view(value.key));
    }
}

std::optional<std::string> Context::findTranslation(std::string_view key) const {
    if (!catalogs.isPresent() || !catalogs.has(key)) {
        return std::nullopt;
    }

    return std::string(catalogs.getText(key, {}));
}

std::u32string_view Context::getFrameCodePoints(std::string_view text) {
    if (frameCodePointCount == frameCodePoints.size()) {
        frameCodePoints.emplace_back();
    }

    std::u32string& codePoints = frameCodePoints[frameCodePointCount++];
    core::Utf8::decode(text, codePoints);
    return codePoints;
}

std::string& Context::getFrameText() {
    if (frameTextCount == frameTexts.size()) {
        frameTexts.emplace_back();
    }

    std::string& text = frameTexts[frameTextCount++];
    text.clear();
    return text;
}

// A picture rasterizes for the pixels its size covers at the density of the screen, so the paint of a node that a transform scales keeps its pictures.
graphics::Texture Context::getImage(std::string_view path, math::Vec2 size) const {
    const math::Vec2 natural = getImageSize(path);
    if (natural.x <= 0.0F || natural.y <= 0.0F) {
        return {};
    }

    math::Vec2 scale = getReshape().scale;
    if (paintScale != nullptr) {
        scale = paintScale->scale;
        paintScale->read = true;
    }

    const math::Vec2 density = backend.getDensity();
    const math::Vec2 shown{size.x * std::fabs(scale.x), size.y * std::fabs(scale.y)};
    return getImageAtScale(path, std::max(shown.x * density.x / natural.x, shown.y * density.y / natural.y));
}

graphics::Texture Context::getImageAtScale(std::string_view path, float scale) const {
    return path.empty() ? graphics::Texture{} : sources.images(path, scale);
}

math::Vec2 Context::getImageSize(std::string_view path) const {
    const math::Vec2 size = getThemeImageSize(path);
    if (pictureListener != nullptr && !path.empty()) {
        pictureListener->notePicture(path, size, sources.imageFailures(path));
    }

    return size;
}

math::Vec2 Context::getThemeImageSize(std::string_view path) const {
    return path.empty() ? math::Vec2{} : sources.imageSizes(path);
}

void Context::readPixel(std::string_view path, int x, int y, PixelRead done, core::Lifetime owner) const {
    sources.pixels(path, x, y, std::move(done), std::move(owner));
}

const Context::SoundFile& Context::getSoundFile(std::string_view path) const {
    return sources.soundViews(path);
}

HaylenHandle Context::playVoice(const audio::Sound& sound, const audio::MixerClient::PlayOptions& options, core::Lifetime owner) const {
    return sources.voices(sound, options, std::move(owner));
}

audio::MixerClient Context::getMixer() const {
    return sources.mixer();
}

std::shared_ptr<graphics::Video> Context::openVideo(std::string_view path, const graphics::Video::Options& options, core::Lifetime owner) const {
    return sources.videos(path, options, std::move(owner));
}

void Context::closeVideo(const graphics::Video& video) const {
    sources.closedVideos(video);
}

std::shared_ptr<platform::EmbeddedRuntime> Context::findRuntime(std::uint64_t id) const {
    return sources.runtimes(id);
}

std::shared_ptr<const graphics2d::DrawList2D> Context::getDrawList(HaylenHandle list) const {
    return sources.drawLists(list);
}

std::shared_ptr<text::FontFamily> Context::getFontFamily(Theme::Font role) const {
    return getFontFamily(getFontName(role));
}

std::shared_ptr<text::FontFamily> Context::getFontFamily(std::string_view name) const {
    std::shared_ptr<text::FontFamily> family = sources.fonts(name);
    if (!family) {
        throw std::invalid_argument("The UI has no font named \"" + std::string(name) + "\".");
    }

    return family;
}

math::Vec2 Context::toUi(math::Vec2 designPoint) const noexcept {
    return backend.toUi(designPoint);
}

math::Vec2 Context::toDesign(math::Vec2 uiPoint) const noexcept {
    return backend.toDesign(uiPoint);
}

math::Rect2D Context::toDesign(const math::Rect2D& uiRect) const noexcept {
    return math::Rect2D::fromMinMax(backend.toDesign(uiRect.getMin()), backend.toDesign(uiRect.getMax()));
}

Context::ButtonHold& Context::findButton(std::string_view name) {
    const auto found = heldButtons.find(name);
    return found != heldButtons.end() ? found->second : heldButtons.emplace(name, ButtonHold::None).first->second;
}

void Context::holdButton(std::string_view name) {
    ButtonHold& hold = findButton(name);
    hold = std::max(hold, ButtonHold::Held);
}

void Context::pressButtonAgain(std::string_view name) {
    findButton(name) = ButtonHold::Again;
}

void Context::setStick(std::string_view name, math::Vec2 value) {
    const auto found = sticks.find(name);
    if (found != sticks.end()) {
        found->second = value;
        return;
    }

    sticks.emplace(name, value);
}

void Context::applyControls(input::VirtualInput& controls) {
    for (auto button = heldButtons.begin(); button != heldButtons.end();) {
        const ButtonHold hold = button->second;
        if (hold == ButtonHold::Again) {
            controls.setButton(button->first, false);
        }

        controls.setButton(button->first, hold != ButtonHold::None);
        button = hold != ButtonHold::None ? std::next(button) : heldButtons.erase(button);
    }

    for (auto stick = sticks.begin(); stick != sticks.end();) {
        controls.setStick(stick->first, stick->second.value_or(math::Vec2{}));
        stick = stick->second ? std::next(stick) : sticks.erase(stick);
    }
}

void Context::releaseControls(input::VirtualInput& controls) {
    for (const auto& [name, held] : heldButtons) {
        controls.setButton(name, false);
    }

    for (const auto& [name, value] : sticks) {
        controls.setStick(name, {});
    }

    heldButtons.clear();
    sticks.clear();
}

void Context::requestFrameAfter(double seconds) noexcept {
    const double at = time + std::max(0.0, seconds);
    frameWake = frameWake ? std::min(*frameWake, at) : at;
}

void Context::beginFrame(double now, float delta) noexcept {
    ++frame;
    drag.advance(backend, delta, getConditions().has(StyleKey::Condition::ReducedMotion));
    if (drag.isReturning()) {
        requestFrame();
    }

    ignoringPointer = 0;
    frameTextCount = 0;
    frameCodePointCount = 0;
    frameDrawListCount = 0;
    for (auto& [name, held] : heldButtons) {
        held = ButtonHold::None;
    }

    for (auto& [name, value] : sticks) {
        value.reset();
    }

    const math::Vec2 density = backend.getDensity();
    if (density != paintDensity) {
        paintDensity = density;
        ++paintRevision;
    }

    reshapes.clear();
    enclosures.clear();
    layers.resize(1);
    translations.resize(1);
    keyboardLift = 0.0F;
    lastLayoutStats = layoutStats;
    layoutStats = {};
    lastStyleStats = styleStats;
    styleStats = {};
    lastPaintStats = paintStats;
    paintStats = {};
    handover.clear();
    messages.beginFrame();
    time = now;
    deltaSeconds = delta;
    frameRequested = false;
    frameWake.reset();
    reading = nullptr;
    maxTextScale = std::numeric_limits<float>::infinity();
}

void Context::revealNode(const core::Json& arguments) {
    revealedNode = arguments;
    revealFrame = frame;
}

EventQueue& Context::requireEventQueue() const {
    if (events == nullptr) {
        throw std::logic_error("A component emitted an event outside of a GUI.");
    }

    return *events;
}

// A collection emits its own events while its cells draw, such as the press of a cell, which belong to it and not to a node of the cell.
const Context::EventRedirect* Context::findRedirect(const Component& component) const noexcept {
    const EventRedirect* into = redirect;
    while (into != nullptr && &into->collection == &component) {
        into = into->previous;
    }

    return into;
}

const std::string& Context::getRedirectId(const EventRedirect& into) {
    return into.collection.getId();
}

const NodeEvent::Cell& Context::describeCell(const EventRedirect& into, const Component& component, bool notice) {
    return into.collection.describeCell(into.cell, component, notice);
}

void Context::blockPointer(const math::Rect2D& area) {
    if (displayList == nullptr || drawingNode == nullptr) {
        return;
    }

    displayList->enter({.handle = drawingNode->getHandle(), .rect = area, .pane = getPointerPane(), .coverage = PointerCoverage::Block, .ignoresPointer = ignoringPointer > 0});
    displayList->leave();
}

std::optional<Panes::Id> Context::getPointerPane() const noexcept {
    return backend.getPane();
}

void Context::addPointerPart(const math::Rect2D& area, std::uint32_t part, bool claims) {
    if (displayList == nullptr || drawingNode == nullptr) {
        return;
    }

    displayList->enter({.handle = drawingNode->getHandle(), .rect = area, .pane = getPointerPane(), .coverage = PointerCoverage::Take, .ignoresPointer = ignoringPointer > 0, .part = part, .claims = claims});
    displayList->leave();
}

void Context::pushTranslation(math::Vec2 offset) {
    translations.push_back(translations.back() + offset);
}

void Context::popTranslation() {
    if (translations.size() > 1) {
        translations.pop_back();
    }
}

void Context::addTouchControl(const math::Rect2D& area) {
    backend.addTouchControl(area);
}

void Context::pushEnclosure(const math::Rect2D& bounds, float radius) {
    enclosures.push_back({.bounds = bounds, .radius = radius, .pane = backend.getPane()});
}

void Context::popEnclosure() {
    enclosures.pop_back();
}

// A corner of the highlight that lies within the radius of the matching corner of the enclosure, on both axes, rounds by that radius less the inset, so the gap between the two curves stays even.
std::array<float, 4> Context::getInnerRadii(const math::Rect2D& bounds, float radius) const {
    std::array<float, 4> radii{radius, radius, radius, radius};
    if (enclosures.empty() || enclosures.back().radius <= 0.0F || enclosures.back().pane != backend.getPane()) {
        return radii;
    }

    const Enclosure& outer = enclosures.back();
    const float left = bounds.x - outer.bounds.x;
    const float top = bounds.y - outer.bounds.y;
    const float right = outer.bounds.getRight() - bounds.getRight();
    const float bottom = outer.bounds.getBottom() - bounds.getBottom();
    const std::array<std::array<float, 2>, 4> insets{{{left, top}, {right, top}, {right, bottom}, {left, bottom}}};
    for (std::size_t corner = 0; corner < radii.size(); ++corner) {
        const float inset = std::max(insets[corner][0], insets[corner][1]);
        if (insets[corner][0] >= 0.0F && insets[corner][1] >= 0.0F && inset < outer.radius) {
            radii[corner] = outer.radius - inset;
        }
    }

    return radii;
}

void Context::pushReshape(const Transform& shape, math::Vec2 center, math::Vec2 shift) {
    const std::optional<Panes::Id> pane = backend.getPane();
    const bool samePane = !reshapes.empty() && reshapes.back().pane == pane;
    const Reshape outer = getReshape();
    const Reshape whole = compose(outer, shape, center, shift);
    const Reshape inPane = compose(samePane ? reshapes.back().inPane : Reshape{}, shape, center, shift);
    const Reshape aroundPane = samePane ? reshapes.back().aroundPane : outer;
    reshapes.push_back({.whole = whole, .inPane = inPane, .aroundPane = aroundPane, .pane = pane});
}

// A node scales around its center and then shifts, which maps a point `p` to `p * s + center * (1 - s) + shift`, and the nodes around it apply their own mapping after it.
Context::Reshape Context::compose(const Reshape& outer, const Transform& shape, math::Vec2 center, math::Vec2 shift) noexcept {
    const math::Color color = shape.tint.withAlpha(shape.tint.a * shape.opacity);
    const math::Vec2 offset = (center * (math::Vec2{1.0F, 1.0F} - shape.scale) + shift) * outer.scale + outer.offset;
    return {.scale = shape.scale * outer.scale, .offset = offset, .color = color * outer.color};
}

void Context::popReshape() {
    reshapes.pop_back();
}

void Context::pushPlainReshape() {
    reshapes.push_back({.pane = backend.getPane()});
}

void Context::beginPane(const Panes::Options& options) {
    backend.beginPane(options);
    pushPlainReshape();
}

void Context::endPane() {
    popReshape();
    backend.endPane();
}

// Each pane has its flight pane, which every flight of the frame drawn in it adds to, so its draws stay with the draws of its pane, such as the GUIs under a modal presentation.
void Context::beginFlight(const math::Rect2D& area) {
    const std::optional<Panes::Id> outer = backend.getPane();
    beginPane({.id = Panes::makeId("flight", outer.value_or(0)), .area = area, .input = false, .stack = Panes::Stack::Front});
}

void Context::endFlight() {
    endPane();
}

// The drag layer covers the display above the panes of every GUI.
void Context::beginDragLayer() {
    beginPane({.id = Panes::makeId("drag"), .area = backend.getDisplayRect(), .input = false, .stack = Panes::Stack::Front});
}

void Context::endDragLayer() {
    endPane();
}

Context::Reshape Context::getReshape() const noexcept {
    return reshapes.empty() ? Reshape{} : reshapes.back().whole;
}

Context::Reshape Context::getPaneReshape() const {
    if (reshapes.empty() || reshapes.back().pane != backend.getPane()) {
        return {};
    }

    return reshapes.back().inPane;
}

// The clips of a pane that began inside the nodes being drawn, before any of them pushed a transform in it, lie where the transforms of all of them put them.
Context::Reshape Context::getClipReshape() const noexcept {
    if (reshapes.empty()) {
        return {};
    }

    const ReshapeLevel& level = reshapes.back();
    return level.pane == backend.getPane() ? level.aroundPane : level.whole;
}

DrawListPlayer::Segment Context::makeSegment(const DrawList& list, math::Vec2 offset) const {
    const Reshape reshape = getReshape();
    const math::Color tint = reshape.color.withAlpha(reshape.color.a * items.getOpacity());
    return {.list = &list, .transform = reshape.toTransform() * math::Transform2D::translation(offset), .tint = tint, .clipMap = getClipReshape().toTransform()};
}

void Context::playNode(std::shared_ptr<const void> owner, const DrawList& list, std::span<const DrawList> nodeLayers, DrawListPlayer::Part part, math::Vec2 offset) {
    DrawListPlayer::Segment segment = makeSegment(list, offset);
    segment.owner = std::move(owner);
    segment.layers = nodeLayers;
    segment.part = part;
    backend.addSegment(segment);
}

DrawList& Context::getFrameDrawList() {
    if (frameDrawListCount == frameDrawLists.size()) {
        frameDrawLists.emplace_back();
    }

    DrawList& list = frameDrawLists[frameDrawListCount++];
    list.clear();
    return list;
}

void Context::play(const DrawList& list) {
    if (!list.empty()) {
        backend.addSegment(makeSegment(list, {}));
    }
}

std::optional<math::Rect2D> Context::getClip() const {
    const Reshape shape = getPaneReshape();
    if (shape.scale.x == 0.0F || shape.scale.y == 0.0F) {
        return std::nullopt;
    }

    const Reshape toNodes{.scale = math::Vec2{1.0F, 1.0F} / shape.scale, .offset = math::Vec2{} - shape.offset / shape.scale};
    return toNodes.apply(backend.getClip());
}

void Context::pushClip(const math::Rect2D& bounds) {
    const math::Rect2D clip = getPaneReshape().apply(bounds);
    backend.pushClip(clip);
    if (displayList != nullptr) {
        displayList->pushClip(bounds, getPointerPane());
    }
}

void Context::popClip() const {
    backend.popClip();
    if (displayList != nullptr) {
        displayList->popClip();
    }
}

// Nodes drawn in a new frame start from the writing of the whole UI, even when a failed script left some pushed.
void Context::setBaseWriting(text::Direction direction, std::string language) {
    const text::Direction resolved = direction == text::Direction::RightToLeft ? direction : text::Direction::LeftToRight;
    const Writing& base = writings.front();
    if (base.direction != resolved || base.language != language) {
        changeLayoutEnvironment();
    }

    writings.assign(1, {.direction = resolved, .language = std::move(language)});
}

void Context::pushWriting(std::optional<text::Direction> direction, std::optional<std::string> language) {
    const Writing& outer = writings.back();
    writings.push_back({.direction = direction.value_or(outer.direction), .language = language ? std::move(*language) : outer.language});
}

void Context::popWriting() {
    if (writings.size() > 1) {
        writings.pop_back();
    }
}

text::Direction Context::getDirection() const noexcept {
    return writings.back().direction;
}

const std::string& Context::getLanguage() const noexcept {
    return writings.back().language;
}

math::Rect2D Context::mirror(const math::Rect2D& rect, const math::Rect2D& area) const noexcept {
    if (!isRightToLeft()) {
        return rect;
    }

    return {area.x + area.getRight() - rect.getRight(), rect.y, rect.width, rect.height};
}

// Across a line, an alignment by baseline places a node at the start, since only the nodes of one row share a baseline.
float Context::alignHorizontally(Alignment alignment, float start, float available, float size) const noexcept {
    // A child that stretches but keeps a narrower width of its own stands where the UI starts.
    const bool leading = alignment == Alignment::Start || alignment == Alignment::Baseline || alignment == Alignment::Stretch;
    if (isRightToLeft() && (leading || alignment == Alignment::End)) {
        return Component::align(leading ? Alignment::End : Alignment::Start, start, available, size);
    }

    return Component::align(alignment, start, available, size);
}

} // namespace haylen::ui
