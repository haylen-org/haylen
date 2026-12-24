#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "haylen/core/LifetimeSource.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/ui/Theme.hpp"

namespace haylen::ui {

// The font families that themes bring in their `fontFiles`. Each belongs to the theme that brings it and leaves the font library with it, so a theme that names another file takes the place of the family that the theme before it brought.
class ThemeFonts final {
  public:
    using Loader = std::function<std::shared_ptr<text::Font>(const std::string& file)>;

    // Returns the theme with the families that its files bring, which join the library until nothing holds the theme. A name that a family of the app or the engine answers keeps it, and themes that bring one file under one name share its family.
    [[nodiscard]] std::shared_ptr<const Theme> bring(text::FontLibrary& library, Theme theme, const Loader& load);

  private:
    // A theme with the owner of its families.
    struct Held {
        Theme theme;
        core::LifetimeSource owner;
    };

    struct Brought {
        std::string name;
        std::string file;
        std::weak_ptr<text::FontFamily> family;
    };

    [[nodiscard]] std::shared_ptr<text::FontFamily> findBrought(const std::string& name, const std::string& file) const;
    [[nodiscard]] bool isBrought(const std::shared_ptr<text::FontFamily>& family) const;

    std::vector<Brought> families;
};

} // namespace haylen::ui
