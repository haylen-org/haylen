#include "haylen/ui/Style.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/core/JsonValidator.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/ui/ImageLibrary.hpp"
#include "haylen/ui/PropertyReader.hpp"

namespace haylen::ui {

const core::Json& Style::readSection(const core::Json& value, const char* key, const std::string& subject) {
    static const core::Json& empty = *new const core::Json(core::Json::object());
    const core::Json& section = value.contains(key) ? value.at(key) : empty;
    if (!section.is_object()) {
        throw std::invalid_argument(subject + " must hold a table in \"" + key + "\".");
    }

    return section;
}

// A string that does not start with `#` names a theme color role, and anything else is a color of its own.
Style::RoleColor Style::readColor(const core::Json& value, const std::string& context) {
    if (!value.is_string() || value.get_ref<const std::string&>().starts_with('#')) {
        return Theme::readColor(value, context);
    }

    const std::optional<Theme::Color> role = Theme::colorFromName(value.get_ref<const std::string&>());
    if (!role) {
        throw std::invalid_argument(context + " must name a theme color such as \"accent\" or \"textMuted\".");
    }

    return *role;
}

// Every error starts with the property that holds the style, and its values follow the rules of theme files.
Style Style::fromJson(const core::Json& value, std::string_view path) {
    const std::string subject = PropertyReader::describeProperty(path);
    const std::string inside = "t" + subject.substr(1);

    if (!value.is_object()) {
        throw std::invalid_argument(subject + " must be a table with \"colors\", \"metrics\", \"fonts\", \"surfaces\" or \"sounds\".");
    }

    core::JsonValidator::requireKnownKeys(value, {"colors", "metrics", "fonts", "surfaces", "sounds"}, inside);

    Style style;
    style.definition = value;
    readColors(style, readSection(value, "colors", subject), subject, inside);
    readMetrics(style, readSection(value, "metrics", subject), subject, inside);
    readFonts(style, readSection(value, "fonts", subject), subject, inside);
    readSurfaces(style, readSection(value, "surfaces", subject), subject, inside);
    readSounds(style, readSection(value, "sounds", subject), subject, inside);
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

void Style::readColors(Style& style, const core::Json& section, const std::string& subject, const std::string& inside) {
    for (const auto& [key, color] : section.items()) {
        const std::optional<Theme::Color> role = Theme::colorFromName(key);
        if (!role) {
            throw std::invalid_argument(subject + " has no color role named \"" + key + "\".");
        }

        style.colors[static_cast<std::size_t>(*role)] = readColor(color, "The color \"" + key + "\" of " + inside);
    }
}

void Style::readMetrics(Style& style, const core::Json& section, const std::string& subject, const std::string& inside) {
    for (const auto& [key, metric] : section.items()) {
        const std::optional<Theme::Metric> role = Theme::metricFromName(key);
        if (!role) {
            throw std::invalid_argument(subject + " has no metric named \"" + key + "\".");
        }

        style.metrics[static_cast<std::size_t>(*role)] = Theme::readNumber(metric, "The metric \"" + key + "\" of " + inside);
    }
}

// A surface is read whole once its image arrives, since images load when they first draw, so only its keys and the path of its image are checked here.
void Style::readSurfaces(Style& style, const core::Json& section, const std::string& subject, const std::string& inside) {
    for (const auto& [key, surface] : section.items()) {
        const std::optional<Theme::Surface> role = core::EnumNames<Theme::Surface>::fromName(key);
        if (!role) {
            throw std::invalid_argument(subject + " has no surface named \"" + key + "\".");
        }

        const bool flat = surface.is_null() || (surface.is_boolean() && !surface.get<bool>());
        Surface entry{.definition = flat ? core::Json() : surface, .context = "the surface \"" + key + "\" of " + inside, .image = std::nullopt};
        if (!flat) {
            core::JsonValidator::requireKnownKeys(surface, {"image", "source", "slice", "pieces", "scale", "padding", "tint", "colorize", "filter", "fill"}, entry.context);

            if (!surface.contains("image") || !surface.at("image").is_string()) {
                throw std::invalid_argument("The image of " + entry.context + " must be a path.");
            }
        }

        style.surfaces[static_cast<std::size_t>(*role)] = std::move(entry);
    }
}

// A sound set to `false` plays nothing, whatever the theme gives the interaction.
void Style::readSounds(Style& style, const core::Json& section, const std::string& subject, const std::string& inside) {
    for (const auto& [key, value] : section.items()) {
        const std::optional<Theme::Sound> role = core::EnumNames<Theme::Sound>::fromName(key);
        if (!role) {
            throw std::invalid_argument(subject + " has no sound named \"" + key + "\".");
        }

        const auto index = static_cast<std::size_t>(*role);
        style.soundsSet.set(index);

        if (value.is_null() || (value.is_boolean() && !value.get<bool>())) {
            continue;
        }

        const std::string sound = "the sound \"" + key + "\" of " + inside;
        if (!value.is_object()) {
            throw std::invalid_argument("T" + sound.substr(1) + " must be a table or \"false\".");
        }

        style.sounds[index] = Theme::readCue(value, sound);
    }
}

void Style::readFonts(Style& style, const core::Json& section, const std::string& subject, const std::string& inside) {
    for (const auto& [key, value] : section.items()) {
        const std::optional<Theme::Font> role = core::EnumNames<Theme::Font>::fromName(key);
        if (!role) {
            throw std::invalid_argument(subject + " has no font role named \"" + key + "\".");
        }

        const std::string font = "the font \"" + key + "\" of " + inside;
        if (!value.is_object()) {
            throw std::invalid_argument("T" + font.substr(1) + " must be a table.");
        }

        core::JsonValidator::requireKnownKeys(value, {"font", "size", "bold", "italic", "ligatures"}, font);
        Font& entry = style.fonts[static_cast<std::size_t>(*role)];
        if (value.contains("font")) {
            if (!value.at("font").is_string() || value.at("font").get_ref<const std::string&>().empty()) {
                throw std::invalid_argument("T" + font.substr(1) + " must name its font with a string.");
            }

            entry.font = value.at("font").get<std::string>();
        }

        if (value.contains("size")) {
            entry.size = Theme::readNumber(value.at("size"), "The size of " + font);
            if (*entry.size <= 0.0F) {
                throw std::invalid_argument("The size of " + font + " must be positive.");
            }
        }

        for (const auto& [flag, field] : {std::pair{"bold", &entry.bold}, std::pair{"italic", &entry.italic}, std::pair{"ligatures", &entry.ligatures}}) {
            if (!value.contains(flag)) {
                continue;
            }

            if (!value.at(flag).is_boolean()) {
                throw std::invalid_argument("T" + font.substr(1) + " must set \"" + flag + "\" to \"true\" or \"false\".");
            }

            *field = value.at(flag).get<bool>();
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

// A surface waits for its texture, so the image is made and kept once the loader hands over a texture that arrived. An SVG surface rasters while it draws and waits for nothing.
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
        if (!ImageLibrary::isVector(path) && !loadTexture(path, options).isValid()) {
            return nullptr;
        }

        surface->image = Theme::readImage(surface->definition, surface->context, loadTexture);
    }

    return &*surface->image;
}

} // namespace haylen::ui
