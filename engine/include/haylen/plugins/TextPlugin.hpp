#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/platform/SystemFontsClient.hpp"
#include "haylen/text/BitmapFont.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/RichTextOptions.hpp"
#include "haylen/text/RichTextRegistry.hpp"

namespace haylen::plugins {

// Owns the text services the engine shares: the font library `haylen.text.FontLibrary` with the fonts that the engine embeds, the families of names and the fonts of the system, which `haylen.platform.SystemFonts` finds where the platform provides it, the registry of the effects and icons rich text markup names, and the `font` asset type for TrueType and OpenType files, the `bitmapFont` type for BMFont files, the `gridFont` type for images of equal cells and the `fontFamily` type for files that name the fonts of a family.
class TextPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.text.Text";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);
    void endFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    [[nodiscard]] const std::shared_ptr<text::RichTextRegistry>& getRegistry() const;

    // A name of a `[font]` tag and the family the options of a drawn text give it, sorted by name, whose text the caller keeps while it draws.
    using FontName = std::pair<std::string_view, std::shared_ptr<text::FontFamily>>;

    // Returns the rich text that immediate draws and measures of the markup with the options share, made at the first one and kept while frames keep using it, so text drawn the same way every frame lays out once. The options compare by their values, `fonts` by the names and families it lists, and the text runs at the seconds given, the time the app has run. A text that a frame does not use goes at the end of that frame.
    [[nodiscard]] text::RichText& getDrawnText(std::string_view markup, const text::RichTextOptions& options, std::span<const FontName> fonts, double seconds);

    // Returns the storage that each draw reads the fonts of its options into, so draws reuse it.
    [[nodiscard]] std::vector<FontName>& getDrawnFonts() noexcept {
        return drawnFonts;
    }

    // Returns the function that rich text asks for the family of the name of a `[font]` tag, which keeps its own copy of the names and asks the font library for a name that the fonts given do not hold.
    [[nodiscard]] std::function<std::shared_ptr<text::FontFamily>(std::string_view)> makeFontLookup(std::span<const FontName> fonts);

  private:
    // Whether rich text that the last frame drew moves by itself, through an effect or a reveal that runs.
    [[nodiscard]] bool isMoving() const;

    struct DecodedFont;

    // What a lookup of the fonts of the system found on the I/O pool: the faces it read that the engine had not loaded, with their files, the names of the faces it refused and why the faces it could not read failed.
    struct SystemLookup {
        struct Found {
            std::string name;
            int face = 0;
            std::vector<std::uint8_t> bytes;
        };

        std::vector<Found> faces;
        std::vector<std::string> refused;
        std::vector<std::string> failures;
    };

    // Looks up the code points that families asked for since the last lookup, one lookup at a time, and adds the faces it finds once they arrive.
    void lookUpSystemFonts(core::Engine& engine);
    [[nodiscard]] static SystemLookup findSystemFaces(const platform::SystemFontsClient& fonts, std::span<const char32_t> codePoints, std::vector<std::string> known);
    void addSystemFonts(core::Engine& engine, core::JobSystem::Result<SystemLookup> lookup);

    struct DrawnText {
        std::string markup;
        text::RichTextOptions options;
        std::vector<std::pair<std::string, std::shared_ptr<text::FontFamily>>> fonts;
        std::unique_ptr<text::RichText> text;
        std::uint64_t revision = 0;
        bool used = false;
    };

    [[nodiscard]] static std::size_t hashDrawn(std::string_view markup, const text::RichTextOptions& options) noexcept;
    [[nodiscard]] static bool isSameDrawn(const DrawnText& drawn, std::string_view markup, const text::RichTextOptions& options, std::span<const FontName> fonts) noexcept;

    // The paths of the fonts of the faces that a font family file names, empty for the faces it leaves out.
    struct FamilyFile {
        std::string regular;
        std::string bold;
        std::string italic;
        std::string boldItalic;
        std::string mono;
        std::vector<std::string> fallbacks;
        bool systemFonts = true;
    };

    [[nodiscard]] static FamilyFile readFamily(const assets::Manager::Request& request);
    [[nodiscard]] static std::vector<std::string> listFamilyFonts(const FamilyFile& file);
    [[nodiscard]] static core::Json normalizeGrid(const core::Json& options);
    [[nodiscard]] static text::BitmapFont::Grid readGrid(const core::Json& options);

    HaylenObject systemFontsObject{};
    platform::SystemFontsClient systemFontsService;
    text::FontLibrary library;
    std::shared_ptr<text::RichTextRegistry> registry;
    std::vector<char32_t> requested;
    bool lookingUp = false;

    // Lives from the start of the plugin to its stop, so a lookup that ends after the stop changes nothing.
    core::LifetimeSource running;
    std::unordered_multimap<std::size_t, DrawnText> drawnTexts;
    std::vector<FontName> drawnFonts;
};

} // namespace haylen::plugins
