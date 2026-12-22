#pragma once

#include <cstdint>
#include <limits>
#include <string>
#include <utility>

#include "haylen/core/Lifetime.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::xr {

class Session;

// A place fixed to the world around the person, which the runtime follows as it learns more of the world, so what the app places at it stays where the person saw it. The app adds anchors to a session, and a runtime or an extension publishes the anchors of its own, such as the persistent anchors of earlier sessions or the images that it found. A runtime that tracks no anchors keeps an anchor of the app where the app placed it. The anchor ends when the app removes it, when its owner ends, when its runtime or extension takes it out, or when its session ends.
class Anchor final {
  public:
    using Location = SessionClient::Location;

    ~Anchor() = default;

    Anchor(const Anchor&) = delete;
    Anchor& operator=(const Anchor&) = delete;

    // The number of the anchor, which no other anchor of the app takes.
    [[nodiscard]] std::uint64_t getId() const noexcept {
        return id;
    }

    // Where the anchor is in the space of the session in the frame that the app updates, untracked while the runtime does not know where it is.
    [[nodiscard]] const Location& getLocation() const noexcept {
        return location;
    }

    // The name that the anchor keeps across sessions and devices, empty for an anchor of this session alone.
    [[nodiscard]] const std::string& getPersistentId() const noexcept {
        return persistentId;
    }

    // What the anchor marks, such as the name of an image that the runtime found, empty for an anchor that marks nothing of its own.
    [[nodiscard]] const std::string& getLabel() const noexcept {
        return label;
    }

    // Whether the app added the anchor, which only then removes it.
    [[nodiscard]] bool isAddedByApp() const noexcept {
        return addedByApp;
    }

    [[nodiscard]] bool isRemoved() const noexcept {
        return session == nullptr;
    }

    // Removes an anchor that the app added, which its session follows no more. Removing it again changes nothing. Throws `std::logic_error` for an anchor of a runtime or an extension, which takes it out itself.
    void remove();

  private:
    friend class Session;

    // The runtime or extension of the session that publishes the anchor, and the number that it publishes the anchor under.
    struct Origin {
        std::uint32_t source = 0;
        std::uint64_t key = 0;

        friend bool operator==(const Origin&, const Origin&) = default;
    };

    // The source of an anchor of the app that no runtime follows, which keeps the place where the app put it.
    static constexpr std::uint32_t kKeptSource = std::numeric_limits<std::uint32_t>::max();

    Anchor(Session& parent, std::uint64_t number, Origin from, bool byApp, core::Lifetime holder) : session(&parent), id(number), origin(from), addedByApp(byApp), owner(std::move(holder)) {}

    Session* session;
    std::uint64_t id;
    Origin origin;
    bool addedByApp;
    core::Lifetime owner;
    Location location{};
    std::string persistentId;
    std::string label;
};

} // namespace haylen::xr
