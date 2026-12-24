#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/platform/Event.hpp"

namespace haylen::input {

// The first step of the written order of the input of the player: the filters hear each input as it arrives, in the order they were added, before the input, the UI and the app read it, and the first filter that takes an input keeps it from every later step. A filter that takes a key, a mouse button or a finger as it goes down keeps that press, so its repeats, its moves and its release reach that filter alone, also once the filter was removed, and never the app. Filters hear keys, characters, the mouse and fingers, one finger at a time, while the edits of native text fields always reach their fields.
class Filters final {
  public:
    using Filter = std::function<bool(const platform::Event& event)>;

    // Adds a filter after the filters that are already there, until the owner ends or the connection is disconnected. A filter added while an input is filtered hears the next input.
    core::Connection add(Filter filter, core::Lifetime owner);

    // Runs the filters on one input and returns what passes on to the input, the UI and the app, which is the input itself, a copy without the fingers that filters hold, or null when the filters took all of it. A filter that fails counts as one that let the input pass, and `takeFailures` hands over every failure.
    [[nodiscard]] const platform::Event* apply(const platform::Event& event);
    [[nodiscard]] std::vector<std::exception_ptr> takeFailures() noexcept;

    // Lets go of every press that a filter holds, which the engine does when the window loses the focus, since the platform may never report their releases.
    void releaseAll() noexcept;

    // Drops every filter and every press it holds.
    void clear() noexcept;

  private:
    struct Entry final : core::Connection::Link {
        Filter filter;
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

    using Holder = std::shared_ptr<Entry>;

    [[nodiscard]] const platform::Event* applyKey(const platform::Event& event);
    [[nodiscard]] const platform::Event* applyMouse(const platform::Event& event);
    [[nodiscard]] const platform::Event* applyTouches(const platform::Event& event);
    [[nodiscard]] Holder offer(const platform::Event& event);
    void hand(const Holder& holder, const platform::Event& event);
    [[nodiscard]] bool call(Entry& entry, const platform::Event& event);
    [[nodiscard]] Holder* findTouchHolder(std::uint64_t id) noexcept;
    void releaseTouch(std::uint64_t id) noexcept;
    [[nodiscard]] const platform::Event& single(const platform::Event& event, const platform::TouchPoint& point);
    void prune();

    std::vector<Holder> entries;
    std::array<Holder, Controls::kKeyCount> keyHolders{};
    std::array<Holder, Controls::kMouseButtonCount> buttonHolders{};
    std::vector<std::pair<std::uint64_t, Holder>> touchHolders;
    platform::Event passed;
    platform::Event oneTouch;
    core::FailureList failures;
};

} // namespace haylen::input
