#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/SystemFonts.hpp"

namespace haylen::text {

// The one owner of the fonts that an app names: the default font and the monospace font that the engine embeds, the families that the app and its plugins add by name, and the fonts of the system that every family draws what none of its fonts holds with. A name means the same family in a theme, a `[font]` tag of rich text and a draw, and the families `default` and `monospace` are always there. The text plugin provides it as the source-only service `haylen.text.FontLibrary`.
class FontLibrary final {
  public:
    static constexpr std::string_view kService = "haylen.text.FontLibrary";
    static constexpr std::string_view kDefaultName = "default";
    static constexpr std::string_view kMonospaceName = "monospace";

    FontLibrary() = default;

    FontLibrary(const FontLibrary&) = delete;
    FontLibrary& operator=(const FontLibrary&) = delete;

    // Takes the fonts that the engine embeds, which the text plugin makes once the graphics device is there, and starts the fonts of the system afresh.
    void setBuiltInFonts(std::shared_ptr<Font> regular, std::shared_ptr<Font> monospace);

    // Lets every font and family go, before the graphics device does.
    void clear();

    [[nodiscard]] const std::shared_ptr<Font>& getDefaultFont() const noexcept {
        return defaultFont;
    }
    [[nodiscard]] const std::shared_ptr<Font>& getMonospaceFont() const noexcept {
        return monospaceFont;
    }

    // The family of the default font, whose mono face is the monospace font.
    [[nodiscard]] const std::shared_ptr<FontFamily>& getDefaultFamily() const noexcept {
        return defaultFamily;
    }
    [[nodiscard]] const std::shared_ptr<FontFamily>& getMonospaceFamily() const noexcept {
        return monospaceFamily;
    }
    [[nodiscard]] const std::shared_ptr<SystemFonts>& getSystemFonts() const noexcept {
        return systemFonts;
    }

    // Adds a family under a name until the owner ends or the connection is disconnected. The family added last under a name answers, so a plugin covers a family of the app or of the engine, and the family before it answers again once it ends. Throws `std::invalid_argument` for an empty name or a family without a regular face.
    core::Connection addFamily(std::string name, std::shared_ptr<FontFamily> family, core::Lifetime owner);

    // Returns the family of a name, or null for a name that no family has.
    [[nodiscard]] std::shared_ptr<FontFamily> findFamily(std::string_view name);

    // The names of the families, the built-in ones first and then in the order they were first added.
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

    // Lets the families whose owners ended go, which counts a revision.
    void removeEnded();

    std::shared_ptr<SystemFonts> systemFonts;
    std::shared_ptr<Font> defaultFont;
    std::shared_ptr<Font> monospaceFont;
    std::shared_ptr<FontFamily> defaultFamily;
    std::shared_ptr<FontFamily> monospaceFamily;
    std::vector<std::shared_ptr<Entry>> entries;
    std::uint64_t revision = 0;
};

} // namespace haylen::text
