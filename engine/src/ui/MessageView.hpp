#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/math/Color.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Message.hpp"

namespace haylen::platform {
class Accessibility;
}

namespace haylen::ui {

class Context;
class GuiLayer;
class Painter;

// Draws the messages of the navigation above every GUI and every presentation, each in an ImGui window of its own in the stack of its position, and answers the presses and swipes on them. A message slides in from the edge of its stack and fades in, settles into its place as the messages around it come and go, and fades out while its place shrinks, and only fades while the system asks for reduced motion. What the person did that runs code of the app waits for the next update of the navigation. Every message that comes on screen is announced to screen readers and joins the tree they read as an alert.
class MessageView final {
  public:
    MessageView(Context& drawingContext, GuiLayer& pointerLayer, platform::Accessibility& screenReaders);

    // Draws the messages in the stacks of the edges of an area in UI coordinates, the safe area or the area of the app that keeps clear of its bars.
    void draw(const std::vector<std::shared_ptr<Message>>& messages, const math::Rect& area);

  private:
    // The places of the parts of a message inside its frame.
    struct Layout {
        math::Vec2 size;
        float radius = 0.0F;
        math::Rect lead;
        math::Rect title;
        math::Rect text;
        math::Rect action;
        math::Rect close;
    };

    // The colors of a message for its variant and tone.
    struct Colors {
        math::Color fill;
        std::optional<math::Color> border;
        math::Color ink;
        math::Color accent;
        math::Color accentInk;
    };

    // A message floats low over what it covers, with this share of the shadow of dialogs and windows, so the messages of a stack never darken each other.
    static constexpr float kShadowLift = 0.4F;

    // A message behind the front of a closed deck shrinks by this share for each message in front of it.
    static constexpr float kDeckShrink = 0.05F;

    // A swipe past this share of the width of a message sends it away, and a shorter one springs back.
    static constexpr float kSwipeShare = 0.3F;
    static constexpr float kSwipeSpeed = 18.0F;

    // A message that lies this close to its place, in UI units, and to its depth rests there, so it asks for no more frames.
    static constexpr float kSettled = 0.5F;
    static constexpr float kSettledDepth = 0.01F;

    // The picture at the start of a banner, as a share of the height of a line of its text.
    static constexpr float kIconLines = 2.0F;

    void drawMessage(Message& message, const math::Rect& area);

    // Frees the window slots of the messages that are gone, and returns the slot of a message, the first free one the first time it draws.
    void releaseWindowSlots(const std::vector<std::shared_ptr<Message>>& messages);
    [[nodiscard]] std::size_t takeWindowSlot(std::uint64_t key);

    // Lays out the parts of a message no wider than `width`, or exactly as wide when it fills the width, as a snackbar, a banner and the messages of a deck do.
    [[nodiscard]] Layout layOut(const Message& message, float width, bool fill);
    [[nodiscard]] Colors getColors(const Message::Content& content) const;
    void drawParts(Painter& painter, Message& message, const Layout& layout, math::Vec2 origin);
    void paintLead(Painter& painter, const Message::Content& content, const Colors& colors, const math::Rect& area);
    void paintIndicator(Painter& painter, const Message::Content& content, const Colors& colors, const math::Rect& area);
    void followSwipe(Message& message, float width);

    // Whether a press holds the body, the action or the close button of a message, or the pointer lies over one of them, which holds its stack.
    [[nodiscard]] static bool isPressed(const Message& message) noexcept;
    [[nodiscard]] static bool isPointerOver(const Message& message) noexcept;

    // Writes what screen readers say of a message into storage every frame reuses: its title, its text and its action.
    void describe(const Message& message);
    [[nodiscard]] static bool endsSentence(std::string_view text) noexcept;

    Context& context;
    GuiLayer& layer;
    platform::Accessibility& accessibility;
    std::string spoken;

    // The key of the message that each window slot names, or zero for a free slot, so ImGui keeps only as many windows as messages show at once.
    std::vector<std::uint64_t> windowSlots;
};

} // namespace haylen::ui
