#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontFormats.hpp"
#include "haylen/text/SystemFonts.hpp"
#include "haylen/text/Typesetter.hpp"

namespace haylen::text {

// The one owner of the fonts that an app names and of what reads and lays them out: the default font and the monospace font that the engine embeds, the families that the app and its plugins add by name, the fonts of the system that every family draws what none of its fonts holds with, the formats of font files, and the typesetter with the shapers and the language segmenters. A name means the same family in a theme, a `[font]` tag of rich text and a draw. The families `default` and `monospace` are always there, and one that the app or a plugin adds under their name takes their place while its owner lives. The families `engine` and `engineMonospace` always mean the fonts that the engine embeds, laid out by the engine alone, for what must show whatever an app adds, such as the error screen and the debug windows. The text plugin provides it as the source-only service `haylen.text.FontLibrary`.
class FontLibrary final {
  public:
    // A font that the engine embeds.
    enum class BuiltIn : std::uint8_t {
        Regular,
        Monospace,
    };

    // Makes a font that the engine embeds, which lays text out by the rules of the typesetter, or without one by those of the engine alone.
    using BuiltInMaker = std::function<std::shared_ptr<Font>(BuiltIn, std::shared_ptr<Typesetter>)>;

    static constexpr std::string_view kService = "haylen.text.FontLibrary";
    static constexpr std::string_view kDefaultName = "default";
    static constexpr std::string_view kMonospaceName = "monospace";
    static constexpr std::string_view kEngineName = "engine";
    static constexpr std::string_view kEngineMonospaceName = "engineMonospace";

    FontLibrary() = default;

    FontLibrary(const FontLibrary&) = delete;
    FontLibrary& operator=(const FontLibrary&) = delete;

    // Makes the fonts that the engine embeds, once the graphics device is there, and starts the fonts of the system afresh. The fonts of `engine` and `engineMonospace` are made the first time something names them.
    void setBuiltInFonts(BuiltInMaker maker);

    // Lets every font and family go, before the graphics device does.
    void clear();

    // The regular faces of the families `default` and `monospace`, which are null before the engine starts.
    [[nodiscard]] std::shared_ptr<Font> getDefaultFont();
    [[nodiscard]] std::shared_ptr<Font> getMonospaceFont();

    // The regular face of the family `engine`.
    [[nodiscard]] std::shared_ptr<Font> getEngineFont();

    // The family `default`. The one of the engine draws mono text with the regular face of the family `monospace`.
    [[nodiscard]] std::shared_ptr<FontFamily> getDefaultFamily();
    [[nodiscard]] std::shared_ptr<FontFamily> getMonospaceFamily();
    [[nodiscard]] const std::shared_ptr<SystemFonts>& getSystemFonts() const noexcept {
        return systemFonts;
    }

    // The formats of the font files that the engine reads.
    [[nodiscard]] FontFormats& getFormats() noexcept {
        return formats;
    }
    [[nodiscard]] const FontFormats& getFormats() const noexcept {
        return formats;
    }

    // The shapers and the language segmenters, which every font that the library, the assets and the scripts make shares.
    [[nodiscard]] const std::shared_ptr<Typesetter>& getTypesetter() const noexcept {
        return typesetter;
    }

    // Adds a family under a name until the owner ends or the connection is disconnected. The family added last under a name answers, so a plugin covers a family of the app or of the engine, and the family before it answers again once it ends. Throws `std::invalid_argument` for an empty name, a name that the engine keeps, `engine` or `engineMonospace`, or a family without a regular face.
    core::Connection addFamily(std::string name, std::shared_ptr<FontFamily> family, core::Lifetime owner);

    // Returns the family of a name, or null for a name that no family has.
    [[nodiscard]] std::shared_ptr<FontFamily> findFamily(std::string_view name);

    // The names of the families that an app names and replaces, `default` and `monospace` first and then in the order they were first added, without the ones of the engine alone.
    [[nodiscard]] std::vector<std::string> getFamilyNames();

    // Grows whenever a name starts or stops answering with a family, so what keeps the families of names, such as the fonts of a theme, takes them again.
    [[nodiscard]] std::uint64_t getRevision();

  private:
    // A family that answers its name while its owner lives and its connection is neither disconnected nor blocked, and every change of that counts a revision of its library.
    struct Entry final : core::Connection::Link {
        FontLibrary* library = nullptr;
        std::string name;
        std::shared_ptr<FontFamily> family;
        core::Lifetime owner;
        bool connected = true;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !owner.isEnded();
        }
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    [[nodiscard]] static std::shared_ptr<Font> getRegular(const std::shared_ptr<FontFamily>& family);

    // Lets the families whose owners ended go, which counts a revision.
    void removeEnded();

    // Returns the default family of the engine, made again once another family answers `monospace`.
    [[nodiscard]] std::shared_ptr<FontFamily> findBuiltInDefault();

    // Makes the families `engine` and `engineMonospace` the first time.
    void makeEngineFamilies();

    FontFormats formats;
    std::shared_ptr<Typesetter> typesetter = std::make_shared<Typesetter>();
    BuiltInMaker makeBuiltIn;
    std::shared_ptr<SystemFonts> systemFonts;
    std::shared_ptr<FontFamily> defaultFamily;
    std::shared_ptr<FontFamily> monospaceFamily;
    std::shared_ptr<FontFamily> engineFamily;
    std::shared_ptr<FontFamily> engineMonospaceFamily;
    std::vector<std::shared_ptr<Entry>> entries;
    std::uint64_t revision = 0;
};

} // namespace haylen::text
