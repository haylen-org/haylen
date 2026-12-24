#include "haylen/ui/Style.hpp"

#include <limits>
#include <utility>

#include "haylen/core/JsonReader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/ui/PropertyReader.hpp"

namespace haylen::ui {

// A string that does not start with `#` names a theme color role, and anything else is a color of its own.
Style::RoleColor Style::readRoleColor(const core::JsonReader& value) {
    const core::Json& color = value.getValue();
    if (!color.is_string() || color.get_ref<const std::string&>().starts_with('#')) {
        return value.readColor();
    }

    const std::optional<Theme::Color> role = Theme::colorFromName(color.get_ref<const std::string&>());
    if (!role) {
        value.fail("a color such as \"#FF2E7D32\" or a theme color such as \"accent\" or \"textMuted\"");
    }

    return *role;
}

// Every error names the property that holds the style, and its values follow the rules of theme files.
Style Style::fromJson(const core::Json& value, std::string_view path) {
    const std::string property = PropertyReader::nameProperty(path);
    const core::JsonReader reader = core::JsonReader::fromSubject(value, property);
    reader.requireObject({"colors", "metrics", "fonts", "surfaces", "sounds"});

    Style style;
    style.definition = value;
    readColors(style, reader.section("colors"));
    readMetrics(style, reader.section("metrics"));
    readFonts(style, reader.section("fonts"));
    readSurfaces(style, reader.section("surfaces"), property);
    readSounds(style, reader.section("sounds"));
    return style;
}

Style Style::forText(const std::optional<math::Color>& color, const Font& font) {
    Style style;
    if (color) {
        style.colors[static_cast<std::size_t>(Theme::Color::Text)] = *color;
    }

    style.fonts.fill(font);
    return style;
}

void Style::readColors(Style& style, const core::JsonReader& section) {
    for (const auto& [key, color] : section.getValue().items()) {
        const std::optional<Theme::Color> role = Theme::colorFromName(key);
        if (!role) {
            section.failUnknownKey(key);
        }

        style.colors[static_cast<std::size_t>(*role)] = readRoleColor(section.at(key));
    }
}

void Style::readMetrics(Style& style, const core::JsonReader& section) {
    for (const auto& [key, metric] : section.getValue().items()) {
        const std::optional<Theme::Metric> role = Theme::metricFromName(key);
        if (!role) {
            section.failUnknownKey(key);
        }

        style.metrics[static_cast<std::size_t>(*role)] = section.at(key).readFloat(0.0F, std::numeric_limits<float>::max());
    }
}

// A surface is read whole once its image arrives, since images load when they first draw, so only its keys and the path of its image are checked here.
void Style::readSurfaces(Style& style, const core::JsonReader& section, const std::string& property) {
    for (const auto& [key, surface] : section.getValue().items()) {
        const std::optional<Theme::Surface> role = core::EnumNames<Theme::Surface>::fromName(key);
        if (!role) {
            section.failUnknownKey(key);
        }

        const bool flat = surface.is_null() || (surface.is_boolean() && !surface.get<bool>());
        Surface entry{.definition = flat ? core::Json() : surface, .subject = "surface \"" + key + "\" of the " + property, .image = std::nullopt};
        if (!flat) {
            const core::JsonReader image = core::JsonReader::fromSubject(surface, entry.subject);
            image.requireObject(Theme::kImageKeys);
            static_cast<void>(image.at("image").readText());
        }

        style.surfaces[static_cast<std::size_t>(*role)] = std::move(entry);
    }
}

// A sound set to `false` plays nothing, whatever the theme gives the interaction.
void Style::readSounds(Style& style, const core::JsonReader& section) {
    for (const auto& [key, value] : section.getValue().items()) {
        const std::optional<Theme::Sound> role = core::EnumNames<Theme::Sound>::fromName(key);
        if (!role) {
            section.failUnknownKey(key);
        }

        const auto index = static_cast<std::size_t>(*role);
        style.soundsSet.set(index);

        if (value.is_null() || (value.is_boolean() && !value.get<bool>())) {
            continue;
        }

        style.sounds[index] = Theme::readCue(section.at(key));
    }
}

void Style::readFonts(Style& style, const core::JsonReader& section) {
    for (const auto& [key, value] : section.getValue().items()) {
        const std::optional<Theme::Font> role = core::EnumNames<Theme::Font>::fromName(key);
        if (!role) {
            section.failUnknownKey(key);
        }

        const core::JsonReader font = section.at(key);
        font.requireObject({"font", "size", "bold", "italic", "ligatures"});
        Font& entry = style.fonts[static_cast<std::size_t>(*role)];
        if (const std::optional<core::JsonReader> name = font.find("font")) {
            entry.font = name->readText();
            if (entry.font->empty()) {
                name->fail("the name of a font");
            }
        }

        if (const std::optional<core::JsonReader> size = font.find("size")) {
            entry.size = size->readFloat();
            if (!(*entry.size > 0.0F)) {
                size->fail("a number above 0");
            }
        }

        for (const auto& [flag, field] : {std::pair{"bold", &entry.bold}, std::pair{"italic", &entry.italic}, std::pair{"ligatures", &entry.ligatures}}) {
            if (const std::optional<core::JsonReader> set = font.find(flag)) {
                *field = set->readBool();
            }
        }
    }
}

const Theme::Cue* Style::findSound(Theme::Sound role) const noexcept {
    const std::optional<Theme::Cue>& cue = sounds[static_cast<std::size_t>(role)];
    return cue ? &*cue : nullptr;
}

void Style::loadSounds(const std::function<void(std::string_view path)>& load) const {
    if (soundsLoaded) {
        return;
    }

    soundsLoaded = true;

    for (const std::optional<Theme::Cue>& cue : sounds) {
        if (cue) {
            load(cue->sound);
        }
    }
}

// A surface waits for its texture, so the image is made and kept once the loader hands over a texture that arrived. A vector image rasters while it draws and waits for nothing.
const Theme::Image* Style::findSurface(Theme::Surface role, const Theme::TextureLoader& loadTexture) const {
    const std::optional<Surface>& surface = surfaces[static_cast<std::size_t>(role)];
    if (!surface || surface->definition.is_null()) {
        return nullptr;
    }

    if (!surface->image) {
        graphics::Texture::Options options;
        if (const auto filter = surface->definition.find("filter"); filter != surface->definition.end() && filter->is_string()) {
            options.filter = core::EnumNames<graphics::Texture::Filter>::fromName(filter->get_ref<const std::string&>()).value_or(options.filter);
        }

        const std::string& path = surface->definition.at("image").get_ref<const std::string&>();
        const std::optional<graphics::Texture> texture = loadTexture(path, options);
        if (texture && !texture->isValid()) {
            return nullptr;
        }

        surface->image = Theme::readImage(core::JsonReader::fromSubject(surface->definition, surface->subject), loadTexture);
    }

    return &*surface->image;
}

} // namespace haylen::ui
