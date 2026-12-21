#include "haylen/ui/Context.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>
#include <variant>

#include <imgui.h>
#include <imgui_internal.h>

#include "haylen/core/Utf8.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/localization/Catalog.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/RichTextRegistry.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/DisplayList.hpp"
#include "haylen/ui/DragSession.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
#include "haylen/ui/input/PointerFrame.hpp"
#include "ui/ScrollArbiter.hpp"

namespace haylen::ui {

Context::PaintScale::PaintScale(Context& painting, math::Vec2 value) noexcept : context(painting), previous(painting.paintScale), scale(value) {
    context.paintScale = this;
}

Context::PaintScale::~PaintScale() {
    context.paintScale = previous;
}

Context::EventRedirect::EventRedirect(Context& drawing, Collection& collection, CollectionCell& cell) noexcept : context(drawing), previousCollection(drawing.redirectCollection), previousCell(drawing.redirectCell) {
    context.redirectCollection = &collection;
    context.redirectCell = &cell;
}

Context::EventRedirect::~EventRedirect() {
    context.redirectCollection = previousCollection;
    context.redirectCell = previousCell;
}

Context::Context(Backend& uiBackend, FocusNavigator& focusNavigator, DragSession& dragSession, const localization::Catalog& textCatalog, const input::Input& devices, Sources contextSources, std::shared_ptr<text::RichTextRegistry> registry) : backend(uiBackend), focus(focusNavigator), drag(dragSession), catalog(textCatalog), input(devices), sources(std::move(contextSources)), textRegistry(std::move(registry)) {}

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

// A node that draws also pushes the opacity of disabled nodes into the ImGui style, which ImGui draws with.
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

    layers.push_back({.theme = theme, .style = style, .imgui = drawing});

    if (!drawing) {
        return;
    }

    if (style != nullptr) {
        style->loadSounds(sources.soundFiles);
    }

    ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, getMetric(Theme::Metric::DisabledOpacity));
}

void Context::popStyle() {
    if (layers.size() <= 1) {
        return;
    }

    if (layers.back().imgui) {
        ImGui::PopStyleVar();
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
    return resolve<float>([role](const Style& style) { return style.findMetric(role); }, [role](const Theme& theme) { return theme.getMetric(role); });
}

// Apple platforms bounce and Android stretches whatever moves the content, while the wheels and trackpads of the other systems stop at the ends and their touch screens bounce, since a finger expects an edge it can feel.
ScrollPhysics Context::getScrollPhysics(std::optional<ScrollPhysics> value, bool finger) const noexcept {
    const ScrollPhysics named = value.value_or(getTheme().getScrollPhysics());
    if (named != ScrollPhysics::Platform) {
        return named;
    }

    using Condition = StyleKey::Condition;
    const StyleKey conditions = getConditions();
    if (conditions.has(Condition::Ios) || conditions.has(Condition::Ipados) || conditions.has(Condition::Tvos) || conditions.has(Condition::Macos)) {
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

Context::WheelScroll Context::takeWheel(ImGuiID area, const math::Rect& bounds, bool horizontal, double position, double maximum, bool hovered) {
    using Motion = WheelScroll::Motion;
    const ScrollArbiter::AxisWheel wheel = getBackend().getScrollArbiter().takeWheel(area, bounds, horizontal, position, maximum, hovered);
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
    return {.distance = distance, .momentum = wheel.momentum / pointsPerUnit, .motion = motion, .touched = wheel.touched, .lifted = wheel.lifted};
}

void Context::keepDrag(ImGuiID item) {
    getBackend().keepDrag(item);
}

bool Context::takeDrag(ImGuiID area, const math::Rect& bounds, bool horizontal) {
    return getBackend().getScrollArbiter().takeDrag(area, bounds, horizontal);
}

float Context::takeEdgeScroll(ImGuiID area, const math::Rect& bounds, bool horizontal, double position, double maximum) {
    const float edge = std::min((horizontal ? bounds.width : bounds.height) * 0.25F, getMetric(Theme::Metric::ListRowHeight));
    return getBackend().getScrollArbiter().takeEdgeScroll(area, bounds, horizontal, position, maximum, edge);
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

    if (changes.tokens.getLayout().any()) {
        ++layoutRevision;
    }

    components.changeTheme(changes, ++themeRevision);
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

ImFont* Context::getFont(Theme::Font role) const {
    return backend.getFont(getFontName(role), isFontBold(role), isFontItalic(role));
}

float Context::getFontHeight(Theme::Font role) const {
    return backend.getFontHeight(getFontName(role), getFontSize(role), isFontBold(role), isFontItalic(role));
}

std::string_view Context::getText(const TextValue& value) {
    if (value.key.empty()) {
        return value.literal;
    }

    std::string& translated = getFrameText();
    catalog.appendText(translated, value.key, value.arguments);
    return translated;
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
    return sources.images(path, scale);
}

math::Vec2 Context::getImageSize(std::string_view path) const {
    return sources.imageSizes(path);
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

ImTextureRef Context::getTextureReference(const graphics::Texture& texture) const {
    return backend.getTextureReference(texture);
}

math::Vec2 Context::toUi(math::Vec2 designPoint) const noexcept {
    return backend.toUi(designPoint);
}

math::Vec2 Context::toDesign(math::Vec2 uiPoint) const noexcept {
    return backend.toDesign(uiPoint);
}

math::Rect Context::toDesign(const math::Rect& uiRect) const noexcept {
    return math::Rect::fromMinMax(backend.toDesign(uiRect.getMin()), backend.toDesign(uiRect.getMax()));
}

void Context::holdButton(std::string_view name) {
    const auto found = heldButtons.find(name);
    if (found != heldButtons.end()) {
        found->second = true;
        return;
    }

    heldButtons.emplace(name, true);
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
        controls.setButton(button->first, button->second);
        button = button->second ? std::next(button) : heldButtons.erase(button);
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

void Context::beginFrame(double now, float delta) noexcept {
    ++frame;
    const PointerFrame& pointer = backend.getPointer();
    drag.advance(pointer.isDown(), pointer.getLastPosition());
    ignoringPointer = 0;
    frameTextCount = 0;
    frameCodePointCount = 0;
    frameDrawListCount = 0;
    for (auto& [name, held] : heldButtons) {
        held = false;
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
    inspector.beginFrame();
    handover.clear();
    messages.beginFrame();
    time = now;
    deltaSeconds = delta;
    frameRequested = false;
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

const std::string& Context::getRedirectId() const {
    return redirectCollection->getId();
}

const NodeEvent::Cell& Context::describeCell(const Component& component, bool notice) const {
    return redirectCollection->describeCell(*redirectCell, component, notice);
}

void Context::blockPointer(const math::Rect& area) {
    if (displayList == nullptr || drawingNode == nullptr) {
        return;
    }

    displayList->enter({.handle = drawingNode->getHandle(), .rect = area, .window = getPointerWindow(), .coverage = PointerCoverage::Block, .ignoresPointer = ignoringPointer > 0});
    displayList->leave();
}

std::uint32_t Context::getPointerWindow() {
    const ImGuiID window = ImGui::GetCurrentWindow()->RootWindow->ID;
    backend.noteGuiWindow(window);
    return window;
}

void Context::addPointerPart(const math::Rect& area, std::uint32_t part, bool claims) {
    if (displayList == nullptr || drawingNode == nullptr) {
        return;
    }

    displayList->enter({.handle = drawingNode->getHandle(), .rect = area, .window = getPointerWindow(), .coverage = PointerCoverage::Take, .ignoresPointer = ignoringPointer > 0, .part = part, .claims = claims});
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

void Context::addTouchControl(const math::Rect& area) {
    backend.addTouchControl(area);
}

void Context::pushEnclosure(const math::Rect& bounds, float radius) {
    enclosures.push_back({.bounds = bounds, .radius = radius, .window = ImGui::GetCurrentWindow()->RootWindow});
}

void Context::popEnclosure() {
    enclosures.pop_back();
}

// A corner of the highlight that lies within the radius of the matching corner of the enclosure, on both axes, rounds by that radius less the inset, so the gap between the two curves stays even.
std::array<float, 4> Context::getInnerRadii(const math::Rect& bounds, float radius) const {
    std::array<float, 4> radii{radius, radius, radius, radius};
    if (enclosures.empty() || enclosures.back().radius <= 0.0F || enclosures.back().window != ImGui::GetCurrentWindow()->RootWindow) {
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
    const ImGuiID window = getCurrentWindowId();
    const bool sameWindow = !reshapes.empty() && reshapes.back().window == window;
    const Reshape outer = getReshape();
    const Reshape whole = compose(outer, shape, center, shift);
    const Reshape inWindow = compose(sameWindow ? reshapes.back().inWindow : Reshape{}, shape, center, shift);
    const Reshape aroundWindow = sameWindow ? reshapes.back().aroundWindow : outer;
    reshapes.push_back({.whole = whole, .inWindow = inWindow, .aroundWindow = aroundWindow, .window = window});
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
    reshapes.push_back({.window = getCurrentWindowId()});
}

// Each root window has its flight window, which every flight of the frame drawn in it appends to, so its draws stay with the draws of its root, such as the GUIs under a modal presentation.
void Context::beginFlight(const math::Rect& area) {
    const ImGuiWindow& outer = *ImGui::GetCurrentWindow();
    const ImGuiID seed = outer.IDStack.back();
    std::array<char, 32> name{};
    std::snprintf(name.data(), name.size(), "##haylen-flight%08X", outer.RootWindow->ID);
    const math::Rect display = backend.getDisplayRect();
    ImGui::SetNextWindowPos(ImGuiConverter::toImVec2(display.getMin()));
    ImGui::SetNextWindowSize(ImGuiConverter::toImVec2(display.getSize()));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0F, 0.0F});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    ImGui::Begin(name.data(), nullptr, flags);
    ImGui::PopStyleVar(2);
    ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
    ImGui::PushOverrideID(seed);
    ImGui::PushClipRect(ImGuiConverter::toImVec2(area.getMin()), ImGuiConverter::toImVec2(area.getMax()), false);
    pushPlainReshape();
}

void Context::endFlight() {
    popReshape();
    ImGui::PopClipRect();
    ImGui::PopID();
    ImGui::End();
}

// The drag layer covers the display above every window of the GUIs, and what draws in it keeps the ids of the window being drawn.
void Context::beginDragLayer() {
    const ImGuiID seed = ImGui::GetCurrentWindow()->IDStack.back();
    const math::Rect display = backend.getDisplayRect();
    ImGui::SetNextWindowPos(ImGuiConverter::toImVec2(display.getMin()));
    ImGui::SetNextWindowSize(ImGuiConverter::toImVec2(display.getSize()));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0F, 0.0F});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    ImGui::Begin(kDragLayerName, nullptr, flags);
    ImGui::PopStyleVar(2);
    ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
    ImGui::PushOverrideID(seed);
    pushPlainReshape();
}

void Context::endDragLayer() {
    popReshape();
    ImGui::PopID();
    ImGui::End();
}

Context::Reshape Context::getReshape() const noexcept {
    return reshapes.empty() ? Reshape{} : reshapes.back().whole;
}

// Reshapes pushed outside a frame, which no window draws, belong to no window.
ImGuiID Context::getCurrentWindowId() noexcept {
    const ImGuiWindow* window = GImGui != nullptr ? GImGui->CurrentWindow : nullptr;
    return window != nullptr ? window->ID : 0;
}

Context::Reshape Context::getWindowReshape() const {
    if (reshapes.empty() || reshapes.back().window != getCurrentWindowId()) {
        return {};
    }

    return reshapes.back().inWindow;
}

// The clips of a window that began inside the nodes being drawn, before any of them pushed a transform in it, lie where the transforms of all of them put them.
Context::Reshape Context::getClipReshape() const noexcept {
    if (reshapes.empty()) {
        return {};
    }

    const ReshapeLevel& level = reshapes.back();
    return level.window == getCurrentWindowId() ? level.aroundWindow : level.whole;
}

DrawListPlayer::Segment Context::makeSegment(const DrawList& list, math::Vec2 offset) const {
    const Reshape reshape = getReshape();
    const math::Color tint = reshape.color.withAlpha(reshape.color.a * ImGui::GetStyle().Alpha);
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

std::optional<math::Rect> Context::getClip() const {
    const Reshape shape = getWindowReshape();
    if (shape.scale.x == 0.0F || shape.scale.y == 0.0F) {
        return std::nullopt;
    }

    const Reshape toNodes{.scale = math::Vec2{1.0F, 1.0F} / shape.scale, .offset = math::Vec2{} - shape.offset / shape.scale};
    return toNodes.apply(ImGuiConverter::toRect(ImGui::GetCurrentWindow()->ClipRect));
}

void Context::pushClip(const math::Rect& bounds) {
    const math::Rect clip = getWindowReshape().apply(bounds);
    ImGui::PushClipRect(ImGuiConverter::toImVec2(clip.getMin()), ImGuiConverter::toImVec2(clip.getMax()), true);
    if (displayList != nullptr) {
        displayList->pushClip(bounds, getPointerWindow());
    }
}

void Context::popClip() const {
    ImGui::PopClipRect();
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

math::Rect Context::mirror(const math::Rect& rect, const math::Rect& area) const noexcept {
    if (!isRightToLeft()) {
        return rect;
    }

    return {area.x + area.getRight() - rect.getRight(), rect.y, rect.width, rect.height};
}

// Across a line, an alignment by baseline places a node at the start, since only the nodes of one row share a baseline.
float Context::alignHorizontally(Alignment alignment, float start, float available, float size) const noexcept {
    const bool leading = alignment == Alignment::Start || alignment == Alignment::Baseline;
    if (isRightToLeft() && (leading || alignment == Alignment::End)) {
        return Component::align(leading ? Alignment::End : Alignment::Start, start, available, size);
    }

    return Component::align(alignment, start, available, size);
}

} // namespace haylen::ui
