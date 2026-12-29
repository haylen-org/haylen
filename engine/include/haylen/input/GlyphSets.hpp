#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/platform/GamepadLabels.hpp"

namespace haylen::input {

// The sets of the glyphs of the controls, the pictures that prompts show for the bindings of the actions, such as the buttons of the gamepads of a console or the keys of a keyboard in the art of the app. A prompt asks the sets from the set added last to the first, so a set covers the glyphs of the sets before it, and the first set that has a glyph answers.
class GlyphSets final {
  public:
    // The control whose glyph a prompt shows, with the gamepad it shows the control of, from 1, or 0 for none.
    struct Request {
        std::string_view binding;
        std::uint32_t gamepad = 0;
        platform::GamepadLabels labels = platform::GamepadLabels::Unknown;
        std::string_view gamepadName;
    };

    // Returns the path of the image asset of the glyph of a control, or an empty text when the set has none.
    using GlyphSet = std::function<std::string(const Request& request)>;

    // Adds a set before the sets that are already there, until the owner ends or the connection is disconnected.
    core::Connection add(GlyphSet set, core::Lifetime owner);

    // Returns the path of the image asset of the glyph of a control, or an empty text when no set has one.
    [[nodiscard]] std::string find(const Request& request);

    void clear() noexcept {
        entries.clear();
    }

  private:
    struct Entry final : core::Connection::Link {
        GlyphSet set;
        core::Lifetime owner;
        bool connected = true;
        bool blocked = false;

        void disconnect() override {
            connected = false;
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    std::vector<std::shared_ptr<Entry>> entries;
};

} // namespace haylen::input
