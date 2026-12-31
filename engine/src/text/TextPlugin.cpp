#include "haylen/text/TextPlugin.hpp"
#include "haylen/core/Owners.hpp"

#include <algorithm>
#include <chrono>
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
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontAssetOptions.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "text/EffectsService.hpp"
#include "text/FontFamiliesService.hpp"
#include "text/FontFamilyFile.hpp"
#include "text/FontFile.hpp"
#include "text/FontFormatsService.hpp"
#include "text/GlyphFields.hpp"
#include "text/IconsService.hpp"
#include "text/LanguageSegmentersService.hpp"
#include "text/ShapersService.hpp"

namespace haylen::text {

TextPlugin::TextPlugin() : effectsService(std::make_unique<EffectsService>()), familiesService(std::make_unique<FontFamiliesService>(library)), formatsService(std::make_unique<FontFormatsService>(library)), iconsService(std::make_unique<IconsService>()), segmentersService(std::make_unique<LanguageSegmentersService>(library)), shapersService(std::make_unique<ShapersService>(library)) {}

TextPlugin::~TextPlugin() = default;

void TextPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.text");
    definition.setName("Text");
    definition.provide(*this);
    definition.provide(library);
    definition.provide(EffectsClient::kName, effectsService->getObject());
    definition.provide(FontFamiliesClient::kName, familiesService->getObject());
    definition.provide(FontFormatsClient::kName, formatsService->getObject());
    definition.provide(IconsClient::kName, iconsService->getObject());
    definition.provide(LanguageSegmentersClient::kName, segmentersService->getObject());
    definition.provide(ShapersClient::kName, shapersService->getObject());
    definition.require(platform::SystemFontsClient::kName, systemFontsObject, core::PluginDefinition::Need::Optional);
    definition.hook<&TextPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&TextPlugin::beginFrame>(core::Stages::kPreUpdate);
    definition.hook<&TextPlugin::endFrame>(core::Stages::kEndFrame);
}

struct TextPlugin::DecodedFont {
    BitmapFont::Description description;
    std::vector<std::string> paths{};
};

// Grid options travel as `{"characters": "ABC", "cellWidth": 8, "cellHeight": 8, "spacing": [1, 1], "margin": [0, 0], "advance": 0, "lineHeight": 0, "baseline": 0}` with the texture options of the image.
BitmapFont::Grid TextPlugin::readGrid(const core::Json& options) {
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
    const BitmapFont::Grid grid = readGrid(options);
    core::Json normalized = graphics::TextureAssetOptions::write(graphics::TextureAssetOptions::read(graphics::TextureAssetOptions::pick(options)));
    normalized.update({{"characters", grid.characters}, {"cellWidth", core::JsonNumber::fromFloat(grid.cellWidth)}, {"cellHeight", core::JsonNumber::fromFloat(grid.cellHeight)}, {"spacing", {core::JsonNumber::fromFloat(grid.spacing.x), core::JsonNumber::fromFloat(grid.spacing.y)}}, {"margin", {core::JsonNumber::fromFloat(grid.margin.x), core::JsonNumber::fromFloat(grid.margin.y)}}, {"advance", core::JsonNumber::fromFloat(grid.advance)}, {"lineHeight", core::JsonNumber::fromFloat(grid.lineHeight)}, {"baseline", core::JsonNumber::fromFloat(grid.baseline)}});
    return normalized;
}

// The library starts with the two fonts that the engine embeds, the default font and the monospace font that draws mono text, such as the `[code]` of rich text.
void TextPlugin::start(core::Engine& engine) {
    assets::Manager& manager = engine.getAssets();
    graphics::Device& device = engine.getGraphics();
    appShown = false;
    glyphFields = std::make_shared<GlyphFields>(engine.getJobs(), GlyphFields::chooseBudget(engine.getSystem().getInfo().memoryBytes));
    engine.getFrameComposer().addSource(*glyphFields);
    library.getTypesetter()->setGlyphFields(glyphFields);
    engine.getEvents().on<core::Engine::AppLowMemory>([this](const core::Engine::AppLowMemory&, core::EventBus::Event&) { glyphFields->releaseUnshown(); }, {.priority = core::EventBus::kAfterApp, .owner = getLifetime()});
    // clang-format off
    library.setBuiltInFonts([&device](FontLibrary::BuiltIn font, std::shared_ptr<Typesetter> typesetter) -> std::shared_ptr<Font> {
        const std::span<const std::uint8_t> file = font == FontLibrary::BuiltIn::Regular ? core::EmbeddedFiles::getDefaultFont() : core::EmbeddedFiles::getMonospaceFont();
        FontFormat::Decoded decoded{.bytes = std::vector<std::uint8_t>(file.begin(), file.end())};
        return std::make_shared<TrueTypeFont>(device, std::move(decoded), TrueTypeFont::Options{}, std::move(typesetter));
    });
    // clang-format on

    const core::Owners owners(engine.getKernel());
    familiesService->start(owners, manager);
    formatsService->start(owners);
    segmentersService->start(owners);
    shapersService->start(owners);
    systemFontsService = platform::SystemFontsClient(systemFontsObject);
    running.restart();
    registry = std::make_shared<RichTextRegistry>();
    effectsService->start(owners, *registry);
    iconsService->start(engine, *registry);

    // clang-format off
    // The font formats read a file on the thread of the worker that decodes it, so a format of a plugin that unpacks a font never holds a frame.
    manager.addType<std::shared_ptr<Font>, FontFormat::Decoded, Font>({
        .name = "font",
        .extensions = {".ttf", ".otf", ".ttc"},
        .options = {FontAssetOptions::kKeys.begin(), FontAssetOptions::kKeys.end()},
        .normalize = [](const core::Json& options) { return FontAssetOptions::write(FontAssetOptions::read(options)); },
        .decode = [this](assets::Manager::Request& request) { return decodeFont(request); },
        .finalize = [this, &device](FontFormat::Decoded decoded, const assets::Manager::Request& request) -> std::shared_ptr<Font> {
            return std::make_shared<TrueTypeFont>(device, std::move(decoded), FontAssetOptions::read(request.options), library.getTypesetter());
        },
        .reload = [this](const std::shared_ptr<Font>& font, assets::Manager::Request& request) {
            static_cast<TrueTypeFont&>(*font).replace(decodeFont(request));
        },
    }, getLifetime());

    // Page images of a BMFont sit next to the file and load as textures with the options of the font, so they share the texture cache.
    manager.addType<std::shared_ptr<Font>, DecodedFont, Font>({
        .name = "bitmapFont",
        .extensions = {".fnt"},
        .options = {graphics::TextureAssetOptions::kKeys.begin(), graphics::TextureAssetOptions::kKeys.end()},
        .normalize = [&manager](const core::Json& options) { return manager.normalizeOptions("texture", options); },
        .decode = [](assets::Manager::Request& request) {
            DecodedFont decoded{.description = BitmapFont::parse(request.bytes)};
            for (const std::string& page : decoded.description.pages) {
                decoded.paths.push_back(io::Path::join(io::Path::folder(request.path), page));
            }

            return decoded;
        },
        .finalize = [this, &manager](DecodedFont decoded, const assets::Manager::Request& request) -> std::shared_ptr<Font> {
            std::vector<graphics::Texture> pages;
            for (const std::string& path : decoded.paths) {
                pages.push_back(manager.load<graphics::Texture>("texture", path, request.options));
            }

            return std::make_shared<BitmapFont>(decoded.description, std::move(pages), library.getTypesetter());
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
    manager.addType<std::shared_ptr<Font>, BitmapFont::Grid, Font>({
        .name = "gridFont",
        .options = {"characters", "cellWidth", "cellHeight", "spacing", "margin", "advance", "lineHeight", "baseline", "filter", "wrap"},
        .normalize = &normalizeGrid,
        .decode = [](assets::Manager::Request& request) { return readGrid(request.options); },
        .finalize = [this, &manager](BitmapFont::Grid grid, const assets::Manager::Request& request) -> std::shared_ptr<Font> {
            const graphics::Texture page = manager.load<graphics::Texture>("texture", request.path, graphics::TextureAssetOptions::pick(request.options));
            return std::make_shared<BitmapFont>(BitmapFont::describeGrid(grid, page.getSize()), std::vector<graphics::Texture>{page}, library.getTypesetter());
        },
        .streams = [](const core::Json&) { return true; },
        .dependencies = [](const BitmapFont::Grid&, const assets::Manager::Request& request) {
            return std::vector<assets::Manager::Dependency>{{.type = "texture", .path = request.path, .options = graphics::TextureAssetOptions::pick(request.options)}};
        },
    }, getLifetime());

    manager.addType<std::shared_ptr<FontFamily>, FontFamilyFile, FontFamily>({
        .name = "fontFamily",
        .extensions = {".fontfamily"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return FontFamilyFile::read(request); },
        .finalize = [this, &manager](const FontFamilyFile& file, const assets::Manager::Request& request) {
            return file.load(manager, describeFamily(request), library.getSystemFonts());
        },
        .dependencies = [&manager](const FontFamilyFile& file, const assets::Manager::Request& request) {
            const std::string label = describeFamily(request);
            std::vector<assets::Manager::Dependency> fonts;
            for (std::string& path : file.listFonts(label)) {
                std::string type = FontFamilyFile::findType(manager, label, path);
                fonts.push_back({.type = std::move(type), .path = std::move(path), .options = core::Json::object()});
            }

            return fonts;
        },
    }, getLifetime());
    // clang-format on
}

// A format with faces of its own opens the face of the options, and a face of an OpenType collection is picked as the font reads it.
FontFormat::Decoded TextPlugin::decodeFont(assets::Manager::Request& request) const {
    const TrueTypeFont::Options options = FontAssetOptions::read(request.options);
    if (options.face < 0) {
        throw std::invalid_argument("The face of a TrueType font is an index from 0.");
    }

    return library.getFormats().decode(std::move(request.bytes), static_cast<unsigned int>(options.face), request.path);
}

std::string TextPlugin::describeFamily(const assets::Manager::Request& request) {
    return "The font family \"" + request.path + "\"";
}

// Effects registered from Lua hold Lua functions, which must go before the Lua state closes.
void TextPlugin::stop(core::Engine& engine) {
    drawnTexts.clear();
    registry->clear();
    library.clear();
    engine.getFrameComposer().removeSource(*glyphFields);
    glyphFields.reset();
    running.end();
    lookingUp = false;
}

void TextPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    if (lookingUp) {
        return;
    }

    if (retryAt && std::chrono::steady_clock::now() >= *retryAt) {
        library.getSystemFonts()->askAgain(unread);
        unread.clear();
        retryAt.reset();
    }

    lookUpSystemFonts(engine);
}

// The lookup runs on the I/O pool, one at a time, and skips the faces that arrived or were refused before.
void TextPlugin::lookUpSystemFonts(core::Engine& engine) {
    SystemFonts& systemFonts = *library.getSystemFonts();
    systemFonts.takeRequests(requested);

    if (requested.empty()) {
        return;
    }

    std::vector<std::string> known = systemFonts.getKnownNames();
    lookingUp = true;
    // clang-format off
    engine.getJobs().run(
        [this, fonts = systemFontsService, codePoints = requested, known = std::move(known)]() mutable {
            return findSystemFaces(fonts, codePoints, std::move(known));
        },
        [this, &engine](core::Result<SystemLookup> lookup) {
            addSystemFonts(engine, std::move(lookup));
        }, {.owner = running.getLifetime(), .pool = core::JobSystem::Pool::Io});
    // clang-format on
}

// Each face is read once, so a run of Chinese reads its font once, through the font formats like any font, and one that the system does not hand over fails for every character of the lookup that it draws. A face counts only when it reads, the engine draws its glyphs and it holds the character, so a face whose pictures are in a format of its system alone and a face that the platform names for a character it lacks are refused.
TextPlugin::SystemLookup TextPlugin::findSystemFaces(const platform::SystemFontsClient& client, std::span<const char32_t> codePoints, std::vector<std::string> known) const {
    SystemLookup lookup;
    std::vector<std::string> failed;
    for (const char32_t codePoint : codePoints) {
        const platform::SystemFontsClient::Face face = client.find(static_cast<std::uint32_t>(codePoint));
        if (std::ranges::find(failed, face.name) != failed.end()) {
            lookup.unread.push_back(codePoint);
            continue;
        }

        if (face.name.empty() || std::ranges::find(known, face.name) != known.end()) {
            continue;
        }

        const std::string name(face.name);
        std::vector<std::uint8_t> bytes;
        try {
            const std::span<const std::byte> read = client.read(face);
            bytes.reserve(read.size());
            std::ranges::transform(read, std::back_inserter(bytes), [](std::byte value) { return std::to_integer<std::uint8_t>(value); });
        } catch (const std::runtime_error& error) {
            lookup.failures.emplace_back(error.what());
            lookup.unread.push_back(codePoint);
            failed.push_back(name);
            continue;
        }

        known.push_back(name);
        if (!library.getFormats().recognizes(bytes)) {
            lookup.refused.push_back(name);
            continue;
        }

        FontFormat::Decoded decoded;
        try {
            decoded = library.getFormats().decode(std::move(bytes), face.index, face.name);
        } catch (const std::runtime_error& error) {
            lookup.failures.emplace_back(error.what());
            lookup.refused.push_back(name);
            continue;
        }

        if (!draws(decoded, face.index, codePoint)) {
            lookup.refused.push_back(name);
            continue;
        }

        lookup.faces.push_back({.name = name, .face = static_cast<int>(face.index), .decoded = std::move(decoded)});
    }

    return lookup;
}

bool TextPlugin::draws(const FontFormat::Decoded& decoded, unsigned int face, char32_t codePoint) {
    if (decoded.face) {
        return decoded.face->findGlyph(codePoint) != 0;
    }

    const std::optional<FontFile> file = FontFile::read(std::span<const std::uint8_t>(decoded.bytes), face);
    const std::uint32_t glyph = file ? file->findGlyph(codePoint) : 0;
    return glyph != 0 && file->isDrawable(glyph);
}

// A face that the system did not hand over logs why and is asked for again after a pause, and the characters of the faces that were refused draw the missing glyph of their font.
void TextPlugin::addSystemFonts(core::Engine& engine, core::Result<SystemLookup> lookup) {
    SystemFonts& systemFonts = *library.getSystemFonts();
    lookingUp = false;

    if (!lookup.isOk()) {
        core::Log::warning("The fonts of the system could not be looked up: {}", lookup.getFailure().message);
        systemFonts.finish(requested);
        systemFonts.postpone(requested);
        retrySystemFonts(requested);
        return;
    }

    SystemLookup looked = std::move(lookup).getValue();
    for (const std::string& failure : looked.failures) {
        core::Log::warning("{}", failure);
    }

    for (std::string& name : looked.refused) {
        core::Log::debug("The font of the system \"{}\" holds no glyph that the engine draws for the characters it was found for.", name);
        systemFonts.refuse(std::move(name));
    }

    for (SystemLookup::Found& found : looked.faces) {
        const TrueTypeFont::Options options{.face = found.face};
        systemFonts.add({.name = found.name, .font = std::make_shared<TrueTypeFont>(engine.getGraphics(), std::move(found.decoded), options, library.getTypesetter())});
    }

    systemFonts.finish(requested);
    if (!looked.unread.empty()) {
        systemFonts.postpone(looked.unread);
        retrySystemFonts(looked.unread);
    } else if (!looked.faces.empty()) {
        retryPause = kFirstPause;
    }
}

void TextPlugin::retrySystemFonts(std::span<const char32_t> codePoints) {
    unread.insert(unread.end(), codePoints.begin(), codePoints.end());
    retryAt = std::chrono::steady_clock::now() + retryPause;
    retryPause = std::min(retryPause * 2, kLongestPause);
}

// The splash screen covers the frames whose glyphs still show their first pictures or whose letters wait for a font of the system, and the first frame that the app shows is whole and sharp.
void TextPlugin::endFrame(core::Engine& engine, const core::Plugin::StageContext& stage) {
    if (!stage.drawing) {
        return;
    }

    appShown = appShown || engine.isFrameComplete();
    if (!appShown && (glyphFields->isWaiting() || library.getSystemFonts()->isWaiting())) {
        engine.getFrames().markIncomplete();
    }

    std::erase_if(drawnTexts, [](const auto& entry) { return !entry.second.used; });

    for (auto& [hash, drawn] : drawnTexts) {
        drawn.used = false;
    }
}

std::size_t TextPlugin::hashDrawn(std::string_view markup, const RichTextOptions& options) noexcept {
    std::size_t hash = std::hash<std::string_view>{}(markup);
    for (const std::size_t part : {std::hash<const void*>{}(options.family.get()), std::hash<float>{}(options.size), std::hash<float>{}(options.maxWidth), std::hash<float>{}(options.scale), std::hash<std::string_view>{}(options.language)}) {
        hash ^= part + std::size_t{0x9E3779B9U} + (hash << 6U) + (hash >> 2U);
    }

    return hash;
}

bool TextPlugin::isSameDrawn(const DrawnText& drawn, std::string_view markup, const RichTextOptions& options, std::span<const FontName> fonts) noexcept {
    const RichTextOptions& kept = drawn.options;
    const bool sameOptions = kept.family == options.family && kept.size == options.size && kept.bold == options.bold && kept.italic == options.italic && kept.color == options.color && kept.maxWidth == options.maxWidth && kept.align == options.align && kept.direction == options.direction && kept.tableDirection == options.tableDirection && kept.language == options.language && kept.lineSpacing == options.lineSpacing && kept.lineHeight == options.lineHeight && kept.scale == options.scale && kept.revealSpeed == options.revealSpeed && kept.underlineLinks == options.underlineLinks && kept.balance == options.balance && kept.ligatures == options.ligatures && kept.code == options.code && kept.pixelSnap == options.pixelSnap;
    // clang-format off
    const bool sameFonts = std::ranges::equal(drawn.fonts, fonts, [](const auto& drawnFont, const FontName& given) {
        return drawnFont.first == given.first && drawnFont.second == given.second;
    });
    // clang-format on
    return sameOptions && sameFonts && drawn.markup == markup;
}

std::function<std::shared_ptr<FontFamily>(std::string_view)> TextPlugin::makeFontLookup(std::span<const FontName> fonts) {
    std::map<std::string, std::shared_ptr<FontFamily>, std::less<>> families;
    for (const auto& [name, family] : fonts) {
        families.insert_or_assign(std::string(name), family);
    }

    // clang-format off
    return [this, families = std::move(families)](std::string_view name) -> std::shared_ptr<FontFamily> {
        const auto found = families.find(name);
        return found != families.end() ? found->second : library.findFamily(name);
    };
    // clang-format on
}

RichText& TextPlugin::getDrawnText(std::string_view markup, const RichTextOptions& options, std::span<const FontName> fonts, double seconds) {
    const std::size_t hash = hashDrawn(markup, options);
    const std::uint64_t revision = library.getRevision();
    auto [first, last] = drawnTexts.equal_range(hash);
    auto found = std::find_if(first, last, [&](const auto& entry) { return entry.second.revision == revision && isSameDrawn(entry.second, markup, options, fonts); });

    // A text whose `[font]` tags name families of the library lays out again once the library changes.
    if (found == last) {
        RichTextOptions kept = options;
        if (!fonts.empty() || !kept.fonts) {
            kept.fonts = makeFontLookup(fonts);
        }

        auto made = std::make_unique<RichText>(std::string(markup), kept, getRegistry());
        std::vector<std::pair<std::string, std::shared_ptr<FontFamily>>> names(fonts.begin(), fonts.end());
        found = drawnTexts.emplace(hash, DrawnText{.markup = std::string(markup), .options = std::move(kept), .fonts = std::move(names), .text = std::move(made), .revision = revision});
    }

    DrawnText& drawn = found->second;
    drawn.used = true;
    const double passed = seconds - drawn.text->getTime();
    if (passed > 0.0) {
        drawn.text->update(static_cast<float>(passed));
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

const std::shared_ptr<RichTextRegistry>& TextPlugin::getRegistry() const {
    if (!registry) {
        throw std::logic_error("The text plugin has not started.");
    }

    return registry;
}

} // namespace haylen::text
