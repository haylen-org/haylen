#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/EngineTexts.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/ScrollFinger.hpp"
#include "ui/Scroller.hpp"
#include "ui/editing/EditableText.hpp"

namespace haylen::ui {

// A field that finds commands by their text over the list of the commands that match what the person typed, best first, such as the palette of an editor that runs any of its commands from the keyboard. With an empty field the list shows the commands the person ran last first. Up and down move the highlight while the field keeps the keyboard, return runs the highlighted command and a press on a row runs its command, and each run reports an event and moves the command to the front of the recent ones. The rows scroll under the wheel, the trackpad and a finger, and fade along the edges past which they continue.
class CommandPalette final : public Component {
  public:
    // The command that the person ran.
    struct Ran {
        static constexpr std::string_view kName = "run";

        std::string command;

        static void describe(core::TypeBuilder<Ran>& type) {
            type.name("CommandPaletteRan").category(core::TypeDescriptor::Category::Event).field<&Ran::command>("command");
        }
    };

    // The person cancelled the field while it edited, such as with the escape key.
    struct Dismissed {
        static constexpr std::string_view kName = "dismiss";

        static void describe(core::TypeBuilder<Dismissed>& type) {
            type.name("CommandPaletteDismissed").category(core::TypeDescriptor::Category::Event);
        }
    };

    static constexpr std::size_t kMaxCommands = 10000;
    static constexpr int kMaxRecent = 50;

    static void describe(KindBuilder<CommandPalette>& builder);

    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override {
        return direction == FocusDirection::Up || direction == FocusDirection::Down;
    }
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;
    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;
    bool handleKey(InputContext& input, const KeyEvent& event) override;
    bool handleText(InputContext& input, const TextEvent& event) override;
    bool handleAction(InputContext& input, const ActionEvent& event) override;

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    struct Command {
        std::string id;
        TextValue text;
        TextValue group;
        std::string shortcut;
        bool enabled = true;
    };

    // The rows that a palette is as tall as, besides its field, while it holds that many commands.
    static constexpr std::size_t kShownRows = 8;

    void readCommands(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeCommands(std::string_view name) const;
    void readRecent(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeRecent(std::string_view name) const;

    [[nodiscard]] static math::Rect2D getField(Context& context, const math::Rect2D& bounds);
    [[nodiscard]] static math::Rect2D getList(Context& context, const math::Rect2D& bounds);
    [[nodiscard]] math::Rect2D getRow(Context& context, const math::Rect2D& list, std::size_t place) const;

    // Orders the commands the list shows for the query, and starts the list from its first row with the highlight on it.
    void rank(Context& context);

    [[nodiscard]] EditableText::Result drawField(Context& context, const math::Rect2D& field);
    void followKeys(Context& context);
    void followScroll(Context& context, const math::Rect2D& list);
    void drawRows(Context& context, const math::Rect2D& list);
    void move(Context& context, int by);
    void reveal(Context& context, const math::Rect2D& list);
    void run(Context& context, std::size_t place);
    void recordSelection(Context& context);
    void recordCaret(Context& context);

    void paintRow(Painter& painter, Context& context, const math::Rect2D& row, const Command& command);

    std::vector<Command> commands;
    std::string query;
    std::vector<std::string> recent;
    int recentLimit = 5;
    TextValue placeholder = EngineTexts::toValue(EngineTexts::Id::CommandPlaceholder);

    // The place of each command by its id, which the recent commands find theirs in.
    std::map<std::string, std::size_t, std::less<>> places;

    // The commands the list shows in their order and the score of each command for the query, whose storage the next ranking reuses, and whether the list needs ranking again.
    std::vector<std::size_t> shown;
    std::vector<int> scores;
    bool stale = true;
    std::size_t highlighted = 0;

    // The revision of the translations when the list ranked, since a query matches the translated texts of the commands.
    std::uint64_t rankedTexts = 0;
    bool revealing = false;

    EditableText editor;

    // The rows that the up and down keys and actions moved the highlight by since the palette last drew.
    int steps = 0;

    Scroller scroll;
    ScrollFinger finger;
    float paintedOffset = 0.0F;

    // The row under the pointer or held, and its state, which the highlight paints.
    std::optional<std::size_t> litRow;
    InteractionState litState;

    // Where the rows drew last, which tells the gestures of a press before the frame draws.
    math::Rect2D drawnList;

    // The label that screen readers read for a row, whose storage the next row reuses.
    std::string spoken;
};

} // namespace haylen::ui
