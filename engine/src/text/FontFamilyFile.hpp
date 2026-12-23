#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/SystemFonts.hpp"

namespace haylen::text {

// The paths of the fonts of the faces of a family, empty for the faces it leaves out, which a `.fontfamily` file or a plugin names. The fonts load as assets of the types of their extensions, so families that share a font share one.
struct FontFamilyFile {
    std::string regular{};
    std::string bold{};
    std::string italic{};
    std::string boldItalic{};
    std::string mono{};
    std::vector<std::string> fallbacks{};
    bool systemFonts = true;

    // Reads the keys of a family file, which are the fields of `graphics.newFontFamily` with the path of a font in place of each font.
    [[nodiscard]] static FontFamilyFile read(const assets::Manager::Request& request);

    // Lists the paths of the fonts of the faces and the fallbacks. Throws `std::invalid_argument` for a fallback without a path, naming the family by the label, such as `The font family "story"`.
    [[nodiscard]] std::vector<std::string> listFonts(std::string_view label) const;

    // Returns the asset type of a font. Throws `std::invalid_argument` for a file that is no font.
    [[nodiscard]] static std::string findType(const assets::Manager& manager, std::string_view label, std::string_view path);

    // Loads the fonts and makes the family, which draws what they lack with the fonts of the system unless the family leaves them out.
    [[nodiscard]] std::shared_ptr<FontFamily> load(assets::Manager& manager, std::string_view label, const std::shared_ptr<SystemFonts>& system) const;
};

} // namespace haylen::text
