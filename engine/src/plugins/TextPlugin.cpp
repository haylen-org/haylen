#include "haylen/plugins/TextPlugin.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontAssetOptions.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "text/FontFile.hpp"

namespace haylen::plugins {

void TextPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.text");
    definition.setName("Text");
    definition.provide(*this);
    definition.require(platform::SystemFontsClient::kName, systemFontsObject, core::PluginDefinition::Need::Optional);
    definition.hook<&TextPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&TextPlugin::beginFrame>(core::Stages::kPreUpdate);
    definition.hook<&TextPlugin::endFrame>(core::Stages::kEndFrame);
}

struct TextPlugin::DecodedFont {
    text::BitmapFont::Description description;
    std::vector<std::string> paths;
};

// Grid options travel as `{"characters": "ABC", "cellWidth": 8, "cellHeight": 8, "spacing": [1, 1], "margin": [0, 0], "advance": 0, "lineHeight": 0, "baseline": 0}` with the texture options of the image.
text::BitmapFont::Grid TextPlugin::readGrid(const core::Json& options) {
    if (!options.contains("characters") || !options.at("characters").is_string() || !options.contains("cellWidth") || !options.at("cellWidth").is_number() || !options.contains("cellHeight") || !options.at("cellHeight").is_number()) {
        throw std::invalid_argument("A grid font needs its characters as a string and a \"cellWidth\" and \"cellHeight\".");
    }

    // clang-format off
    const auto number = [&options](const char* key) {
        if (!options.contains(key)) {
            return 0.0F;
        }

        if (!options.at(key).is_number()) {
            throw std::invalid_argument(std::string("The grid font option \"") + key + "\" must be a number.");
        }

        return core::JsonNumber::toFloat(options.at(key));
    };
    const auto pair = [&options](const char* key) {
        if (!options.contains(key)) {
            return math::Vec2{};
        }

        const core::Json& value = options.at(key);
        if (!value.is_array() || value.size() != 2 || !value[0].is_number() || !value[1].is_number()) {
            throw std::invalid_argument(std::string("The grid font option \"") + key + "\" must be a pair of numbers.");
        }

        return math::Vec2{core::JsonNumber::toFloat(value[0]), core::JsonNumber::toFloat(value[1])};
    };
    // clang-format on

    return {
        .characters = options.at("characters").get<std::string>(),
        .cellWidth = number("cellWidth"),
        .cellHeight = number("cellHeight"),
        .spacing = pair("spacing"),
        .margin = pair("margin"),
        .advance = number("advance"),
        .lineHeight = number("lineHeight"),
        .baseline = number("baseline"),
    };
}

core::Json TextPlugin::normalizeGrid(const core::Json& options) {
    const text::BitmapFont::Grid grid = readGrid(options);
    core::Json normalized = graphics::TextureAssetOptions::write(graphics::TextureAssetOptions::read(graphics::TextureAssetOptions::pick(options)));
    normalized.update({{"characters", grid.characters}, {"cellWidth", core::JsonNumber::fromFloat(grid.cellWidth)}, {"cellHeight", core::JsonNumber::fromFloat(grid.cellHeight)}, {"spacing", {core::JsonNumber::fromFloat(grid.spacing.x), core::JsonNumber::fromFloat(grid.spacing.y)}}, {"margin", {core::JsonNumber::fromFloat(grid.margin.x), core::JsonNumber::fromFloat(grid.margin.y)}}, {"advance", core::JsonNumber::fromFloat(grid.advance)}, {"lineHeight", core::JsonNumber::fromFloat(grid.lineHeight)}, {"baseline", core::JsonNumber::fromFloat(grid.baseline)}});
    return normalized;
}

// The default family draws with the default font of the engine and draws mono text, such as the `[code]` of rich text, with the monospace font the engine embeds.
void TextPlugin::start(core::Engine& engine) {
    const std::span<const std::uint8_t> monospace = core::EmbeddedFiles::getMonospaceFont();
    std::shared_ptr<text::Font> mono = std::make_shared<text::TrueTypeFont>(engine.getGraphics(), std::vector<std::uint8_t>(monospace.begin(), monospace.end()));
    systemFonts = std::make_shared<text::SystemFonts>();
    systemFontsService = platform::SystemFontsClient(systemFontsObject);
    running.restart();
    registry = std::make_shared<text::RichTextRegistry>(std::make_shared<text::FontFamily>(text::FontFamily::Faces{.regular = engine.getDefaultFont(), .mono = std::move(mono), .systemFonts = systemFonts}));
    assets::Manager& manager = engine.getAssets();
    graphics::Device& device = engine.getGraphics();

    // clang-format off
    manager.addType<std::shared_ptr<text::Font>, std::vector<std::uint8_t>, text::Font>({
        .name = "font",
        .extensions = {".ttf", ".otf", ".ttc"},
        .options = {text::FontAssetOptions::kKeys.begin(), text::FontAssetOptions::kKeys.end()},
        .normalize = [](const core::Json& options) { return text::FontAssetOptions::write(text::FontAssetOptions::read(options)); },
        .decode = [](assets::Manager::Request& request) { return std::move(request.bytes); },
        .finalize = [&device](std::vector<std::uint8_t> data, const assets::Manager::Request& request) -> std::shared_ptr<text::Font> {
            return std::make_shared<text::TrueTypeFont>(device, std::move(data), text::FontAssetOptions::read(request.options));
        },
        .reload = [](const std::shared_ptr<text::Font>& font, assets::Manager::Request& request) {
            static_cast<text::TrueTypeFont&>(*font).replace(std::move(request.bytes));
        },
    }, getLifetime());

    // Page images of a BMFont sit next to the file and load as textures with the options of the font, so they share the texture cache.
    manager.addType<std::shared_ptr<text::Font>, DecodedFont, text::Font>({
        .name = "bitmapFont",
        .extensions = {".fnt"},
        .options = {graphics::TextureAssetOptions::kKeys.begin(), graphics::TextureAssetOptions::kKeys.end()},
        .normalize = [&manager](const core::Json& options) { return manager.normalizeOptions("texture", options); },
        .decode = [](assets::Manager::Request& request) {
            DecodedFont decoded{.description = text::BitmapFont::parse(request.bytes)};
            for (const std::string& page : decoded.description.pages) {
                decoded.paths.push_back(io::Path::join(io::Path::directory(request.path), page));
            }

            return decoded;
        },
        .finalize = [&manager](DecodedFont decoded, const assets::Manager::Request& request) -> std::shared_ptr<text::Font> {
            std::vector<graphics::Texture> pages;
            for (const std::string& path : decoded.paths) {
                pages.push_back(manager.load<graphics::Texture>("texture", path, request.options));
            }

            return std::make_shared<text::BitmapFont>(decoded.description, std::move(pages));
        },
        .dependencies = [](const DecodedFont& decoded, const assets::Manager::Request& request) {
            std::vector<assets::Manager::Dependency> needed;
            for (const std::string& path : decoded.paths) {
                needed.push_back({.type = "texture", .path = path, .options = request.options});
            }

            return needed;
        },
    }, getLifetime());

    // The image of a grid font loads as a texture with the texture options of the font, so it shares the texture cache. The font reads nothing of the file itself, so it takes the reader of a streamed asset and leaves the file to the texture.
    manager.addType<std::shared_ptr<text::Font>, text::BitmapFont::Grid, text::Font>({
        .name = "gridFont",
        .options = {"characters", "cellWidth", "cellHeight", "spacing", "margin", "advance", "lineHeight", "baseline", "filter", "wrap"},
        .normalize = &normalizeGrid,
        .decode = [](assets::Manager::Request& request) { return readGrid(request.options); },
        .finalize = [&manager](text::BitmapFont::Grid grid, const assets::Manager::Request& request) -> std::shared_ptr<text::Font> {
            const graphics::Texture page = manager.load<graphics::Texture>("texture", request.path, graphics::TextureAssetOptions::pick(request.options));
            return std::make_shared<text::BitmapFont>(text::BitmapFont::describeGrid(grid, page.getSize()), std::vector<graphics::Texture>{page});
        },
        .streams = [](const core::Json&) { return true; },
        .dependencies = [](const text::BitmapFont::Grid&, const assets::Manager::Request& request) {
            return std::vector<assets::Manager::Dependency>{{.type = "texture", .path = request.path, .options = graphics::TextureAssetOptions::pick(request.options)}};
        },
    }, getLifetime());

    // A family file names the font of each face by its path, and the fonts load as assets of the types of their extensions, so families that share a font share one.
    manager.addType<std::shared_ptr<text::FontFamily>, FamilyFile, text::FontFamily>({
        .name = "fontFamily",
        .extensions = {".fontfamily"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return readFamily(request); },
        .finalize = [this, &manager](FamilyFile file, const assets::Manager::Request&) {
            const auto load = [&manager](const std::string& path) -> std::shared_ptr<text::Font> {
                return path.empty() ? nullptr : manager.load<std::shared_ptr<text::Font>>(manager.getTypeForPath(path), path);
            };
            text::FontFamily::Faces faces{.regular = load(file.regular), .bold = load(file.bold), .italic = load(file.italic), .boldItalic = load(file.boldItalic), .mono = load(file.mono)};
            for (const std::string& fallback : file.fallbacks) {
                faces.fallbacks.push_back(load(fallback));
            }

            if (file.systemFonts) {
                faces.systemFonts = systemFonts;
            }

            return std::make_shared<text::FontFamily>(std::move(faces));
        },
        .dependencies = [&manager](const FamilyFile& file, const assets::Manager::Request& request) {
            std::vector<assets::Manager::Dependency> fonts;
            for (std::string& path : listFamilyFonts(file)) {
                const std::string extension = io::Path::lowercaseExtension(path);
                if (extension != ".ttf" && extension != ".otf" && extension != ".ttc" && extension != ".fnt") {
                    throw std::invalid_argument("The font family \"" + request.path + "\" names \"" + path + "\", which is no font. Name a .ttf, .otf, .ttc or .fnt file.");
                }

                std::string type = manager.getTypeForPath(path);
                fonts.push_back({.type = std::move(type), .path = std::move(path), .options = core::Json::object()});
            }

            return fonts;
        },
    }, getLifetime());
    // clang-format on
}

// The keys of a family file are the fields of `graphics.newFontFamily`, with the path of a font in place of each font.
TextPlugin::FamilyFile TextPlugin::readFamily(const assets::Manager::Request& request) {
    const std::string_view text(reinterpret_cast<const char*>(request.bytes.data()), request.bytes.size());
    const core::Json json = core::JsonValidator::parse(text, request.path);
    core::JsonValidator::requireKnownKeys(json, {"regular", "bold", "italic", "boldItalic", "mono", "fallbacks", "systemFonts"}, "the font family \"" + request.path + "\"");

    FamilyFile file;
    try {
        file.regular = json.at("regular").get<std::string>();
        file.bold = json.value("bold", std::string());
        file.italic = json.value("italic", std::string());
        file.boldItalic = json.value("boldItalic", std::string());
        file.mono = json.value("mono", std::string());
        file.fallbacks = json.value("fallbacks", std::vector<std::string>());
        file.systemFonts = json.value("systemFonts", true);
    } catch (const core::Json::exception& failure) {
        throw std::invalid_argument(core::JsonValidator::describe(failure, text, "The font family \"" + request.path + "\""));
    }

    if (std::ranges::find(file.fallbacks, std::string()) != file.fallbacks.end()) {
        throw std::invalid_argument("The font family \"" + request.path + "\" names a fallback without a path. Give every fallback the path of its font.");
    }

    return file;
}

std::vector<std::string> TextPlugin::listFamilyFonts(const FamilyFile& file) {
    std::vector<std::string> paths;
    for (const std::string* face : {&file.regular, &file.bold, &file.italic, &file.boldItalic, &file.mono}) {
        if (!face->empty()) {
            paths.push_back(*face);
        }
    }

    paths.insert(paths.end(), file.fallbacks.begin(), file.fallbacks.end());
    return paths;
}

// Effects registered from Lua hold Lua functions, which must go before the Lua state closes.
void TextPlugin::stop(core::Engine&) {
    drawnTexts.clear();
    registry->clear();
    images.clear();
    systemFonts.reset();
    running.end();
    lookingUp = false;
}

void TextPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    if (!lookingUp) {
        lookUpSystemFonts(engine);
    }
}

// The lookup runs on the I/O pool, one at a time, and skips the faces that arrived or were refused before.
void TextPlugin::lookUpSystemFonts(core::Engine& engine) {
    systemFonts->takeRequests(requested);

    if (requested.empty()) {
        return;
    }

    std::vector<std::string> known = systemFonts->getKnownNames();
    lookingUp = true;
    // clang-format off
    engine.getJobs().run(
        [fonts = systemFontsService, codePoints = requested, known = std::move(known)]() mutable {
            return findSystemFaces(fonts, codePoints, std::move(known));
        },
        [this, &engine](core::JobSystem::Result<SystemLookup> lookup) {
            addSystemFonts(engine, std::move(lookup));
        }, {.owner = running.getLifetime(), .pool = core::JobSystem::Pool::Io});
    // clang-format on
}

// Each face is read once, so a run of Chinese reads its font once. A face counts only when HarfBuzz reads it, the engine draws its tables and it holds the character, so the bitmaps of an emoji face and a face that the platform names for a character it lacks are refused.
TextPlugin::SystemLookup TextPlugin::findSystemFaces(const platform::SystemFontsClient& fonts, std::span<const char32_t> codePoints, std::vector<std::string> known) {
    SystemLookup lookup;
    for (const char32_t codePoint : codePoints) {
        const platform::SystemFontsClient::Face face = fonts.find(static_cast<std::uint32_t>(codePoint));
        if (face.name.empty() || std::ranges::find(known, face.name) != known.end()) {
            continue;
        }

        const std::string name(face.name);
        known.push_back(name);

        std::vector<std::uint8_t> bytes;
        try {
            const std::span<const std::byte> read = fonts.read(face);
            bytes.reserve(read.size());
            std::ranges::transform(read, std::back_inserter(bytes), [](std::byte value) { return std::to_integer<std::uint8_t>(value); });
        } catch (const std::runtime_error& error) {
            lookup.failures.emplace_back(error.what());
            lookup.refused.push_back(name);
            continue;
        }

        const int index = static_cast<int>(face.index);
        const std::optional<text::FontFile> file = text::FontFile::read(std::span<const std::uint8_t>(bytes), static_cast<unsigned int>(index));
        const bool drawn = file && file->isDrawable() && file->findGlyph(codePoint) != 0;
        if (!drawn) {
            lookup.refused.push_back(name);
            continue;
        }

        lookup.faces.push_back({.name = name, .face = index, .bytes = std::move(bytes)});
    }

    return lookup;
}

// A face that the system did not hand over logs why, and the characters of the faces that were refused draw the missing glyph of their font.
void TextPlugin::addSystemFonts(core::Engine& engine, core::JobSystem::Result<SystemLookup> lookup) {
    lookingUp = false;

    if (!lookup.isOk()) {
        core::Log::warning("The fonts of the system could not be looked up: {}", lookup.error);
        systemFonts->finish(requested);
        return;
    }

    for (const std::string& failure : lookup.value->failures) {
        core::Log::warning("{}", failure);
    }

    for (std::string& name : lookup.value->refused) {
        core::Log::debug("The font of the system \"{}\" holds no glyph that the engine draws for the characters it was found for.", name);
        systemFonts->refuse(std::move(name));
    }

    for (SystemLookup::Found& found : lookup.value->faces) {
        const text::TrueTypeFont::Options options{.face = found.face};
        systemFonts->add({.name = found.name, .font = std::make_shared<text::TrueTypeFont>(engine.getGraphics(), std::move(found.bytes), options)});
    }

    systemFonts->finish(requested);
}

void TextPlugin::endFrame(core::Engine&, const core::Plugin::StageContext&) {
    std::erase_if(images, [](const auto& entry) { return !entry.second.used; });

    for (auto& [path, image] : images) {
        image.used = false;
    }

    std::erase_if(drawnTexts, [](const auto& entry) { return !entry.second.used; });

    for (auto& [hash, drawn] : drawnTexts) {
        drawn.used = false;
    }
}

std::size_t TextPlugin::hashDrawn(std::string_view markup, const text::RichTextOptions& options) noexcept {
    std::size_t hash = std::hash<std::string_view>{}(markup);
    for (const std::size_t part : {std::hash<const void*>{}(options.family.get()), std::hash<float>{}(options.size), std::hash<float>{}(options.maxWidth), std::hash<float>{}(options.scale), std::hash<std::string_view>{}(options.language)}) {
        hash ^= part + std::size_t{0x9E3779B9U} + (hash << 6U) + (hash >> 2U);
    }

    return hash;
}

bool TextPlugin::isSameDrawn(const DrawnText& drawn, std::string_view markup, const text::RichTextOptions& options, std::span<const FontName> fonts) noexcept {
    const text::RichTextOptions& kept = drawn.options;
    const bool sameOptions = kept.family == options.family && kept.size == options.size && kept.bold == options.bold && kept.italic == options.italic && kept.color == options.color && kept.maxWidth == options.maxWidth && kept.align == options.align && kept.direction == options.direction && kept.language == options.language && kept.lineSpacing == options.lineSpacing && kept.lineHeight == options.lineHeight && kept.scale == options.scale && kept.revealSpeed == options.revealSpeed && kept.underlineLinks == options.underlineLinks && kept.balance == options.balance && kept.ligatures == options.ligatures && kept.code == options.code;
    // clang-format off
    const bool sameFonts = std::ranges::equal(drawn.fonts, fonts, [](const auto& drawnFont, const FontName& given) {
        return drawnFont.first == given.first && drawnFont.second == given.second;
    });
    // clang-format on
    return sameOptions && sameFonts && drawn.markup == markup;
}

std::function<std::shared_ptr<text::FontFamily>(std::string_view)> TextPlugin::makeFontLookup(std::span<const FontName> fonts) {
    std::map<std::string, std::shared_ptr<text::FontFamily>, std::less<>> families;
    for (const auto& [name, family] : fonts) {
        families.insert_or_assign(std::string(name), family);
    }

    // clang-format off
    return [families = std::move(families)](std::string_view name) -> std::shared_ptr<text::FontFamily> {
        const auto found = families.find(name);
        return found != families.end() ? found->second : nullptr;
    };
    // clang-format on
}

text::RichText& TextPlugin::getDrawnText(std::string_view markup, const text::RichTextOptions& options, std::span<const FontName> fonts, double seconds) {
    const std::size_t hash = hashDrawn(markup, options);
    auto [first, last] = drawnTexts.equal_range(hash);
    auto found = std::find_if(first, last, [&](const auto& entry) { return isSameDrawn(entry.second, markup, options, fonts); });
    if (found == last) {
        text::RichTextOptions kept = options;
        if (!fonts.empty()) {
            kept.fonts = makeFontLookup(fonts);
        }

        auto made = std::make_unique<text::RichText>(std::string(markup), kept, getRegistry());
        std::vector<std::pair<std::string, std::shared_ptr<text::FontFamily>>> names(fonts.begin(), fonts.end());
        found = drawnTexts.emplace(hash, DrawnText{.markup = std::string(markup), .options = std::move(kept), .fonts = std::move(names), .text = std::move(made)});
    }

    DrawnText& drawn = found->second;
    drawn.used = true;
    const auto time = static_cast<float>(seconds);
    if (time > drawn.text->getTime()) {
        drawn.text->update(time - drawn.text->getTime());
    }

    return *drawn.text;
}

void TextPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool TextPlugin::isMoving() const {
    return std::ranges::any_of(drawnTexts, [](const auto& entry) { return entry.second.text->isAnimating(); });
}

graphics::Texture TextPlugin::getImage(core::Engine& engine, std::string_view path) {
    auto found = images.find(path);
    if (found == images.end()) {
        found = images.emplace(std::string(path), CachedImage{.texture = engine.getAssets().load<graphics::Texture>("texture", path)}).first;
    }

    found->second.used = true;
    return found->second.texture;
}

const std::shared_ptr<text::RichTextRegistry>& TextPlugin::getRegistry() const {
    if (!registry) {
        throw std::logic_error("The text plugin has not started.");
    }

    return registry;
}

} // namespace haylen::plugins
