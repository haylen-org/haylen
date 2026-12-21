#include "haylen/ui/Theme.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
#include "haylen/ui/ImageLibrary.hpp"
#include "haylen/ui/Scrollbar.hpp"
#include "haylen/ui/motion/Interpolation.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"

namespace haylen::ui {

template <typename Enum, typename Table, typename Projection> std::optional<Enum> Theme::fromName(const Table& names, std::string_view value, Projection projection) noexcept {
    const auto found = std::ranges::find(names, value, projection);
    if (found == names.end()) {
        return std::nullopt;
    }

    return static_cast<Enum>(found - names.begin());
}

float Theme::readAmount(const core::JsonReader& value) {
    return value.readFloat(0.0F, std::numeric_limits<float>::max());
}

// Insets are one number for every side, two for the vertical and horizontal sides, or four from the top clockwise.
math::Insets Theme::readInsets(const core::JsonReader& value) {
    if (value.getValue().is_number()) {
        const float side = readAmount(value);
        return {.left = side, .top = side, .right = side, .bottom = side};
    }

    if (!value.isList() || (value.size() != 2 && value.size() != 4)) {
        value.fail("one, two or four numbers");
    }

    if (value.size() == 2) {
        const float vertical = readAmount(value.item(0));
        const float horizontal = readAmount(value.item(1));
        return {.left = horizontal, .top = vertical, .right = horizontal, .bottom = vertical};
    }

    return {.left = readAmount(value.item(3)), .top = readAmount(value.item(0)), .right = readAmount(value.item(1)), .bottom = readAmount(value.item(2))};
}

math::Rect2D Theme::readRect(const core::JsonReader& value) {
    if (!value.isList() || value.size() != 4) {
        value.fail("four numbers: x, y, width and height");
    }

    return {readAmount(value.item(0)), readAmount(value.item(1)), readAmount(value.item(2)), readAmount(value.item(3))};
}

Theme::Image Theme::readImage(const core::JsonReader& value, const TextureLoader& loadTexture) {
    value.requireObject(kImageKeys);

    graphics::Texture::Options options;
    value.readInto("filter", options.filter);

    // An SVG document rasters while it draws, at the pixels its borders cover, so it loads no texture here.
    const std::string path = value.at("image").readText();
    const bool vector = ImageLibrary::isVector(path);
    const graphics::Texture texture = vector ? graphics::Texture{} : loadTexture(path, options);
    const std::optional<core::JsonReader> pieces = value.find("pieces");
    const std::optional<core::JsonReader> source = value.find("source");
    const std::optional<core::JsonReader> slice = value.find("slice");

    Image image;
    if (vector) {
        image.vector = path;
        image.whole = !pieces && !source;
        image.borders = slice ? readInsets(*slice) : math::Insets{};
    }

    if (pieces) {
        if (!pieces->isList() || pieces->size() != 9) {
            pieces->fail("nine rectangles");
        }

        std::array<math::Rect2D, 9> rects{};
        for (std::size_t index = 0; index < rects.size(); ++index) {
            rects[index] = readRect(pieces->item(index));
        }

        image.slice = graphics2d::NineSlice::fromPieces(texture, rects);
    } else if (!image.whole) {
        const math::Rect2D area = source ? readRect(*source) : math::Rect2D{0.0F, 0.0F, texture.getSize().x, texture.getSize().y};
        const math::Insets borders = slice ? readInsets(*slice) : math::Insets{};
        image.slice = graphics2d::NineSlice::fromBorders(texture, area, borders);
    }

    value.readInto("fill", image.slice.fill);
    if (const std::optional<core::JsonReader> scale = value.find("scale")) {
        image.scale = readAmount(*scale);
        if (image.scale <= 0.0F) {
            scale->fail("a number above 0");
        }
    }

    if (const std::optional<core::JsonReader> padding = value.find("padding")) {
        image.padding = readInsets(*padding);
    }

    value.readInto("tint", image.tint);
    value.readInto("colorize", image.colorize);
    if (image.slice.fill == graphics2d::NineSlice::Fill::Tile) {
        checkTiles(image, value);
    }

    return image;
}

// A cue names its sound file and may set the bus, the volume and the interval, whose defaults are those of `Cue`.
Theme::Cue Theme::readCue(const core::JsonReader& value) {
    value.requireObject({"sound", "bus", "volume", "interval"});

    const core::JsonReader sound = value.at("sound");
    Cue cue{.sound = sound.readText()};
    if (cue.sound.empty()) {
        sound.fail("the path of a sound file");
    }

    if (const std::optional<core::JsonReader> bus = value.find("bus")) {
        cue.bus = bus->readText();
        if (cue.bus.empty()) {
            bus->fail("the name of an audio bus");
        }
    }

    if (const std::optional<core::JsonReader> volume = value.find("volume")) {
        cue.volume = readAmount(*volume);
    }

    if (const std::optional<core::JsonReader> interval = value.find("interval")) {
        cue.interval = readAmount(*interval);
    }

    return cue;
}

// Every copy of a tiled piece covers at least one design unit, so tiling always ends and never draws an unbounded number of copies. A piece without area draws nothing and needs no check.
void Theme::checkTiles(const Image& image, const core::JsonReader& value) {
    for (const std::size_t index : kTiledPieces) {
        const math::Rect2D& piece = image.slice.pieces[index];
        const bool drawn = piece.width > 0.0F && piece.height > 0.0F;
        if (drawn && (piece.width * image.scale < kMinTileSize || piece.height * image.scale < kMinTileSize)) {
            value.failBecause("tiles an edge or the center at less than 1 unit at its scale. Each tiled piece must be at least 1 unit wide and tall.");
        }
    }
}

std::optional<Theme::Color> Theme::colorFromName(std::string_view value) noexcept {
    return fromName<Color>(kColorRoles, value, &ColorRole::name);
}

std::string_view Theme::colorName(Color value) noexcept {
    return kColorRoles[static_cast<std::size_t>(value)].name;
}

std::optional<Theme::Metric> Theme::metricFromName(std::string_view value) noexcept {
    return fromName<Metric>(kMetricRoles, value, &MetricRole::name);
}

platform::TextCurve::Family Theme::getFamily(Font role) noexcept {
    using Family = platform::TextCurve::Family;
    switch (role) {
    case Font::Caption:
        return Family::Caption;
    case Font::Button:
        return Family::Label;
    case Font::Heading:
        return Family::Headline;
    case Font::Title:
        return Family::Title;
    case Font::Body:
    case Font::Monospace:
        return Family::Body;
    }

    return Family::Body;
}

// The type scale lists its families in the order of the families of the text curve, three steps each.
platform::TextCurve::Family Theme::getFamily(TypeRole role) noexcept {
    return static_cast<platform::TextCurve::Family>(static_cast<std::size_t>(role) / 3);
}

Theme Theme::dark() {
    Theme theme;
    theme.name = "dark";
    theme.highContrast = "darkHighContrast";
    for (std::size_t index = 0; index < kColorCount; ++index) {
        theme.colors[index] = math::Color::fromHex(kColorRoles[index].dark);
    }

    for (std::size_t index = 0; index < kMetricCount; ++index) {
        theme.metrics[index] = kMetricRoles[index].value;
    }

    for (std::size_t index = 0; index < kFontCount; ++index) {
        theme.fonts[index].size = kFontSizes[index];
    }

    for (std::size_t index = 0; index < kTypeRoleCount; ++index) {
        theme.typeScale[index] = {.font = "default", .size = kTypeSizes[index], .weight = kTypeWeights[index], .italic = false};
    }

    // Code and columns of numbers keep a glyph for every letter.
    FontStyle& monospace = theme.fonts[static_cast<std::size_t>(Font::Monospace)];
    monospace.font = Backend::kMonospaceFontName;
    monospace.ligatures = false;
    return theme;
}

Theme Theme::light() {
    Theme theme = dark();
    theme.name = "light";
    theme.highContrast = "lightHighContrast";
    for (std::size_t index = 0; index < kColorCount; ++index) {
        theme.colors[index] = math::Color::fromHex(kColorRoles[index].light);
    }

    return theme;
}

Theme Theme::darkHighContrast() {
    Theme theme = dark();
    theme.name = "darkHighContrast";
    theme.highContrast.clear();

    for (std::size_t index = 0; index < kColorCount; ++index) {
        theme.colors[index] = math::Color::fromHex(kColorRoles[index].darkHighContrast);
    }

    return theme;
}

Theme Theme::lightHighContrast() {
    Theme theme = dark();
    theme.name = "lightHighContrast";
    theme.highContrast.clear();

    for (std::size_t index = 0; index < kColorCount; ++index) {
        theme.colors[index] = math::Color::fromHex(kColorRoles[index].lightHighContrast);
    }

    return theme;
}

void Theme::makeSurfacesOpaque() noexcept {
    for (const Color role : {Color::Window, Color::Panel, Color::Raised, Color::Tooltip, Color::Glass}) {
        colors[static_cast<std::size_t>(role)].a = 1.0F;
    }
}

Theme Theme::debug() {
    Theme theme = dark();
    theme.name = kDebugName;
    theme.highContrast.clear();
    for (const DebugColor& color : kDebugColors) {
        theme.setColor(color.role, math::Color::fromHex(color.value));
    }

    for (const DebugMetric& metric : kDebugMetrics) {
        theme.metrics[static_cast<std::size_t>(metric.role)] = metric.value;
    }

    for (std::size_t index = 0; index < kFontCount; ++index) {
        theme.fonts[index].size = kDebugFontSizes[index];
    }

    return theme;
}

Theme Theme::fromJson(const core::JsonReader& document, const Theme& base, const TextureLoader& loadTexture) {
    document.requireObject({"name", "palette", "colors", "metrics", "fonts", "fontFiles", "surfaces", "sounds", "tokens", "components", "classes", "forcedColors", "imageFilter", "scrollPhysics", "highContrast"});

    const core::JsonReader name = document.at("name");
    Theme theme = base;
    theme.name = name.readText();
    if (theme.name.empty()) {
        name.fail("the name of the theme");
    }

    if (const std::optional<core::JsonReader> filter = document.find("imageFilter")) {
        theme.setImageFilter(filter->readName<graphics::Texture::Filter>());
    }

    if (const std::optional<core::JsonReader> physics = document.find("scrollPhysics")) {
        theme.setScrollPhysics(physics->readName<ScrollPhysics>());
    }

    if (const std::optional<core::JsonReader> contrast = document.find("highContrast")) {
        const core::Json& value = contrast->getValue();
        if (value.is_boolean() && !value.get<bool>()) {
            theme.setHighContrast({});
        } else if (value.is_string() && !value.get_ref<const std::string&>().empty()) {
            theme.setHighContrast(value.get<std::string>());
        } else {
            contrast->fail("the name of a theme or false");
        }
    }

    readPalette(theme, document.section("palette"), {});
    readColors(theme, document.section("colors"));
    readMetrics(theme, document.section("metrics"));
    readFontFiles(theme, document.section("fontFiles"));
    readFonts(theme, document.section("fonts"));
    readSurfaces(theme, document.section("surfaces"), loadTexture);
    readSounds(theme, document.section("sounds"));
    readComponents(theme, document.section("components"));
    readClasses(theme, document.section("classes"));
    readTokens(theme, document.section("tokens"));
    readForcedColors(theme, document.section("forcedColors"));
    return theme;
}

void Theme::readColors(Theme& theme, const core::JsonReader& section) {
    for (const auto& [key, value] : section.getValue().items()) {
        const std::optional<Color> role = colorFromName(key);
        if (!role) {
            section.failUnknownKey(key);
        }

        theme.setColor(*role, readThemeColor(theme, section.at(key)));
    }
}

void Theme::readMetrics(Theme& theme, const core::JsonReader& section) {
    for (const auto& [key, value] : section.getValue().items()) {
        const std::optional<Metric> role = metricFromName(key);
        if (!role) {
            section.failUnknownKey(key);
        }

        theme.setMetric(*role, readAmount(section.at(key)));
    }
}

void Theme::readFontFiles(Theme& theme, const core::JsonReader& section) {
    for (const auto& [key, value] : section.getValue().items()) {
        theme.fontFiles[key] = section.at(key).readText();
    }
}

void Theme::readFonts(Theme& theme, const core::JsonReader& section) {
    for (const auto& [key, value] : section.getValue().items()) {
        const std::optional<Font> role = core::EnumNames<Font>::fromName(key);
        if (!role) {
            section.failUnknownKey(key);
        }

        const core::JsonReader font = section.at(key);
        font.requireObject({"font", "size", "bold", "italic", "ligatures"});
        FontStyle style = theme.getFont(*role);
        font.readInto("font", style.font);
        if (const std::optional<core::JsonReader> size = font.find("size")) {
            style.size = readAmount(*size);
        }

        font.readInto("bold", style.bold);
        font.readInto("italic", style.italic);
        font.readInto("ligatures", style.ligatures);
        theme.setFont(*role, std::move(style));
    }
}

void Theme::readSurfaces(Theme& theme, const core::JsonReader& section, const TextureLoader& loadTexture) {
    for (const auto& [key, value] : section.getValue().items()) {
        const std::optional<Surface> role = core::EnumNames<Theme::Surface>::fromName(key);
        if (!role) {
            section.failUnknownKey(key);
        }

        if (value.is_null()) {
            theme.setSurface(*role, std::nullopt);
            continue;
        }

        const core::JsonReader surface = section.at(key);
        if (!loadTexture) {
            surface.failBecause("needs a loader of textures, which the theme was read without.");
        }

        theme.setSurface(*role, readImage(surface, loadTexture));
    }
}

void Theme::readSounds(Theme& theme, const core::JsonReader& section) {
    for (const auto& [key, value] : section.getValue().items()) {
        const std::optional<Sound> role = core::EnumNames<Theme::Sound>::fromName(key);
        if (!role) {
            section.failUnknownKey(key);
        }

        if (value.is_null() || (value.is_boolean() && !value.get<bool>())) {
            theme.setSound(*role, std::nullopt);
            continue;
        }

        theme.setSound(*role, readCue(section.at(key)));
    }
}

const Theme::Image* Theme::getSurface(Surface role) const noexcept {
    const std::optional<Image>& image = surfaces[static_cast<std::size_t>(role)];
    return image ? &*image : nullptr;
}

const Theme::Cue* Theme::getSound(Sound role) const noexcept {
    const std::optional<Cue>& cue = sounds[static_cast<std::size_t>(role)];
    return cue ? &*cue : nullptr;
}

void Theme::setMetric(Metric role, float value) {
    if (!(value >= 0.0F) || !std::isfinite(value)) {
        throw std::invalid_argument("A theme metric must be a non-negative number.");
    }

    metrics[static_cast<std::size_t>(role)] = value;
}

void Theme::setFont(Font role, FontStyle value) {
    if (value.font.empty() || !(value.size > 0.0F)) {
        throw std::invalid_argument("A theme font needs a font name and a positive size.");
    }

    fonts[static_cast<std::size_t>(role)] = std::move(value);
}

void Theme::setSurface(Surface role, std::optional<Image> value) {
    surfaces[static_cast<std::size_t>(role)] = std::move(value);
}

void Theme::setSound(Sound role, std::optional<Cue> value) {
    const bool valid = !value || (!value->sound.empty() && !value->bus.empty() && value->volume >= 0.0F && std::isfinite(value->volume) && value->interval >= 0.0F && std::isfinite(value->interval));
    if (!valid) {
        throw std::invalid_argument("A theme sound needs a sound file, a bus, and a volume and an interval that are non-negative numbers.");
    }

    sounds[static_cast<std::size_t>(role)] = std::move(value);
}

// ImGui insets the grab of a scroll bar by the same padding on every side, which it rounds down to whole units, so the padding is the gap rounded up, and a child window without padding keeps its content that far from the grab too.
void Theme::applyTo(ImGuiStyle& style, float pointsPerUnit) const {
    const float barSize = getMetric(Metric::ScrollbarSize);
    const float barPadding = std::ceil(std::max(Scrollbar::getGap(getMetric(Metric::ScrollbarGap), pointsPerUnit), getMetric(Metric::ScrollbarInset)));
    style.WindowRounding = getMetric(Metric::PanelRadius);
    style.ChildRounding = getMetric(Metric::ControlRadius);
    style.PopupRounding = getMetric(Metric::PanelRadius);
    style.DisabledAlpha = getMetric(Metric::DisabledOpacity);
    style.FrameRounding = getMetric(Metric::ControlRadius) * 0.5F;
    style.GrabRounding = getMetric(Metric::ControlRadius) * 0.5F;
    style.TabRounding = getMetric(Metric::ControlRadius) * 0.5F;
    style.ScrollbarRounding = barSize * 0.5F;
    style.ScrollbarSize = barSize + barPadding * 2.0F;
    style.ScrollbarPadding = barPadding;
    style.WindowPadding = {getMetric(Metric::PanelPadding), getMetric(Metric::PanelPadding)};
    style.FramePadding = {getMetric(Metric::ControlPaddingX) * 0.5F, getMetric(Metric::ControlPaddingY) * 0.5F};
    style.ItemSpacing = {getMetric(Metric::ItemSpacing), getMetric(Metric::ItemSpacing) * 0.5F};
    style.WindowBorderSize = getMetric(Metric::BorderWidth) * 0.5F;
    style.FrameBorderSize = 0.0F;
    style.InputTextCursorSize = getMetric(Metric::CaretWidth);

    // Windows keep their title bar for the title and the close button, as the windows of the UI do, and fold with a double press on it.
    style.WindowMenuButtonPosition = ImGuiDir_None;

    ImVec4* imguiColors = style.Colors;
    imguiColors[ImGuiCol_Text] = ImGuiConverter::toImVec4(getColor(Color::Text));
    imguiColors[ImGuiCol_TextDisabled] = ImGuiConverter::toImVec4(getColor(Color::TextDisabled));
    imguiColors[ImGuiCol_WindowBg] = ImGuiConverter::toImVec4(getColor(Color::Window));
    imguiColors[ImGuiCol_ChildBg] = ImGuiConverter::toImVec4(math::Color::transparent());
    imguiColors[ImGuiCol_PopupBg] = ImGuiConverter::toImVec4(getColor(Color::Raised));
    imguiColors[ImGuiCol_Border] = ImGuiConverter::toImVec4(getColor(Color::Border));
    imguiColors[ImGuiCol_FrameBg] = ImGuiConverter::toImVec4(getColor(Color::Raised));
    imguiColors[ImGuiCol_FrameBgHovered] = ImGuiConverter::toImVec4(getColor(Color::BorderStrong));
    imguiColors[ImGuiCol_FrameBgActive] = ImGuiConverter::toImVec4(getColor(Color::AccentBackground));
    imguiColors[ImGuiCol_TitleBg] = ImGuiConverter::toImVec4(getColor(Color::Panel));
    imguiColors[ImGuiCol_TitleBgActive] = ImGuiConverter::toImVec4(getColor(Color::Raised));
    imguiColors[ImGuiCol_TitleBgCollapsed] = ImGuiConverter::toImVec4(getColor(Color::Panel));
    imguiColors[ImGuiCol_MenuBarBg] = ImGuiConverter::toImVec4(getColor(Color::Panel));
    imguiColors[ImGuiCol_ScrollbarBg] = ImGuiConverter::toImVec4(math::Color::transparent());
    imguiColors[ImGuiCol_ScrollbarGrab] = ImGuiConverter::toImVec4(getColor(Color::Scrollbar));
    imguiColors[ImGuiCol_ScrollbarGrabHovered] = ImGuiConverter::toImVec4(getColor(Color::ScrollbarHover));
    imguiColors[ImGuiCol_ScrollbarGrabActive] = ImGuiConverter::toImVec4(getColor(Color::ScrollbarHover));
    imguiColors[ImGuiCol_CheckMark] = ImGuiConverter::toImVec4(getColor(Color::Accent));
    imguiColors[ImGuiCol_SliderGrab] = ImGuiConverter::toImVec4(getColor(Color::Accent));
    imguiColors[ImGuiCol_SliderGrabActive] = ImGuiConverter::toImVec4(getColor(Color::AccentStrong));
    imguiColors[ImGuiCol_Button] = ImGuiConverter::toImVec4(getColor(Color::Raised));
    imguiColors[ImGuiCol_ButtonHovered] = ImGuiConverter::toImVec4(getColor(Color::BorderStrong));
    imguiColors[ImGuiCol_ButtonActive] = ImGuiConverter::toImVec4(getColor(Color::Accent));
    imguiColors[ImGuiCol_Header] = ImGuiConverter::toImVec4(getColor(Color::Selection));
    imguiColors[ImGuiCol_HeaderHovered] = ImGuiConverter::toImVec4(getColor(Color::AccentBackground));
    imguiColors[ImGuiCol_HeaderActive] = ImGuiConverter::toImVec4(getColor(Color::Selection));
    imguiColors[ImGuiCol_Separator] = ImGuiConverter::toImVec4(getColor(Color::Border));
    imguiColors[ImGuiCol_SeparatorHovered] = ImGuiConverter::toImVec4(getColor(Color::Accent));
    imguiColors[ImGuiCol_SeparatorActive] = ImGuiConverter::toImVec4(getColor(Color::AccentStrong));
    imguiColors[ImGuiCol_ResizeGrip] = ImGuiConverter::toImVec4(getColor(Color::Border));
    imguiColors[ImGuiCol_ResizeGripHovered] = ImGuiConverter::toImVec4(getColor(Color::Accent));
    imguiColors[ImGuiCol_ResizeGripActive] = ImGuiConverter::toImVec4(getColor(Color::AccentStrong));
    imguiColors[ImGuiCol_Tab] = ImGuiConverter::toImVec4(getColor(Color::Panel));
    imguiColors[ImGuiCol_TabHovered] = ImGuiConverter::toImVec4(getColor(Color::AccentBackground));
    imguiColors[ImGuiCol_TabSelected] = ImGuiConverter::toImVec4(getColor(Color::Raised));
    imguiColors[ImGuiCol_TabSelectedOverline] = ImGuiConverter::toImVec4(getColor(Color::Accent));
    imguiColors[ImGuiCol_PlotLines] = ImGuiConverter::toImVec4(getColor(Color::Accent));
    imguiColors[ImGuiCol_PlotHistogram] = ImGuiConverter::toImVec4(getColor(Color::Accent));
    imguiColors[ImGuiCol_TableHeaderBg] = ImGuiConverter::toImVec4(getColor(Color::Raised));
    imguiColors[ImGuiCol_TableBorderStrong] = ImGuiConverter::toImVec4(getColor(Color::BorderStrong));
    imguiColors[ImGuiCol_TableBorderLight] = ImGuiConverter::toImVec4(getColor(Color::Border));
    imguiColors[ImGuiCol_TableRowBgAlt] = ImGuiConverter::toImVec4(getColor(Color::Hover));
    imguiColors[ImGuiCol_TextSelectedBg] = ImGuiConverter::toImVec4(getColor(Color::Selection));
    imguiColors[ImGuiCol_InputTextCursor] = ImGuiConverter::toImVec4(getColor(Color::Caret));
    imguiColors[ImGuiCol_NavCursor] = ImGuiConverter::toImVec4(getColor(Color::Focus));
    imguiColors[ImGuiCol_ModalWindowDimBg] = ImGuiConverter::toImVec4(getColor(Color::Overlay));
}

// A kind maps to its style, whose `variants` maps the names of its variants to their styles, and the errors of a style name the place in the theme, such as `components.button.variants.primary`.
void Theme::readComponents(Theme& theme, const core::JsonReader& section) {
    for (const auto& [kind, value] : section.getValue().items()) {
        const std::string path = "theme.components." + kind;
        section.at(kind).requireObject();

        core::Json own = value;
        own.erase("variants");
        theme.setComponentStyle(kind, {}, std::make_shared<const ComponentStyle>(ComponentStyle::fromJson(own, path)));
        const std::optional<core::JsonReader> variants = section.at(kind).find("variants");
        if (!variants) {
            continue;
        }

        variants->requireObject();
        for (const auto& [variant, style] : variants->getValue().items()) {
            theme.setComponentStyle(kind, variant, std::make_shared<const ComponentStyle>(ComponentStyle::fromJson(style, path + ".variants." + variant)));
        }
    }
}

void Theme::readClasses(Theme& theme, const core::JsonReader& section) {
    for (const auto& [className, value] : section.getValue().items()) {
        theme.setClass(className, std::make_shared<const ComponentStyle>(ComponentStyle::fromJson(value, "theme.classes." + className)));
    }
}

const ComponentStyle* Theme::findComponentStyle(std::string_view kind, std::string_view variant) const noexcept {
    const auto found = componentStyles.find(kind);
    if (found == componentStyles.end()) {
        return nullptr;
    }

    if (variant.empty()) {
        return found->second.style.get();
    }

    const auto named = found->second.variants.find(variant);
    return named != found->second.variants.end() ? named->second.get() : nullptr;
}

void Theme::setComponentStyle(std::string_view kind, std::string_view variant, std::shared_ptr<const ComponentStyle> style) {
    KindStyles& styles = componentStyles[std::string(kind)];
    if (variant.empty()) {
        styles.style = std::move(style);
        return;
    }

    styles.variants.insert_or_assign(std::string(variant), std::move(style));
}

const ComponentStyle* Theme::findClass(std::string_view className) const noexcept {
    const auto found = classes.find(className);
    return found != classes.end() ? found->second.get() : nullptr;
}

void Theme::setClass(std::string className, std::shared_ptr<const ComponentStyle> style) {
    classes.insert_or_assign(std::move(className), std::move(style));
}

// The metrics that density scales are the heights of controls and rows and the gaps between them.
const std::bitset<Theme::kMetricCount> Theme::kDensityMetrics = makeDensityMetrics();

const std::array<Theme::ForcedColor, Theme::kColorCount> Theme::kForcedColors = makeForcedColors();

std::bitset<Theme::kMetricCount> Theme::makeDensityMetrics() {
    std::bitset<kMetricCount> scaled;
    for (const Metric metric : {Metric::ControlHeight, Metric::ControlPaddingY, Metric::ItemSpacing, Metric::ListRowHeight, Metric::ChipHeight, Metric::ContentSpacing, Metric::RowPadding}) {
        scaled.set(static_cast<std::size_t>(metric));
    }

    return scaled;
}

std::array<Theme::ForcedColor, Theme::kColorCount> Theme::makeForcedColors() {
    using Role = platform::SystemColors::Role;
    std::array<ForcedColor, kColorCount> mapped{};

    mapForced(mapped, {Color::Background, Color::Window, Color::Panel, Color::Raised, Color::Tooltip, Color::Glass, Color::SuccessBackground, Color::WarningBackground, Color::DangerBackground, Color::InformationBackground}, Role::Canvas, 1.0F);
    mapForced(mapped, {Color::Overlay}, Role::Canvas, 0.85F);
    mapForced(mapped, {Color::Shadow, Color::SurfaceTint}, Role::Canvas, 0.0F);
    mapForced(mapped, {Color::Text, Color::TextMuted, Color::OnTooltip, Color::Caret, Color::Border, Color::BorderStrong, Color::Scrollbar, Color::SuccessText, Color::WarningText, Color::DangerText, Color::InformationText}, Role::CanvasText, 1.0F);
    mapForced(mapped, {Color::TextDisabled, Color::Track}, Role::GrayText, 1.0F);
    mapForced(mapped, {Color::Hover}, Role::Highlight, 0.3F);
    mapForced(mapped, {Color::Pressed, Color::AccentBackground}, Role::Highlight, 0.5F);
    mapForced(mapped, {Color::Selection, Color::Focus, Color::ScrollbarHover, Color::Accent, Color::AccentHover, Color::AccentStrong, Color::Success, Color::Warning, Color::Danger, Color::DangerHover, Color::DangerStrong, Color::Information}, Role::Highlight, 1.0F);
    mapForced(mapped, {Color::OnAccent, Color::OnSuccess, Color::OnWarning, Color::OnDanger, Color::OnInformation}, Role::HighlightText, 1.0F);
    mapForced(mapped, {Color::AccentText}, Role::LinkText, 1.0F);
    mapForced(mapped, {Color::ScrollbarTrack, Color::Knob}, Role::ButtonFace, 1.0F);
    return mapped;
}

void Theme::mapForced(std::array<ForcedColor, kColorCount>& mapped, std::initializer_list<Color> roles, platform::SystemColors::Role color, float alpha) noexcept {
    for (const Color role : roles) {
        mapped[static_cast<std::size_t>(role)] = {.color = color, .alpha = alpha};
    }
}

Theme::Tokens Theme::Tokens::getLayout() const noexcept {
    std::bitset<kCount> layout;
    for (std::size_t index = kMetricStart; index < kElevationStart; ++index) {
        layout.set(index);
    }

    for (std::size_t index = kTypeStart; index < kPalette; ++index) {
        layout.set(index);
    }

    Tokens result;
    result.bits = bits & layout;
    return result;
}

math::Color Theme::readThemeColor(const Theme& theme, const core::JsonReader& value) {
    const core::Json& color = value.getValue();
    if (!color.is_string() || !color.get_ref<const std::string&>().starts_with(kPalettePrefix)) {
        return value.readColor();
    }

    const std::string_view name = std::string_view(color.get_ref<const std::string&>()).substr(kPalettePrefix.size());
    const math::Color* found = theme.findPaletteColor(name);
    if (found == nullptr) {
        value.failBecause("names the palette color \"" + std::string(name) + "\", which the palette of the theme does not hold.");
    }

    return *found;
}

// The palette nests groups of colors at any depth, whose names join their keys with dots.
void Theme::readPalette(Theme& theme, const core::JsonReader& section, const std::string& prefix) {
    for (const auto& [key, value] : section.getValue().items()) {
        const core::JsonReader entry = section.at(key);
        if (key.empty() || key.find_first_of(". ") != std::string::npos) {
            entry.failBecause("has a name with a dot or a space, which the names of the palette never hold.");
        }

        const std::string name = prefix + key;
        if (value.is_object()) {
            readPalette(theme, entry, name + ".");
            continue;
        }

        theme.setPaletteColor(name, entry.readColor());
    }
}

void Theme::readTokens(Theme& theme, const core::JsonReader& section) {
    section.requireObject({"space", "radius", "elevation", "motion", "type", "density"});
    readLengths(theme, section.section("space"), "space");
    readLengths(theme, section.section("radius"), "radius");
    readElevations(theme, section.section("elevation"));
    readMotion(theme, section.section("motion"));
    readTypeScale(theme, section.section("type"));
    if (const std::optional<core::JsonReader> density = section.find("density")) {
        theme.setDensity(density->readName<Theme::Density>());
    }
}

void Theme::readLengths(Theme& theme, const core::JsonReader& section, std::string_view group) {
    for (const auto& [key, value] : section.getValue().items()) {
        const std::optional<Length> token = Theme::LengthTokens::fromName(std::string(group) + "." + key);
        if (!token) {
            section.failUnknownKey(key);
        }

        theme.setLength(*token, readAmount(section.at(key)));
    }
}

// A level names the shadows and the tint it changes over the level of the base theme, or over no shadow when the base leaves the level to the metrics.
void Theme::readElevations(Theme& theme, const core::JsonReader& section) {
    for (const auto& [key, value] : section.getValue().items()) {
        const bool known = key.size() == 1 && key[0] >= '0' && key[0] < static_cast<char>('0' + kElevationCount);
        if (!known) {
            section.failUnknownKey(key);
        }

        const core::JsonReader entry = section.at(key);
        entry.requireObject({"key", "ambient", "tint"});
        const auto level = static_cast<std::size_t>(key[0] - '0');
        Elevation elevation = theme.getElevation(level).value_or(Elevation{});
        if (const std::optional<core::JsonReader> cast = entry.find("key")) {
            elevation.key = readCast(*cast, elevation.key);
        }

        if (const std::optional<core::JsonReader> cast = entry.find("ambient")) {
            elevation.ambient = readCast(*cast, elevation.ambient);
        }

        if (const std::optional<core::JsonReader> tint = entry.find("tint")) {
            elevation.tint = readAmount(*tint);
        }

        theme.setElevation(level, elevation);
    }
}

Theme::Cast Theme::readCast(const core::JsonReader& value, Cast cast) {
    value.requireObject({"x", "y", "blur", "spread", "opacity", "color"});
    value.readInto("x", cast.x);
    value.readInto("y", cast.y);
    value.readInto("spread", cast.spread);
    if (const std::optional<core::JsonReader> blur = value.find("blur")) {
        cast.blur = readAmount(*blur);
    }

    if (const std::optional<core::JsonReader> opacity = value.find("opacity")) {
        cast.opacity = opacity->readFloat(0.0F, 1.0F);
    }

    if (const std::optional<core::JsonReader> color = value.find("color")) {
        const std::optional<Color> role = colorFromName(color->readText());
        if (!role) {
            color->fail("a color role of the theme, such as \"shadow\"");
        }

        cast.color = *role;
    }

    return cast;
}

void Theme::readMotion(Theme& theme, const core::JsonReader& section) {
    section.requireObject({"durations", "easings", "springs"});
    const core::JsonReader durations = section.section("durations");
    for (const auto& [key, value] : durations.getValue().items()) {
        const std::optional<Duration> token = core::EnumNames<Theme::Duration>::fromName(key);
        if (!token) {
            durations.failUnknownKey(key);
        }

        theme.setDuration(*token, readAmount(durations.at(key)));
    }

    const core::JsonReader easings = section.section("easings");
    for (const auto& [key, value] : easings.getValue().items()) {
        const std::optional<Easing> token = core::EnumNames<Theme::Easing>::fromName(key);
        if (!token) {
            easings.failUnknownKey(key);
        }

        const core::JsonReader easing = easings.at(key);
        if (!easing.isList() || easing.size() != 4) {
            easing.fail("four numbers, the points x1, y1, x2 and y2 of a cubic Bézier curve");
        }

        // The points x1 and x2 stay from 0 to 1, since time moves only forward.
        const Bezier curve{.x1 = easing.item(0).readFloat(0.0F, 1.0F), .y1 = easing.item(1).readFloat(), .x2 = easing.item(2).readFloat(0.0F, 1.0F), .y2 = easing.item(3).readFloat()};
        theme.setEasing(*token, curve);
    }

    const core::JsonReader springs = section.section("springs");
    for (const auto& [key, value] : springs.getValue().items()) {
        const std::optional<Spring> token = core::EnumNames<Theme::Spring>::fromName(key);
        if (!token) {
            springs.failUnknownKey(key);
        }

        const core::JsonReader entry = springs.at(key);
        entry.requireObject({"stiffness", "damping", "mass"});
        SpringValues spring = theme.getSpring(*token);
        for (const auto& [field, member] : {std::pair{"stiffness", &spring.stiffness}, std::pair{"damping", &spring.damping}, std::pair{"mass", &spring.mass}}) {
            if (const std::optional<core::JsonReader> number = entry.find(field)) {
                *member = readAmount(*number);
            }
        }

        theme.setSpring(*token, spring);
    }
}

void Theme::readTypeScale(Theme& theme, const core::JsonReader& section) {
    for (const auto& [key, value] : section.getValue().items()) {
        const std::optional<TypeRole> role = core::EnumNames<Theme::TypeRole>::fromName(key);
        if (!role) {
            section.failUnknownKey(key);
        }

        const core::JsonReader step = section.at(key);
        step.requireObject({"font", "size", "weight", "italic"});
        TypeStyle style = theme.getType(*role);
        if (const std::optional<core::JsonReader> font = step.find("font")) {
            style.font = font->readText();
            if (style.font.empty()) {
                font->fail("the name of a font");
            }
        }

        if (const std::optional<core::JsonReader> size = step.find("size")) {
            style.size = readAmount(*size);
        }

        if (const std::optional<core::JsonReader> weight = step.find("weight")) {
            style.weight = weight->readWhole<int>();
            if (style.weight < kLightestWeight || style.weight > kHeaviestWeight) {
                weight->fail("a whole number from 100 to 900");
            }
        }

        step.readInto("italic", style.italic);
        theme.setType(*role, std::move(style));
    }
}

// A role maps to a system color by its name, or to an object with the name in `color` and the share of alpha the role keeps in `alpha`.
void Theme::readForcedColors(Theme& theme, const core::JsonReader& section) {
    for (const auto& [key, value] : section.getValue().items()) {
        const std::optional<Color> role = colorFromName(key);
        if (!role) {
            section.failUnknownKey(key);
        }

        const core::JsonReader entry = section.at(key);
        if (!value.is_object()) {
            theme.setForcedColor(*role, {.color = entry.readName<platform::SystemColors::Role>(), .alpha = 1.0F});
            continue;
        }

        entry.requireObject({"color", "alpha"});
        const platform::SystemColors::Role color = entry.at("color").readName<platform::SystemColors::Role>();
        const float alpha = entry.find("alpha") ? readAmount(entry.at("alpha")) : 1.0F;
        theme.setForcedColor(*role, {.color = color, .alpha = alpha});
    }
}

const math::Color* Theme::findPaletteColor(std::string_view paletteName) const noexcept {
    const auto found = palette.find(paletteName);
    return found != palette.end() ? &found->second : nullptr;
}

void Theme::setPaletteColor(std::string paletteName, math::Color value) {
    if (paletteName.empty()) {
        throw std::invalid_argument("A color of the palette needs a name.");
    }

    palette.insert_or_assign(std::move(paletteName), value);
}

void Theme::setLength(Length token, float value) {
    if (!(value >= 0.0F) || !std::isfinite(value)) {
        throw std::invalid_argument("A length token of a theme must be a non-negative number.");
    }

    lengths[static_cast<std::size_t>(token)] = value;
}

void Theme::setElevation(std::size_t level, std::optional<Elevation> value) {
    if (level >= kElevationCount) {
        throw std::invalid_argument("A level of elevation must be from 0 to 5.");
    }

    const auto valid = [](const Cast& cast) { return std::isfinite(cast.x) && std::isfinite(cast.y) && std::isfinite(cast.spread) && cast.blur >= 0.0F && std::isfinite(cast.blur) && cast.opacity >= 0.0F && cast.opacity <= 1.0F; };
    if (value && (!valid(value->key) || !valid(value->ambient) || !(value->tint >= 0.0F && value->tint <= 1.0F))) {
        throw std::invalid_argument("A level of elevation needs finite shadows with a blur that is not negative, opacities from 0 to 1 and a tint from 0 to 1.");
    }

    elevations[level] = value;
}

void Theme::setDuration(Duration token, float seconds) {
    if (!(seconds >= 0.0F) || !std::isfinite(seconds)) {
        throw std::invalid_argument("A duration of a theme must be a non-negative number of seconds.");
    }

    durations[static_cast<std::size_t>(token)] = seconds;
}

void Theme::setEasing(Easing token, Bezier value) {
    const bool valid = value.x1 >= 0.0F && value.x1 <= 1.0F && value.x2 >= 0.0F && value.x2 <= 1.0F && std::isfinite(value.y1) && std::isfinite(value.y2);
    if (!valid) {
        throw std::invalid_argument("An easing of a theme must be a cubic Bézier curve whose x values lie from 0 to 1.");
    }

    easings[static_cast<std::size_t>(token)] = value;
}

void Theme::setSpring(Spring token, SpringValues value) {
    const bool valid = value.stiffness > 0.0F && std::isfinite(value.stiffness) && value.damping > 0.0F && std::isfinite(value.damping) && value.mass > 0.0F && std::isfinite(value.mass);
    if (!valid) {
        throw std::invalid_argument("A spring of a theme needs a positive stiffness, damping and mass, since a spring without damping never comes to rest.");
    }

    springs[static_cast<std::size_t>(token)] = value;
}

void Theme::setType(TypeRole role, TypeStyle value) {
    if (value.font.empty() || !(value.size > 0.0F) || !std::isfinite(value.size) || value.weight < kLightestWeight || value.weight > kHeaviestWeight) {
        throw std::invalid_argument("A step of the type scale needs a font name, a positive size and a weight from 100 to 900.");
    }

    typeScale[static_cast<std::size_t>(role)] = std::move(value);
}

void Theme::setDensity(Density value) noexcept {
    density = value;
    densityScale = kDensityScales[static_cast<std::size_t>(value)];
}

void Theme::setForcedColor(Color role, ForcedColor value) {
    if (!(value.alpha >= 0.0F && value.alpha <= 1.0F)) {
        throw std::invalid_argument("The alpha of a forced color must be from 0 to 1.");
    }

    forcedColors[static_cast<std::size_t>(role)] = value;
}

void Theme::applyForcedColors(const platform::SystemColors& system) noexcept {
    for (std::size_t index = 0; index < kColorCount; ++index) {
        const ForcedColor& forced = forcedColors[index];
        const math::Color color = system.get(forced.color);
        colors[index] = color.withAlpha(color.a * forced.alpha);
    }
}

bool Theme::isSameStyle(const std::shared_ptr<const ComponentStyle>& first, const std::shared_ptr<const ComponentStyle>& second) noexcept {
    return first == second || (first != nullptr && second != nullptr && first->getDefinition() == second->getDefinition());
}

bool Theme::isSameImage(const std::optional<Image>& first, const std::optional<Image>& second) noexcept {
    if (!first || !second) {
        return first.has_value() == second.has_value();
    }

    const graphics2d::NineSlice& one = first->slice;
    const graphics2d::NineSlice& other = second->slice;
    const bool sameSlice = one.texture == other.texture && one.pieces == other.pieces && one.fill == other.fill;
    return sameSlice && first->scale == second->scale && first->padding == second->padding && first->tint == second->tint && first->colorize == second->colorize && first->vector == second->vector && first->borders == second->borders && first->whole == second->whole;
}

// A token whose value differs is marked, and so is a kind whose component style or one of whose variants reads from a different table, compared by the tables they were read from.
Theme::Changes Theme::compare(const Theme& from, const Theme& to) {
    Changes changes;
    for (std::size_t index = 0; index < kColorCount; ++index) {
        if (from.colors[index] != to.colors[index]) {
            changes.tokens.add(static_cast<Color>(index));
        }
    }

    for (std::size_t index = 0; index < kMetricCount; ++index) {
        if (from.getMetric(static_cast<Metric>(index)) != to.getMetric(static_cast<Metric>(index))) {
            changes.tokens.add(static_cast<Metric>(index));
        }
    }

    for (std::size_t index = 0; index < kFontCount; ++index) {
        if (from.fonts[index] != to.fonts[index]) {
            changes.tokens.add(static_cast<Font>(index));
        }
    }

    for (std::size_t index = 0; index < kSurfaceCount; ++index) {
        if (!isSameImage(from.surfaces[index], to.surfaces[index])) {
            changes.tokens.add(static_cast<Surface>(index));
        }
    }

    for (std::size_t index = 0; index < kLengthCount; ++index) {
        if (from.lengths[index] != to.lengths[index]) {
            changes.tokens.add(static_cast<Length>(index));
        }
    }

    for (std::size_t index = 0; index < kElevationCount; ++index) {
        if (from.elevations[index] != to.elevations[index]) {
            changes.tokens.addElevation(index);
        }
    }

    for (std::size_t index = 0; index < kTypeRoleCount; ++index) {
        if (from.typeScale[index] != to.typeScale[index]) {
            changes.tokens.add(static_cast<TypeRole>(index));
        }
    }

    if (from.palette != to.palette) {
        changes.tokens.add(Tokens::kPalette);
    }

    // The elevation casts its shadows in the colors of the theme and so does a level left to the metrics, so a change of either marks every level.
    if (changes.tokens.has(Color::Shadow) || changes.tokens.has(Color::SurfaceTint) || changes.tokens.has(Metric::ShadowSize) || changes.tokens.has(Metric::ShadowOffset)) {
        for (std::size_t index = 0; index < kElevationCount; ++index) {
            changes.tokens.addElevation(index);
        }
    }

    std::vector<std::string_view> kinds;
    for (const auto& [kind, styles] : from.componentStyles) {
        kinds.push_back(kind);
    }

    for (const auto& [kind, styles] : to.componentStyles) {
        kinds.push_back(kind);
    }

    std::ranges::sort(kinds);
    const auto [repeated, end] = std::ranges::unique(kinds);
    kinds.erase(repeated, end);
    static const KindStyles& none = *new const KindStyles();
    for (const std::string_view kind : kinds) {
        const auto first = from.componentStyles.find(kind);
        const auto second = to.componentStyles.find(kind);
        const KindStyles& one = first != from.componentStyles.end() ? first->second : none;
        const KindStyles& other = second != to.componentStyles.end() ? second->second : none;
        bool same = isSameStyle(one.style, other.style) && one.variants.size() == other.variants.size();
        for (auto variant = one.variants.begin(); same && variant != one.variants.end(); ++variant) {
            const auto match = other.variants.find(variant->first);
            same = match != other.variants.end() && isSameStyle(variant->second, match->second);
        }

        if (!same) {
            changes.kinds.emplace_back(kind);
        }
    }

    bool sameClasses = from.classes.size() == to.classes.size();
    for (auto entry = from.classes.begin(); sameClasses && entry != from.classes.end(); ++entry) {
        const auto match = to.classes.find(entry->first);
        sameClasses = match != to.classes.end() && isSameStyle(entry->second, match->second);
    }

    changes.classes = !sameClasses;
    changes.images = from.imageFilter != to.imageFilter;
    return changes;
}

float Theme::lerpNumber(float from, float to, float share) noexcept {
    return from + (to - from) * share;
}

Theme::Cast Theme::lerpCast(const Cast& from, const Cast& to, float share) noexcept {
    return {.x = lerpNumber(from.x, to.x, share), .y = lerpNumber(from.y, to.y, share), .blur = lerpNumber(from.blur, to.blur, share), .spread = lerpNumber(from.spread, to.spread, share), .opacity = lerpNumber(from.opacity, to.opacity, share), .color = share < 0.5F ? from.color : to.color};
}

Theme::Elevation Theme::lerpElevation(const Elevation& from, const Elevation& to, float share) noexcept {
    return {.key = lerpCast(from.key, to.key, share), .ambient = lerpCast(from.ambient, to.ambient, share), .tint = lerpNumber(from.tint, to.tint, share)};
}

Theme Theme::lerp(const Theme& from, const Theme& to, float share) {
    if (share >= 1.0F) {
        return to;
    }

    Theme theme = share < 0.5F ? from : to;
    for (std::size_t index = 0; index < kColorCount; ++index) {
        theme.colors[index] = Interpolation::lerpColor(from.colors[index], to.colors[index], share);
    }

    for (std::size_t index = 0; index < kMetricCount; ++index) {
        theme.metrics[index] = lerpNumber(from.metrics[index], to.metrics[index], share);
    }

    for (std::size_t index = 0; index < kFontCount; ++index) {
        theme.fonts[index].size = lerpNumber(from.fonts[index].size, to.fonts[index].size, share);
    }

    for (std::size_t index = 0; index < kLengthCount; ++index) {
        theme.lengths[index] = lerpNumber(from.lengths[index], to.lengths[index], share);
    }

    for (std::size_t index = 0; index < kTypeRoleCount; ++index) {
        theme.typeScale[index].size = lerpNumber(from.typeScale[index].size, to.typeScale[index].size, share);
    }

    for (std::size_t index = 0; index < kElevationCount; ++index) {
        const std::optional<Elevation>& first = from.elevations[index];
        const std::optional<Elevation>& second = to.elevations[index];
        if (first && second) {
            theme.elevations[index] = lerpElevation(*first, *second, share);
        }
    }

    // The palette between two themes holds the colors of both, so a style that names a color of either theme resolves through the whole transition, and a color that only one of them holds keeps its value.
    theme.palette = from.palette;
    theme.palette.insert(to.palette.begin(), to.palette.end());
    for (auto& [name, color] : theme.palette) {
        const math::Color* first = from.findPaletteColor(name);
        const math::Color* second = to.findPaletteColor(name);
        if (first != nullptr && second != nullptr) {
            color = Interpolation::lerpColor(*first, *second, share);
        }
    }

    theme.densityScale = lerpNumber(from.densityScale, to.densityScale, share);
    return theme;
}

} // namespace haylen::ui
