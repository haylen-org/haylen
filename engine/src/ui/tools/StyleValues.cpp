#include "ui/tools/StyleValues.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/VariantJson.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "ui/style/StyleReader.hpp"
#include "ui/tools/UnfinishedValue.hpp"

namespace haylen::ui {

// A margin takes lengths below 0, which the inner space of a node does not, so the sides of a property of that name read as a margin.
void StyleValues::require(const PropertyEditors::Field& field, const core::Variant& value, const Theme& theme) {
    const auto kind = std::ranges::find(kKinds, field.type, &Kind::type);
    if (kind == kKinds.end()) {
        return;
    }

    const std::string key(field.name == "margin" && field.type == PropertyEditors::kEdges ? field.name : kind->key);
    core::Json written = core::VariantJson::toJson(value);
    if (!hasPalette(written, theme)) {
        throw UnfinishedValue(std::string(kind->sentence));
    }

    core::Json style = core::Json::object();
    style[key] = field.type == PropertyEditors::kShadow ? core::Json::array({std::move(written)}) : std::move(written);
    try {
        ComponentStyle read;
        StyleReader::read(style, field.name, read);
    } catch (const std::invalid_argument&) {
        throw UnfinishedValue(std::string(kind->sentence));
    }
}

bool StyleValues::hasPalette(const core::Json& value, const Theme& theme) {
    if (value.is_structured()) {
        return std::ranges::all_of(value, [&theme](const core::Json& entry) { return hasPalette(entry, theme); });
    }

    if (!value.is_string()) {
        return true;
    }

    const std::string_view text = value.get_ref<const std::string&>();
    return !text.starts_with(Theme::kPalettePrefix) || theme.findPaletteColor(text.substr(Theme::kPalettePrefix.size())) != nullptr;
}

} // namespace haylen::ui
