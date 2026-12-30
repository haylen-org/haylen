#pragma once

#include <cstddef>
#include <exception>
#include <functional>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/input/Gesture.hpp"

namespace haylen::input {

class Input;

// The recognizers of gestures, which turn the input of each frame into the gestures that the app reads in that frame, such as the taps, swipes and pinches of `GestureRecognizer` or a stroke that a plugin recognizes. Each recognizer names the types of the gestures it emits, which no other recognizer names, and every recognizer of the engine and of plugins joins the same list.
class Recognizers final {
  public:
    struct Recognizer {
        // Reads the input of the frame, whose time `Input::getFrameSeconds` holds, and emits the gestures it recognizes.
        std::function<void(const Input& input)> update;

        // Drops what the recognizer tracks without recognizing it, which the engine does when the window loses the focus or the app leaves the foreground.
        std::function<void()> cancel;
    };

    Recognizers();

    // Adds a recognizer of the gestures of the types it names, which run in the order they were added, until the owner ends or the connection is disconnected. Throws `std::invalid_argument` for a type that is not a word in camel case or that another recognizer names.
    core::Connection add(Recognizer recognizer, std::span<const std::string_view> types, core::Lifetime owner);

    // Adds a gesture to the gestures of the frame that updates next, or of the frame that updates now while a recognizer emits it. Throws `std::invalid_argument` for a gesture of a type that no recognizer names.
    void emit(const Gesture& gesture);

    // Runs the recognizers and makes what they emitted since the last update the gestures of the frame. A recognizer that fails emits nothing more in that frame, and `takeFailures` hands over every failure.
    void update(const Input& input);
    [[nodiscard]] std::vector<std::exception_ptr> takeFailures() noexcept;

    // Tells every recognizer to drop what it tracks. A cancel that follows another with no update between them does nothing, such as the loss of the focus and the inactive app that one switch of apps brings.
    void cancel() noexcept;

    // Drops every recognizer without cancelling it, and the gestures they emitted.
    void clear() noexcept;

    [[nodiscard]] std::span<const Gesture> getGestures() const noexcept {
        return gestures;
    }

  private:
    struct Entry final : core::Connection::Link {
        Recognizer recognizer;

        // The texts of the names of the process, which outlive the recognizer as the gestures that it emitted do.
        std::vector<std::string_view> types;
        core::Lifetime owner;

        // The recognizers that took types of this one from its owner, which retires, and recognize in its place while one of them lives.
        std::vector<std::weak_ptr<Entry>> successors;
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
        [[nodiscard]] bool isReplaced() const noexcept;
    };

    // Returns the text of the type that a recognizer names, which lasts as long as the process, or an empty text for a type that none names.
    [[nodiscard]] std::string_view findType(std::string_view type) const noexcept;

    // Whether a recognizer whose owner does not retire names the type.
    [[nodiscard]] bool isTaken(std::string_view type) const noexcept;
    [[nodiscard]] static bool isWord(std::string_view type) noexcept;
    void prune();

    std::vector<std::shared_ptr<Entry>> entries;
    std::vector<Gesture> gestures;
    std::vector<Gesture> emitted;
    core::FailureList failures;
    bool cancelled = false;
};

} // namespace haylen::input
