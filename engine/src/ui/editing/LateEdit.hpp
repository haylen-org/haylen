#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/platform/TextInput.hpp"
#include "text/Editing.hpp"

namespace haylen::ui {

// An edit that the native field made on a revision that the UI had already replaced, such as a letter typed right after an arrow, before the native field heard where the caret went. The edit keeps its distance from the selection of its revision, so it lands at the selection of the UI, and nothing that the person typed is lost.
class LateEdit final {
  public:
    // What the native field held at a revision, with the selection that stands for the one of the UI now, in code points of the text, which starts at the code point `windowStart` of the document.
    struct Base {
        std::uint64_t revision = 0;
        std::string text;
        int selectionStart = 0;
        int selectionEnd = 0;
        int windowStart = 0;
    };

    // Applies what an edit changed since its base to a field, at the selection that the field has now.
    static text::Editing::Result apply(text::Editing& editing, const Base& base, const platform::TextInput::Edit& edit, double time);

    // Returns the characters that an edit added to its base, or none when it changed what the base held, as a correction of the keyboard does.
    [[nodiscard]] static std::u32string findTyped(const Base& base, const platform::TextInput::Edit& edit);

  private:
    // The code points of the base that the edit replaced, and the text it put there.
    struct Change {
        std::ptrdiff_t from = 0;
        std::ptrdiff_t to = 0;
        std::u32string_view removed;
        std::u32string_view inserted;
    };

    // A range of code points of the document.
    struct Place {
        std::ptrdiff_t from = 0;
        std::ptrdiff_t to = 0;
    };

    // The change reaches no further than the caret of the edit, which tells the one of two equal characters that a deletion took, and covers the selection that it replaced.
    [[nodiscard]] static Change findChange(const Base& base, const platform::TextInput::Edit& edit, std::u32string_view before, std::u32string_view after);

    // The place of the document that the change edits, or nothing when it corrects a text that the document holds nowhere near.
    [[nodiscard]] static std::optional<Place> findPlace(const text::Editing& editing, const Base& base, const Change& change, const Place& selection);

    [[nodiscard]] static bool holds(const text::Document& document, const Place& place, std::u32string_view text);
    [[nodiscard]] static std::string prepare(text::Editing& editing, const Place& place, std::u32string_view inserted);
    static text::Editing::Result select(text::Editing& editing, const Base& base, const platform::TextInput::Edit& edit, const Place& selection);
};

} // namespace haylen::ui
