#include "haylen/ui/EngineTexts.hpp"

#include "haylen/platform/Accessibility.hpp"

namespace haylen::ui {

TextValue EngineTexts::toValue(Id id) {
    return {.literal = {}, .key = std::string(kPrefix).append(core::EnumNames<Id>::name(id))};
}

std::array<TextValue, EngineTexts::kCount> EngineTexts::toValues() {
    std::array<TextValue, kCount> values;
    for (const Id id : core::EnumNames<Id>::values()) {
        values[static_cast<std::size_t>(id)] = toValue(id);
    }

    return values;
}

std::optional<std::string_view> EngineTexts::findDefault(std::string_view key) noexcept {
    const std::optional<Id> id = key.starts_with(kPrefix) ? core::EnumNames<Id>::fromName(key.substr(kPrefix.size())) : std::nullopt;
    if (!id) {
        return std::nullopt;
    }

    switch (*id) {
    case Id::Cut:
        return "Cut";
    case Id::Copy:
        return "Copy";
    case Id::Paste:
        return "Paste";
    case Id::SelectAll:
        return "Select All";
    case Id::Close:
        return "Close";
    case Id::Remove:
        return "Remove";
    case Id::SheetGrabber:
        return "Sheet grabber";
    case Id::PreviousMonth:
        return "Previous month";
    case Id::NextMonth:
        return "Next month";
    case Id::PreviousYears:
        return "Previous years";
    case Id::NextYears:
        return "Next years";
    case Id::Color:
        return "Color";
    case Id::Saturation:
        return "Saturation";
    case Id::Brightness:
        return "Brightness";
    case Id::Hue:
        return "Hue";
    case Id::Opacity:
        return "Opacity";
    case Id::Degrees:
        return "{count} degrees";
    case Id::CommandPlaceholder:
        return "Type a command";
    case Id::NoPreview:
        return "This file has no preview.";
    case Id::OutputMirror:
        return platform::Accessibility::kOutputMirrorLabel;
    case Id::ListEnd:
        return "End of the list";
    case Id::Page:
        return "Page";
    case Id::PagePosition:
        return "{page} of {count}";
    case Id::LongPress:
        return "Long press";
    case Id::ItemsShown:
        return "{first} to {last} of {count}";
    }

    return std::nullopt;
}

} // namespace haylen::ui
