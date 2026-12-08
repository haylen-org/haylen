#include "haylen/ui/Theme.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
#include "haylen/ui/ImageLibrary.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Scrollbar.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"

namespace haylen::ui {

template <typename Enum, typename Table, typename Projection> std::optional<Enum> Theme::fromName(const Table& names, std::string_view value, Projection projection) noexcept {
    const auto found = std::ranges::find(names, value, projection);
    if (found == names.end()) {
        return std::nullopt;
    }

    return static_cast<Enum>(found - names.begin());
}

math::Color Theme::readColor(const core::Json& value, const std::string& context) {
    const std::optional<math::Color> color = value.is_string() ? math::Color::parse(value.get<std::string>()) : std::nullopt;
    if (!color) {
        throw std::invalid_argument(context + " must be a color such as \"#FF2E7D32\".");
    }

    return *color;
}

float Theme::readNumber(const core::Json& value, const std::string& context) {
    if (!value.is_number() || !std::isfinite(value.get<double>()) || value.get<double>() < 0.0) {
        throw std::invalid_argument(context + " must be a non-negative number.");
    }

    return core::JsonNumber::toFloat(value);
}

// Insets are one number for every side, two for the vertical and horizontal sides, or four from the top clockwise.
math::Insets Theme::readInsets(const core::Json& value, const std::string& context) {
    std::vector<float> sides;
    if (value.is_number()) {
        sides.assign(4, readNumber(value, context));
    } else if (value.is_array() && (value.size() == 2 || value.size() == 4)) {
        for (const core::Json& side : value) {
            sides.push_back(readNumber(side, context));
        }
    } else {
        throw std::invalid_argument(context + " must be one, two or four numbers.");
    }

    if (sides.size() == 2) {
        return {.left = sides[1], .top = sides[0], .right = sides[1], .bottom = sides[0]};
    }

    return {.left = sides[3], .top = sides[0], .right = sides[1], .bottom = sides[2]};
}

math::Rect Theme::readRect(const core::Json& value, const std::string& context) {
    if (!value.is_array() || value.size() != 4) {
        throw std::invalid_argument(context + " must be four numbers: x, y, width and height.");
    }

    return {readNumber(value[0], context), readNumber(value[1], context), readNumber(value[2], context), readNumber(value[3], context)};
}

Theme::Image Theme::readImage(const core::Json& value, const std::string& context, const TextureLoader& loadTexture) {
    core::JsonValidator::requireKnownKeys(value, {"image", "source", "slice", "pieces", "scale", "padding", "tint", "colorize", "filter", "fill"}, context);

    if (!value.contains("image") || !value.at("image").is_string()) {
        throw std::invalid_argument("The image of " + context + " must be a path.");
    }

    graphics::Texture::Options options;
    if (value.contains("filter")) {
        const std::optional<graphics::Texture::Filter> filter = value.at("filter").is_string() ? graphics::Texture::filterFromName(value.at("filter").get<std::string>()) : std::nullopt;
        if (!filter) {
            throw std::invalid_argument("The filter of " + context + " must be \"nearest\" or \"linear\".");
        }

        options.filter = *filter;
    }

    // An SVG document rasters while it draws, at the pixels its borders cover, so it loads no texture here.
    const std::string& path = value.at("image").get_ref<const std::string&>();
    const bool vector = ImageLibrary::isVector(path);
    const graphics::Texture texture = vector ? graphics::Texture{} : loadTexture(path, options);

    Image image;
    if (vector) {
        image.vector = path;
        image.whole = !value.contains("pieces") && !value.contains("source");
        image.borders = value.contains("slice") ? readInsets(value.at("slice"), "The slice of " + context) : math::Insets{};
    }

    if (value.contains("pieces")) {
        const core::Json& pieces = value.at("pieces");
        if (!pieces.is_array() || pieces.size() != 9) {
            throw std::invalid_argument("The pieces of " + context + " must hold nine rectangles.");
        }

        std::array<math::Rect, 9> rects{};
        for (std::size_t index = 0; index < rects.size(); ++index) {
            rects[index] = readRect(pieces[index], "Each piece of " + context);
        }

        image.slice = graphics2d::NineSlice::fromPieces(texture, rects);
    } else if (!image.whole) {
        const math::Rect source = value.contains("source") ? readRect(value.at("source"), "The source of " + context) : math::Rect{0.0F, 0.0F, texture.getSize().x, texture.getSize().y};
        const math::Insets borders = value.contains("slice") ? readInsets(value.at("slice"), "The slice of " + context) : math::Insets{};
        image.slice = graphics2d::NineSlice::fromBorders(texture, source, borders);
    }

    if (value.contains("fill")) {
        const core::Json& fill = value.at("fill");
        const std::optional<graphics2d::NineSlice::Fill> named = fill.is_string() ? graphics2d::NineSlice::fillFromName(fill.get<std::string>()) : std::nullopt;
        if (!named) {
            throw std::invalid_argument("The fill of " + context + " must be \"stretch\" or \"tile\".");
        }

        image.slice.fill = *named;
    }

    if (value.contains("scale")) {
        image.scale = readNumber(value.at("scale"), "The scale of " + context);
        if (image.scale <= 0.0F) {
            throw std::invalid_argument("The scale of " + context + " must be positive.");
        }
    }

    if (value.contains("padding")) {
        image.padding = readInsets(value.at("padding"), "The padding of " + context);
    }

    if (value.contains("tint")) {
        image.tint = readColor(value.at("tint"), "The tint of " + context);
    }

    if (value.contains("colorize")) {
        if (!value.at("colorize").is_boolean()) {
            throw std::invalid_argument("The \"colorize\" of " + context + " must be \"true\" or \"false\".");
        }

        image.colorize = value.at("colorize").get<bool>();
    }

    if (image.slice.fill == graphics2d::NineSlice::Fill::Tile) {
        checkTiles(image, context);
    }

    return image;
}

// A cue names its sound file and may set the bus, the volume and the interval, whose defaults are those of `Cue`.
Theme::Cue Theme::readCue(const core::Json& value, const std::string& context) {
    core::JsonValidator::requireKnownKeys(value, {"sound", "bus", "volume", "interval"}, context);

    if (!value.contains("sound") || !value.at("sound").is_string() || value.at("sound").get_ref<const std::string&>().empty()) {
        throw std::invalid_argument("T" + context.substr(1) + " must name a sound file in \"sound\".");
    }

    Cue cue{.sound = value.at("sound").get<std::string>()};
    if (value.contains("bus")) {
        if (!value.at("bus").is_string() || value.at("bus").get_ref<const std::string&>().empty()) {
            throw std::invalid_argument("The bus of " + context + " must be the name of an audio bus.");
        }

        cue.bus = value.at("bus").get<std::string>();
    }

    if (value.contains("volume")) {
        cue.volume = readNumber(value.at("volume"), "The volume of " + context);
    }

    if (value.contains("interval")) {
        cue.interval = readNumber(value.at("interval"), "The interval of " + context);
    }

    return cue;
}

// Every copy of a tiled piece covers at least one design unit, so tiling always ends and never draws an unbounded number of copies. A piece without area draws nothing and needs no check.
void Theme::checkTiles(const Image& image, const std::string& context) {
    for (const std::size_t index : kTiledPieces) {
        const math::Rect& piece = image.slice.pieces[index];
        const bool drawn = piece.width > 0.0F && piece.height > 0.0F;
        if (drawn && (piece.width * image.scale < kMinTileSize || piece.height * image.scale < kMinTileSize)) {
            throw std::invalid_argument("The tiled edges and center of " + context + " must each be at least 1 unit wide and tall at its scale.");
        }
    }
}

const core::Json& Theme::readSection(const core::Json& document, const char* key) {
    static const core::Json& empty = *new const core::Json(core::Json::object());
    const core::Json& value = document.contains(key) ? document.at(key) : empty;
    if (!value.is_object()) {
        throw std::invalid_argument(std::string("The section \"") + key + "\" of the theme must be an object.");
    }

    return value;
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

std::optional<Theme::Font> Theme::fontFromName(std::string_view value) noexcept {
    return fromName<Font>(kFontNames, value, &std::pair<std::string_view, Font>::first);
}

std::optional<Theme::Surface> Theme::surfaceFromName(std::string_view value) noexcept {
    return fromName<Surface>(kSurfaceNames, value, std::identity());
}

std::optional<Theme::Sound> Theme::soundFromName(std::string_view value) noexcept {
    return fromName<Sound>(kSoundNames, value, std::identity());
}

std::optional<Theme::Length> Theme::lengthFromName(std::string_view value) noexcept {
    return fromName<Length>(kLengthNames, value, std::identity());
}

std::optional<Theme::Duration> Theme::durationFromName(std::string_view value) noexcept {
    return fromName<Duration>(kDurationNames, value, std::identity());
}

std::optional<Theme::Easing> Theme::easingFromName(std::string_view value) noexcept {
    return fromName<Easing>(kEasingNames, value, std::identity());
}

std::optional<Theme::Spring> Theme::springFromName(std::string_view value) noexcept {
    return fromName<Spring>(kSpringNames, value, std::identity());
}

std::optional<Theme::TypeRole> Theme::typeRoleFromName(std::string_view value) noexcept {
    return fromName<TypeRole>(kTypeRoleNames, value, std::identity());
}

std::optional<Theme::Density> Theme::densityFromName(std::string_view value) noexcept {
    return fromName<Density>(kDensityNames, value, std::identity());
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

Theme Theme::fromJson(const core::Json& document, const Theme& base, const TextureLoader& loadTexture) {
    if (!document.is_object()) {
        throw std::invalid_argument("A theme must be a JSON object.");
    }

    core::JsonValidator::requireKnownKeys(document, {"name", "palette", "colors", "metrics", "fonts", "fontFiles", "surfaces", "sounds", "tokens", "components", "classes", "forcedColors", "imageFilter", "highContrast"}, "the theme");

    if (!document.contains("name") || !document.at("name").is_string() || document.at("name").get<std::string>().empty()) {
        throw std::invalid_argument("A theme needs a name.");
    }

    Theme theme = base;
    theme.name = document.at("name").get<std::string>();
    if (document.contains("imageFilter")) {
        const core::Json& value = document.at("imageFilter");
        const std::optional<graphics::Texture::Filter> filter = value.is_string() ? graphics::Texture::filterFromName(value.get<std::string>()) : std::nullopt;
        if (!filter) {
            throw std::invalid_argument("The image filter of the theme must be \"nearest\" or \"linear\".");
        }

        theme.setImageFilter(*filter);
    }

    if (document.contains("highContrast")) {
        const core::Json& value = document.at("highContrast");
        if (value.is_boolean() && !value.get<bool>()) {
            theme.setHighContrast({});
        } else if (value.is_string() && !value.get<std::string>().empty()) {
            theme.setHighContrast(value.get<std::string>());
        } else {
            throw std::invalid_argument("The high contrast theme of a theme must be the name of a theme or \"false\".");
        }
    }

    readPalette(theme, readSection(document, "palette"), {});
    readColors(theme, readSection(document, "colors"));
    readMetrics(theme, readSection(document, "metrics"));
    readFontFiles(theme, readSection(document, "fontFiles"));
    readFonts(theme, readSection(document, "fonts"));
    readSurfaces(theme, readSection(document, "surfaces"), loadTexture);
    readSounds(theme, readSection(document, "sounds"));
    readComponents(theme, readSection(document, "components"));
    readClasses(theme, readSection(document, "classes"));
    readTokens(theme, readSection(document, "tokens"));
    readForcedColors(theme, readSection(document, "forcedColors"));
    return theme;
}

void Theme::readColors(Theme& theme, const core::Json& section) {
    for (const auto& [key, value] : section.items()) {
        const std::optional<Color> role = colorFromName(key);
        if (!role) {
            throw std::invalid_argument("The theme has no color role named \"" + key + "\".");
        }

        theme.setColor(*role, readThemeColor(theme, value, "The theme color \"" + key + "\""));
    }
}

void Theme::readMetrics(Theme& theme, const core::Json& section) {
    for (const auto& [key, value] : section.items()) {
        const std::optional<Metric> role = metricFromName(key);
        if (!role) {
            throw std::invalid_argument("The theme has no metric named \"" + key + "\".");
        }

        theme.setMetric(*role, readNumber(value, "The theme metric \"" + key + "\""));
    }
}

void Theme::readFontFiles(Theme& theme, const core::Json& section) {
    for (const auto& [key, value] : section.items()) {
        if (!value.is_string()) {
            throw std::invalid_argument("The theme font file \"" + key + "\" must be a path.");
        }

        theme.fontFiles[key] = value.get<std::string>();
    }
}

void Theme::readFonts(Theme& theme, const core::Json& section) {
    for (const auto& [key, value] : section.items()) {
        const std::optional<Font> role = fontFromName(key);
        if (!role || !value.is_object()) {
            throw std::invalid_argument("The theme font \"" + key + "\" must be a known role with an object value.");
        }

        core::JsonValidator::requireKnownKeys(value, {"font", "size", "bold", "italic", "ligatures"}, "the theme font \"" + key + "\"");
        FontStyle style = theme.getFont(*role);
        if (value.contains("font")) {
            if (!value.at("font").is_string()) {
                throw std::invalid_argument("The theme font \"" + key + "\" must name its font with a string.");
            }

            style.font = value.at("font").get<std::string>();
        }

        if (value.contains("size")) {
            style.size = readNumber(value.at("size"), "The size of the theme font \"" + key + "\"");
        }

        for (const auto& [flag, field] : {std::pair{"bold", &style.bold}, std::pair{"italic", &style.italic}, std::pair{"ligatures", &style.ligatures}}) {
            if (!value.contains(flag)) {
                continue;
            }

            if (!value.at(flag).is_boolean()) {
                throw std::invalid_argument("The theme font \"" + key + "\" must set \"" + flag + "\" to \"true\" or \"false\".");
            }

            *field = value.at(flag).get<bool>();
        }

        theme.setFont(*role, std::move(style));
    }
}

void Theme::readSurfaces(Theme& theme, const core::Json& section, const TextureLoader& loadTexture) {
    for (const auto& [key, value] : section.items()) {
        const std::optional<Surface> role = surfaceFromName(key);
        if (!role) {
            throw std::invalid_argument("The theme has no surface named \"" + key + "\".");
        }

        if (value.is_null()) {
            theme.setSurface(*role, std::nullopt);
            continue;
        }

        if (!loadTexture) {
            throw std::invalid_argument("The theme surface \"" + key + "\" needs a texture loader.");
        }

        theme.setSurface(*role, readImage(value, "the theme surface \"" + key + "\"", loadTexture));
    }
}

void Theme::readSounds(Theme& theme, const core::Json& section) {
    for (const auto& [key, value] : section.items()) {
        const std::optional<Sound> role = soundFromName(key);
        if (!role) {
            throw std::invalid_argument("The theme has no sound named \"" + key + "\".");
        }

        if (value.is_null() || (value.is_boolean() && !value.get<bool>())) {
            theme.setSound(*role, std::nullopt);
            continue;
        }

        if (!value.is_object()) {
            throw std::invalid_argument("The theme sound \"" + key + "\" must be an object, \"null\" or \"false\".");
        }

        theme.setSound(*role, readCue(value, "the theme sound \"" + key + "\""));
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

// A kind maps to its style, whose `variants` maps the names of its variants to their styles, and the errors name the place in the theme, such as `components.button.variants.primary`.
void Theme::readComponents(Theme& theme, const core::Json& section) {
    for (const auto& [kind, value] : section.items()) {
        const std::string path = "theme.components." + kind;
        if (!value.is_object()) {
            throw std::invalid_argument(PropertyReader::describeProperty(path) + " must be a table of style values, parts, blocks of states and conditions and \"variants\".");
        }

        core::Json own = value;
        own.erase("variants");
        theme.setComponentStyle(kind, {}, std::make_shared<const ComponentStyle>(ComponentStyle::fromJson(own, path)));
        if (!value.contains("variants")) {
            continue;
        }

        const core::Json& variants = value.at("variants");
        if (!variants.is_object()) {
            throw std::invalid_argument(PropertyReader::describeProperty(path + ".variants") + " must map the names of variants to their styles.");
        }

        for (const auto& [variant, style] : variants.items()) {
            theme.setComponentStyle(kind, variant, std::make_shared<const ComponentStyle>(ComponentStyle::fromJson(style, path + ".variants." + variant)));
        }
    }
}

void Theme::readClasses(Theme& theme, const core::Json& section) {
    for (const auto& [className, value] : section.items()) {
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

math::Color Theme::readThemeColor(const Theme& theme, const core::Json& value, const std::string& context) {
    if (value.is_string() && value.get_ref<const std::string&>().starts_with(kPalettePrefix)) {
        const std::string_view name = std::string_view(value.get_ref<const std::string&>()).substr(kPalettePrefix.size());
        const math::Color* color = theme.findPaletteColor(name);
        if (color == nullptr) {
            throw std::invalid_argument(context + " names the palette color \"" + std::string(name) + "\", which the palette of the theme does not hold.");
        }

        return *color;
    }

    return readColor(value, context);
}

// The palette nests groups of colors at any depth, whose names join their keys with dots.
void Theme::readPalette(Theme& theme, const core::Json& section, const std::string& prefix) {
    for (const auto& [key, value] : section.items()) {
        if (key.empty() || key.find_first_of(". ") != std::string::npos) {
            throw std::invalid_argument("The palette of the theme has the name \"" + prefix + key + "\", whose parts must hold no dot or space.");
        }

        const std::string name = prefix + key;
        if (value.is_object()) {
            readPalette(theme, value, name + ".");
            continue;
        }

        theme.setPaletteColor(name, readColor(value, "The palette color \"" + name + "\""));
    }
}

void Theme::readTokens(Theme& theme, const core::Json& section) {
    core::JsonValidator::requireKnownKeys(section, {"space", "radius", "elevation", "motion", "type", "density"}, "the tokens of the theme");
    readLengths(theme, readSection(section, "space"), "space");
    readLengths(theme, readSection(section, "radius"), "radius");
    readElevations(theme, readSection(section, "elevation"));
    readMotion(theme, readSection(section, "motion"));
    readTypeScale(theme, readSection(section, "type"));
    if (!section.contains("density")) {
        return;
    }

    const core::Json& value = section.at("density");
    const std::optional<Density> named = value.is_string() ? densityFromName(value.get<std::string>()) : std::nullopt;
    if (!named) {
        throw std::invalid_argument("The density of the theme must be \"compact\", \"standard\" or \"comfortable\".");
    }

    theme.setDensity(*named);
}

void Theme::readLengths(Theme& theme, const core::Json& section, std::string_view group) {
    for (const auto& [key, value] : section.items()) {
        const std::string name = std::string(group) + "." + key;
        const std::optional<Length> token = lengthFromName(name);
        if (!token) {
            throw std::invalid_argument("The theme has no token named \"" + name + "\".");
        }

        theme.setLength(*token, readNumber(value, "The token \"" + name + "\""));
    }
}

// A level names the shadows and the tint it changes over the level of the base theme, or over no shadow when the base leaves the level to the metrics.
void Theme::readElevations(Theme& theme, const core::Json& section) {
    for (const auto& [key, value] : section.items()) {
        const bool known = key.size() == 1 && key[0] >= '0' && key[0] < static_cast<char>('0' + kElevationCount);
        if (!known || !value.is_object()) {
            throw std::invalid_argument("The elevation \"" + key + "\" of the theme must be a level from \"0\" to \"5\" with an object value.");
        }

        const std::string context = "the elevation \"" + key + "\" of the theme";
        core::JsonValidator::requireKnownKeys(value, {"key", "ambient", "tint"}, context);
        const auto level = static_cast<std::size_t>(key[0] - '0');
        Elevation elevation = theme.getElevation(level).value_or(Elevation{});
        if (value.contains("key")) {
            elevation.key = readCast(value.at("key"), "The key shadow of " + context, elevation.key);
        }

        if (value.contains("ambient")) {
            elevation.ambient = readCast(value.at("ambient"), "The ambient shadow of " + context, elevation.ambient);
        }

        if (value.contains("tint")) {
            elevation.tint = readNumber(value.at("tint"), "The tint of " + context);
        }

        theme.setElevation(level, elevation);
    }
}

Theme::Cast Theme::readCast(const core::Json& value, const std::string& context, Cast cast) {
    if (!value.is_object()) {
        throw std::invalid_argument(context + " must be an object with \"x\", \"y\", \"blur\", \"spread\", \"opacity\" and \"color\".");
    }

    core::JsonValidator::requireKnownKeys(value, {"x", "y", "blur", "spread", "opacity", "color"}, context);
    for (const auto& [key, field] : {std::pair{"x", &cast.x}, std::pair{"y", &cast.y}, std::pair{"spread", &cast.spread}}) {
        if (!value.contains(key)) {
            continue;
        }

        if (!value.at(key).is_number() || !std::isfinite(value.at(key).get<double>())) {
            throw std::invalid_argument("The \"" + std::string(key) + "\" of " + context + " must be a number.");
        }

        *field = core::JsonNumber::toFloat(value.at(key));
    }

    if (value.contains("blur")) {
        cast.blur = readNumber(value.at("blur"), "The blur of " + context);
    }

    if (value.contains("opacity")) {
        cast.opacity = std::min(readNumber(value.at("opacity"), "The opacity of " + context), 1.0F);
    }

    if (value.contains("color")) {
        const std::optional<Color> role = value.at("color").is_string() ? colorFromName(value.at("color").get<std::string>()) : std::nullopt;
        if (!role) {
            throw std::invalid_argument("The color of " + context + " must be a color role of the theme, such as \"shadow\".");
        }

        cast.color = *role;
    }

    return cast;
}

void Theme::readMotion(Theme& theme, const core::Json& section) {
    core::JsonValidator::requireKnownKeys(section, {"durations", "easings", "springs"}, "the motion of the theme");
    for (const auto& [key, value] : readSection(section, "durations").items()) {
        const std::optional<Duration> token = durationFromName(key);
        if (!token) {
            throw std::invalid_argument("The theme has no duration named \"" + key + "\".");
        }

        theme.setDuration(*token, readNumber(value, "The duration \"" + key + "\""));
    }

    for (const auto& [key, value] : readSection(section, "easings").items()) {
        const std::optional<Easing> token = easingFromName(key);
        if (!token) {
            throw std::invalid_argument("The theme has no easing named \"" + key + "\".");
        }

        if (!value.is_array() || value.size() != 4) {
            throw std::invalid_argument("The easing \"" + key + "\" must be four numbers, the points of a cubic Bézier curve x1, y1, x2 and y2.");
        }

        std::array<float, 4> points{};
        for (std::size_t index = 0; index < points.size(); ++index) {
            if (!value[index].is_number() || !std::isfinite(value[index].get<double>())) {
                throw std::invalid_argument("The easing \"" + key + "\" must be four numbers, the points of a cubic Bézier curve x1, y1, x2 and y2.");
            }

            points[index] = core::JsonNumber::toFloat(value[index]);
        }

        if (points[0] < 0.0F || points[0] > 1.0F || points[2] < 0.0F || points[2] > 1.0F) {
            throw std::invalid_argument("The easing \"" + key + "\" must keep its x1 and x2 from 0 to 1, since time moves only forward.");
        }

        theme.setEasing(*token, {.x1 = points[0], .y1 = points[1], .x2 = points[2], .y2 = points[3]});
    }

    for (const auto& [key, value] : readSection(section, "springs").items()) {
        const std::optional<Spring> token = springFromName(key);
        if (!token || !value.is_object()) {
            throw std::invalid_argument("The spring \"" + key + "\" must be \"snappy\" or \"bouncy\" with an object value.");
        }

        const std::string context = "the spring \"" + key + "\"";
        core::JsonValidator::requireKnownKeys(value, {"stiffness", "damping", "mass"}, context);
        SpringValues spring = theme.getSpring(*token);
        for (const auto& [field, member] : {std::pair{"stiffness", &spring.stiffness}, std::pair{"damping", &spring.damping}, std::pair{"mass", &spring.mass}}) {
            if (value.contains(field)) {
                *member = readNumber(value.at(field), "The " + std::string(field) + " of " + context);
            }
        }

        theme.setSpring(*token, spring);
    }
}

void Theme::readTypeScale(Theme& theme, const core::Json& section) {
    for (const auto& [key, value] : section.items()) {
        const std::optional<TypeRole> role = typeRoleFromName(key);
        if (!role || !value.is_object()) {
            throw std::invalid_argument("The type step \"" + key + "\" must be a step of the type scale, such as \"bodyLarge\", with an object value.");
        }

        const std::string context = "the type step \"" + key + "\"";
        core::JsonValidator::requireKnownKeys(value, {"font", "size", "weight", "italic"}, context);
        TypeStyle style = theme.getType(*role);
        if (value.contains("font")) {
            if (!value.at("font").is_string() || value.at("font").get_ref<const std::string&>().empty()) {
                throw std::invalid_argument("The font of " + context + " must name a font.");
            }

            style.font = value.at("font").get<std::string>();
        }

        if (value.contains("size")) {
            style.size = readNumber(value.at("size"), "The size of " + context);
        }

        if (value.contains("weight")) {
            const core::Json& weight = value.at("weight");
            if (!weight.is_number_integer() || weight.get<int>() < 100 || weight.get<int>() > 900) {
                throw std::invalid_argument("The weight of " + context + " must be a whole number from 100 to 900.");
            }

            style.weight = weight.get<int>();
        }

        if (value.contains("italic")) {
            if (!value.at("italic").is_boolean()) {
                throw std::invalid_argument("The \"italic\" of " + context + " must be \"true\" or \"false\".");
            }

            style.italic = value.at("italic").get<bool>();
        }

        theme.setType(*role, std::move(style));
    }
}

// A role maps to a system color by its name, or to an object with the name in `color` and the share of alpha the role keeps in `alpha`.
void Theme::readForcedColors(Theme& theme, const core::Json& section) {
    for (const auto& [key, value] : section.items()) {
        const std::optional<Color> role = colorFromName(key);
        if (!role) {
            throw std::invalid_argument("The forced colors of the theme name the color role \"" + key + "\", which the theme does not have.");
        }

        const std::string context = "the forced color \"" + key + "\"";
        const bool table = value.is_object();
        if (table) {
            core::JsonValidator::requireKnownKeys(value, {"color", "alpha"}, context);
        }

        const core::Json* name = table ? (value.contains("color") ? &value.at("color") : nullptr) : &value;
        const std::optional<platform::SystemColors::Role> color = name != nullptr && name->is_string() ? platform::SystemColors::roleFromName(name->get<std::string>()) : std::nullopt;
        if (!color) {
            throw std::invalid_argument("T" + context.substr(1) + " must name a system color, such as \"canvas\", \"canvasText\" or \"highlight\".");
        }

        const float alpha = table && value.contains("alpha") ? readNumber(value.at("alpha"), "The alpha of " + context) : 1.0F;
        theme.setForcedColor(*role, {.color = *color, .alpha = alpha});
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
    const bool valid = value.stiffness > 0.0F && std::isfinite(value.stiffness) && value.damping >= 0.0F && std::isfinite(value.damping) && value.mass > 0.0F && std::isfinite(value.mass);
    if (!valid) {
        throw std::invalid_argument("A spring of a theme needs a positive stiffness and mass and a damping that is not negative.");
    }

    springs[static_cast<std::size_t>(token)] = value;
}

void Theme::setType(TypeRole role, TypeStyle value) {
    if (value.font.empty() || !(value.size > 0.0F) || !std::isfinite(value.size) || value.weight < 100 || value.weight > 900) {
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

// Colors blend in the Oklab space of CSS Color 4 with premultiplied alpha, so a change from blue to yellow never passes through gray.
math::Color Theme::lerpColor(math::Color from, math::Color to, float share) noexcept {
    const float alpha = from.a + (to.a - from.a) * share;
    if (alpha <= 0.0F) {
        return math::Color::transparent();
    }

    const std::array<float, 3> first = toOklab(from);
    const std::array<float, 3> second = toOklab(to);
    std::array<float, 3> mixed{};
    for (std::size_t index = 0; index < mixed.size(); ++index) {
        mixed[index] = (first[index] * from.a + (second[index] * to.a - first[index] * from.a) * share) / alpha;
    }

    return fromOklab(mixed, alpha);
}

std::array<float, 3> Theme::toOklab(math::Color color) noexcept {
    const float red = toLinear(color.r);
    const float green = toLinear(color.g);
    const float blue = toLinear(color.b);
    const float longCone = std::cbrt(0.4122214708F * red + 0.5363325363F * green + 0.0514459929F * blue);
    const float mediumCone = std::cbrt(0.2119034982F * red + 0.6806995451F * green + 0.1073969566F * blue);
    const float shortCone = std::cbrt(0.0883024619F * red + 0.2817188376F * green + 0.6299787005F * blue);
    const float lightness = 0.2104542553F * longCone + 0.7936177850F * mediumCone - 0.0040720468F * shortCone;
    const float greenRed = 1.9779984951F * longCone - 2.4285922050F * mediumCone + 0.4505937099F * shortCone;
    const float blueYellow = 0.0259040371F * longCone + 0.7827717662F * mediumCone - 0.8086757660F * shortCone;
    return {lightness, greenRed, blueYellow};
}

math::Color Theme::fromOklab(const std::array<float, 3>& lab, float alpha) noexcept {
    const float longCone = std::pow(lab[0] + 0.3963377774F * lab[1] + 0.2158037573F * lab[2], 3.0F);
    const float mediumCone = std::pow(lab[0] - 0.1055613458F * lab[1] - 0.0638541728F * lab[2], 3.0F);
    const float shortCone = std::pow(lab[0] - 0.0894841775F * lab[1] - 1.2914855480F * lab[2], 3.0F);
    const float red = 4.0767416621F * longCone - 3.3077115913F * mediumCone + 0.2309699292F * shortCone;
    const float green = -1.2684380046F * longCone + 2.6097574011F * mediumCone - 0.3413193965F * shortCone;
    const float blue = -0.0041960863F * longCone - 0.7034186147F * mediumCone + 1.7076147010F * shortCone;
    return {std::clamp(toSrgb(red), 0.0F, 1.0F), std::clamp(toSrgb(green), 0.0F, 1.0F), std::clamp(toSrgb(blue), 0.0F, 1.0F), alpha};
}

float Theme::toLinear(float channel) noexcept {
    return channel <= 0.04045F ? channel / 12.92F : std::pow((channel + 0.055F) / 1.055F, 2.4F);
}

float Theme::toSrgb(float channel) noexcept {
    const float bounded = std::max(channel, 0.0F);
    return bounded <= 0.0031308F ? bounded * 12.92F : 1.055F * std::pow(bounded, 1.0F / 2.4F) - 0.055F;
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
        theme.colors[index] = lerpColor(from.colors[index], to.colors[index], share);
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
            color = lerpColor(*first, *second, share);
        }
    }

    theme.densityScale = lerpNumber(from.densityScale, to.densityScale, share);
    return theme;
}

} // namespace haylen::ui
