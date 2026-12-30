#pragma once

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/EventQueueClient.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/TextInputSessionProvider.hpp"
#include "haylen/ui/TextInputSessionsClient.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::platform {

// The text input of an embedded app. While the embedded app has the input of the player, the field that it edits edits through the text input of the app around it, with the input methods and the on-screen keyboard of the system, as a field that a plugin draws itself does through `haylen.ui.TextInputSessions`, and the edits reach the embedded app as the edits of a native field at the start of its next frame. An app around it without that service hands the embedded app keys and characters, which its fields edit from.
class EmbeddedTextInput final : public TextInput {
  public:
    explicit EmbeddedTextInput(std::vector<Event>& appEvents) noexcept : events(appEvents) {}

    // Takes the sessions of the app around it, which may be absent, whether the fields there open at the end of their text, and the owner that the owner of each session it begins belongs to, as the engine of the embedded app opens.
    void connect(ui::TextInputSessionsClient value, bool fromEnd, core::LifetimesService& lifetimes, HaylenOwner parent) noexcept;

    // Begins the session of the field that the embedded app edits once it has the input of the player, and ends it once it loses that input.
    void setFocused(bool value);

    // Where the app around it shows the surface in its framebuffer pixels, and the size of the surface in pixels, which places the field of a session for the input methods and the on-screen keyboard.
    void setPlacement(const math::Rect2D& pixels, math::Vec2 surfaceSize) noexcept;

    // Forgets the session and the field as the engine of the embedded app closes, once the owner that the owner of its session belongs to ended.
    void reset();

    [[nodiscard]] bool isNative() const noexcept override {
        return sessions.isPresent();
    }
    [[nodiscard]] bool isOpenedAtEnd() const noexcept override {
        return openedAtEnd;
    }
    void edit(const Field& value) override;
    void finish() override;
    [[nodiscard]] std::uint64_t getEditedField() const noexcept override {
        return field ? field->id : 0;
    }

  private:
    // The field of the embedded app as a field that the app around it draws itself, whose edits, actions and end reach the embedded app.
    class Session final : public ui::TextInputSessionProvider {
      public:
        explicit Session(EmbeddedTextInput& value) noexcept : input(value) {}

        void edit(std::string_view text, std::int32_t selectionStart, std::int32_t selectionEnd) override;
        void act(EventQueueClient::TextAction action) override;
        void end() override;

      private:
        EmbeddedTextInput& input;
    };

    void begin();
    void end();
    void pushAction(Action action);
    [[nodiscard]] Field place(const Field& value) const noexcept;
    [[nodiscard]] math::Rect2D toHost(const math::Rect2D& rect) const noexcept;

    std::vector<Event>& events;
    ui::TextInputSessionsClient sessions;
    core::LifetimesService* owners = nullptr;
    HaylenOwner owner = 0;
    bool openedAtEnd = false;
    HaylenOwner sessionOwner = 0;
    Session session{*this};
    std::optional<Field> field;
    HaylenHandle handle = 0;
    bool focused = false;
    math::Rect2D placement;
    math::Vec2 surface;
};

} // namespace haylen::platform
