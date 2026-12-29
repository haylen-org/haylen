#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/ui/editing/TextValue.hpp"

namespace haylen::ui {

// The texts of its own that the UI shows or speaks to the person, such as the commands of the edit menu and the names of buttons without a text. Each one has a key of the localization catalog, `haylen.ui.` with its name, such as `haylen.ui.copy`, and an English text that shows while the catalog lacks the key.
class EngineTexts final {
  public:
    enum class Id : std::uint8_t {
        Cut,
        Copy,
        Paste,
        SelectAll,
        Close,
        Remove,
        SheetGrabber,
        PreviousMonth,
        NextMonth,
        PreviousYears,
        NextYears,
        Color,
        Saturation,
        Brightness,
        Hue,
        Opacity,
        Degrees,
        CommandPlaceholder,
        NoPreview,
        OutputMirror,
        ListEnd,
        Page,
        PagePosition,
        LongPress,
        ItemsShown,
    };

    static constexpr std::size_t kCount = 25;
    static constexpr std::string_view kPrefix = "haylen.ui.";

    // The start of the keys of the names of controls, which a binding follows with a dot in the place of its colon, such as `haylen.ui.controls.key.leftShift`.
    static constexpr std::string_view kControlPrefix = "haylen.ui.controls.";

    // Returns the text as a value that translates with the language, which a property takes as its default.
    [[nodiscard]] static TextValue toValue(Id id);

    // Returns the values of every text, in the order of `Id`.
    [[nodiscard]] static std::array<TextValue, kCount> toValues();

    // Returns the English text of a key of the catalog, or nothing for a key that names no text of the UI. Its placeholders fill as those of the catalog do.
    [[nodiscard]] static std::optional<std::string_view> findDefault(std::string_view key) noexcept;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::EngineTexts::Id> : EnumTable<haylen::ui::EngineTexts::Id> {
    static constexpr std::array<Entry, haylen::ui::EngineTexts::kCount> kNames{{
        {"cut", Value::Cut}, {"copy", Value::Copy}, {"paste", Value::Paste}, {"selectAll", Value::SelectAll}, {"close", Value::Close}, {"remove", Value::Remove}, {"sheetGrabber", Value::SheetGrabber}, {"previousMonth", Value::PreviousMonth}, {"nextMonth", Value::NextMonth}, {"previousYears", Value::PreviousYears}, {"nextYears", Value::NextYears}, {"color", Value::Color}, {"saturation", Value::Saturation}, {"brightness", Value::Brightness}, {"hue", Value::Hue}, {"opacity", Value::Opacity}, {"degrees", Value::Degrees}, {"commandPlaceholder", Value::CommandPlaceholder}, {"noPreview", Value::NoPreview}, {"outputMirror", Value::OutputMirror}, {"listEnd", Value::ListEnd}, {"page", Value::Page}, {"pagePosition", Value::PagePosition}, {"longPress", Value::LongPress}, {"itemsShown", Value::ItemsShown},
    }};
};

} // namespace haylen::core
