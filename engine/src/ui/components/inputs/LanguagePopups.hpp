#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/ui/LanguageProvider.hpp"
#include "haylen/ui/PopupPlacement.hpp"
#include "haylen/ui/Theme.hpp"
#include "ui/Popup.hpp"
#include "ui/tools/FuzzyMatch.hpp"

namespace haylen::ui {

class Context;
class Painter;

// What floats over a code editor for the services of its language: the list of choices at the caret, which holds the suggestions that match the word being typed, best first, or the code actions of the selection, the documentation of the chosen suggestion beside the list, and the cards of a hint and of the signature of a call. The list keeps the focus in the editor, which chooses in it with the arrows, and its rows answer the pointer, while the cards take no input.
class LanguagePopups final {
  public:
    // The rows that the list shows at once, which follow the chosen row through a longer list.
    static constexpr std::size_t kShownRows = 8;

    // The most suggestions that the list ranks, best first.
    static constexpr std::size_t kMaxRows = 200;

    // A card of text next to a place of the editor: a first line in the font of the code with the colors of some of its characters, such as the active parameter of a signature, and a paragraph under it.
    struct Card {
        std::string_view title;
        std::span<const text::ColorRun> titleColors;
        std::string_view body;
        math::Rect2D anchor;
        PopupPlacement::Side side = PopupPlacement::Side::Bottom;
    };

    LanguagePopups() : list("##languageChoices") {}

    // Shows suggestions ranked by the word before the caret, or the code actions of the selection in the order the provider gave them, and tells whether any row shows.
    bool showSuggestions(std::vector<LanguageProvider::Suggestion> value, std::string_view word);
    bool showActions(std::vector<LanguageProvider::Action> value);

    // Ranks the suggestions again by the word before the caret, and tells whether any still matches.
    bool filter(std::string_view word);

    void close();
    [[nodiscard]] bool isOpen() const noexcept {
        return !rows.empty();
    }
    [[nodiscard]] bool isShowingActions() const noexcept {
        return showingActions;
    }

    // Moves the chosen row by a number of rows, around the ends of the list.
    void move(int step);

    [[nodiscard]] const LanguageProvider::Suggestion& getChosenSuggestion() const;
    [[nodiscard]] const LanguageProvider::Action& getChosenAction() const;

    // Draws the list next to the caret while it shows, and returns whether the pointer picked a row in this frame, which it then chose. A list that the person closed, by a press outside it or the escape key, lets its rows go.
    [[nodiscard]] bool draw(Context& context, const math::Rect2D& caret);

    // Whether a point lies on the list or the documentation beside it, as they drew in the last frame.
    [[nodiscard]] bool contains(math::Vec2 point) const noexcept;

    // Draws a card that takes no input, under the name of its pane, and returns its frame.
    static math::Rect2D drawCard(Context& context, const Card& card, std::string_view name);

  private:
    // The width of the list and the widest line of a card, as shares of the width of a tooltip of the theme, and the gap between a card and what it points at.
    static constexpr float kListWidth = 1.5F;
    static constexpr float kCardWidth = 1.5F;
    static constexpr float kCardGap = 4.0F;

    // A row of the list: the place of its suggestion or action in what the provider answered, its score and the code points of its label that the word matched.
    struct Row {
        std::size_t index = 0;
        int score = 0;
        std::array<std::uint8_t, FuzzyMatch::kMaxQuery> places{};
        std::size_t placeCount = 0;
    };

    [[nodiscard]] std::string_view getLabel(const Row& row) const;
    void paintRow(Painter& painter, Context& context, const Row& row, const math::Rect2D& bounds);
    [[nodiscard]] static Theme::Color getKindColor(LanguageProvider::SuggestionKind kind) noexcept;
    [[nodiscard]] static std::string_view getKindMark(LanguageProvider::SuggestionKind kind) noexcept;

    Popup list;
    std::vector<LanguageProvider::Suggestion> suggestions;
    std::vector<LanguageProvider::Action> actions;
    std::vector<Row> rows;
    FuzzyMatch::Matched matched;
    std::vector<text::ColorRun> colors;
    std::size_t chosen = 0;
    std::size_t first = 0;
    bool showingActions = false;
    bool opening = false;
    math::Rect2D listFrame;
    math::Rect2D documentationFrame;
};

} // namespace haylen::ui
