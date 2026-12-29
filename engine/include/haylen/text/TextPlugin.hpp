#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/platform/SystemFontsClient.hpp"
#include "haylen/text/BitmapFont.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/RichTextOptions.hpp"
#include "haylen/text/RichTextRegistry.hpp"

namespace haylen::text {

class EffectsService;
class FontFamiliesService;
class FontFormatsService;
class GlyphFields;
class IconsService;
class LanguageSegmentersService;
class ShapersService;

// Owns the text services the engine shares: the font library `haylen.text.FontLibrary` with the fonts that the engine embeds, the families of names and the fonts of the system, which `haylen.platform.SystemFonts` finds where the platform provides it, the registries of the contract that plugins of any language add font formats, shapers, language segmenters and font families to, `haylen.text.FontFormats`, `Shapers`, `LanguageSegmenters` and `FontFamilies`, the registry of the effects and icons that rich text markup names, which `haylen.text.Icons` adds icons to, and the `font` asset type for TrueType and OpenType files, the `bitmapFont` type for BMFont files, the `gridFont` type for images of equal cells and the `fontFamily` type for files that name the fonts of a family.
class TextPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.text.Text";

    TextPlugin();
    ~TextPlugin() override;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);
    void endFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    [[nodiscard]] const std::shared_ptr<RichTextRegistry>& getRegistry() const;

    // A name of a `[font]` tag and the family the options of a drawn text give it, sorted by name, whose text the caller keeps while it draws.
    using FontName = std::pair<std::string_view, std::shared_ptr<FontFamily>>;

    // Returns the rich text that immediate draws and measures of the markup with the options share, made at the first one and kept while frames keep using it, so text drawn the same way every frame lays out once. The options compare by their values, `fonts` by the names and families it lists, and the text runs at the seconds given, the time the app has run. A text that a frame does not use goes at the end of that frame.
    [[nodiscard]] RichText& getDrawnText(std::string_view markup, const RichTextOptions& options, std::span<const FontName> fonts, double seconds);

    // Returns the storage that each draw reads the fonts of its options into, so draws reuse it.
    [[nodiscard]] std::vector<FontName>& getDrawnFonts() noexcept {
        return drawnFonts;
    }

    // Returns the function that rich text asks for the family of the name of a `[font]` tag, which keeps its own copy of the names and asks the font library for a name that the fonts given do not hold.
    [[nodiscard]] std::function<std::shared_ptr<FontFamily>(std::string_view)> makeFontLookup(std::span<const FontName> fonts);

  private:
    // The pause before the first new try for a font of the system that failed, which doubles with each further failure up to the longest one.
    static constexpr std::chrono::seconds kFirstPause{1};
    static constexpr std::chrono::seconds kLongestPause{300};

    // Whether rich text that the last frame drew moves by itself, through an effect or a reveal that runs.
    [[nodiscard]] bool isMoving() const;

    struct DecodedFont;

    // What a lookup of the fonts of the system found on the I/O pool: the faces it read that the engine had not loaded, with their files, the names of the faces it refused, the code points whose faces the system did not hand over and why each failure happened.
    struct SystemLookup {
        struct Found {
            std::string name;
            int face = 0;
            FontFormat::Decoded decoded;
        };

        std::vector<Found> faces;
        std::vector<std::string> refused;
        std::vector<char32_t> unread;
        std::vector<std::string> failures;
    };

    // Looks up the code points that families asked for since the last lookup, one lookup at a time, and adds the faces it finds once they arrive.
    void lookUpSystemFonts(core::Engine& engine);
    [[nodiscard]] SystemLookup findSystemFaces(const platform::SystemFontsClient& fonts, std::span<const char32_t> codePoints, std::vector<std::string> known) const;

    // Tells whether the engine draws a code point with the face of a font.
    [[nodiscard]] static bool draws(const FontFormat::Decoded& decoded, unsigned int face, char32_t codePoint);
    void addSystemFonts(core::Engine& engine, core::Result<SystemLookup> lookup);

    // Plans the next try for the code points whose lookup failed, which joins those that wait already.
    void retrySystemFonts(std::span<const char32_t> codePoints);

    struct DrawnText {
        std::string markup;
        RichTextOptions options;
        std::vector<std::pair<std::string, std::shared_ptr<FontFamily>>> fonts;
        std::unique_ptr<RichText> text;
        std::uint64_t revision = 0;
        bool used = false;
    };

    [[nodiscard]] static std::size_t hashDrawn(std::string_view markup, const RichTextOptions& options) noexcept;
    [[nodiscard]] static bool isSameDrawn(const DrawnText& drawn, std::string_view markup, const RichTextOptions& options, std::span<const FontName> fonts) noexcept;

    // Reads a font file through the font formats of the library, which any thread may do.
    [[nodiscard]] FontFormat::Decoded decodeFont(assets::Manager::Request& request) const;
    [[nodiscard]] static std::string describeFamily(const assets::Manager::Request& request);
    [[nodiscard]] static core::Json normalizeGrid(const core::Json& options);
    [[nodiscard]] static BitmapFont::Grid readGrid(const core::Json& options);

    HaylenObject systemFontsObject{};
    platform::SystemFontsClient systemFontsService;
    FontLibrary library;
    std::unique_ptr<EffectsService> effectsService;
    std::unique_ptr<FontFamiliesService> familiesService;
    std::unique_ptr<FontFormatsService> formatsService;
    std::unique_ptr<IconsService> iconsService;
    std::unique_ptr<LanguageSegmentersService> segmentersService;
    std::unique_ptr<ShapersService> shapersService;
    std::shared_ptr<GlyphFields> glyphFields;

    // Whether the app showed a complete frame, after which a glyph that sharpens keeps no frame incomplete.
    bool appShown = false;
    std::shared_ptr<RichTextRegistry> registry;
    std::vector<char32_t> requested;
    bool lookingUp = false;

    // The code points whose faces the system did not hand over, such as while memory is short, the time of their next try and the pause before the one after it.
    std::vector<char32_t> unread;
    std::optional<std::chrono::steady_clock::time_point> retryAt;
    std::chrono::seconds retryPause = kFirstPause;

    // Lives from the start of the plugin to its stop, so a lookup that ends after the stop changes nothing.
    core::LifetimeSource running;
    std::unordered_multimap<std::size_t, DrawnText> drawnTexts;
    std::vector<FontName> drawnFonts;
};

} // namespace haylen::text
