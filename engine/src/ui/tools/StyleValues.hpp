#pragma once

#include <array>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/tools/PropertyEditors.hpp"

namespace haylen::ui {

// Checks a value that a person gave a property of a type of the styles, such as `paint` or `corners`, by the reader of the styles and the palette of the theme, so whatever an inspector hands an app is a value that `setStyle` takes.
class StyleValues final {
  public:
    // Throws `UnfinishedValue` for a value that no style takes, and does nothing for the types that belong to no style.
    static void require(const PropertyEditors::Field& field, const core::Variant& value, const Theme& theme);

  private:
    // A type of the styles, the key of a style that takes its values and what the person can write.
    struct Kind {
        std::string_view type;
        std::string_view key;
        std::string_view sentence;
    };

    static constexpr std::string_view kColorSentence = "Write a color such as \"#FF2E7D32\", or a color of the theme such as \"accent\".";
    static constexpr std::array<Kind, 5> kKinds{{
        {PropertyEditors::kPaint, "background", "Write a color such as \"#FF2E7D32\", a color of the theme such as \"accent\", or a gradient or a surface in JSON."},
        {PropertyEditors::kEdges, "padding", "Write a length such as \"12\", or a space of the theme such as \"space.medium\"."},
        {PropertyEditors::kCorners, "radius", "Write a length such as \"12\", a share of the side such as \"50%\", or a radius of the theme such as \"radius.medium\"."},
        {PropertyEditors::kShadow, "shadows", kColorSentence},
        {PropertyEditors::kBorder, "border", kColorSentence},
    }};

    // Whether the palette of the theme holds every color of it that the value names.
    [[nodiscard]] static bool hasPalette(const core::Json& value, const Theme& theme);
};

} // namespace haylen::ui
