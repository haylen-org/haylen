#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/net/StateReplicator.hpp"
#include "net/StateLayout.hpp"
#include "net/StateTimeline.hpp"

namespace haylen::net {

// One object of a `StateReplicator`, with the values that this player writes and the states that it captured and received.
struct StateObject final {
    // The removal that the authority announced, which happens once the player shows its step.
    struct Removal {
        std::uint64_t step = 0;
        bool destroyed = false;
    };

    // What holds some of the fields in the app.
    struct Binding {
        std::unique_ptr<StateReplicator::Subject> subject;
        StateLayout::Fields fields = 0;
    };

    StateObject(std::uint32_t identifier, std::size_t typeIndex, const StateLayout& typeLayout, std::size_t history) : id(identifier), type(typeIndex), layout(&typeLayout), words(typeLayout.getInitial().begin(), typeLayout.getInitial().end()), captured(typeLayout.getWordCount(), history), received(typeLayout.getWordCount(), history), priority(typeLayout.getType().priority), radius(typeLayout.getType().radius) {}

    static constexpr std::uint64_t kNothingViewed = std::numeric_limits<std::uint64_t>::max();

    void changeOwner(std::optional<std::uint32_t> player, std::uint8_t change) noexcept {
        owner = player;
        ownership = change;
        viewedStep = kNothingViewed;
    }

    std::uint32_t id;
    std::size_t type;
    const StateLayout* layout;

    // The values that this player writes, or that the authority took from the owner.
    std::vector<std::uint32_t> words;
    StateTimeline captured;
    StateTimeline received;

    std::optional<std::uint32_t> owner;

    // A count of the changes of the owner, by which the authority tells the states of an earlier ownership apart.
    std::uint8_t ownership = 0;
    std::uint32_t groups = 0;
    double priority;
    double radius;

    // Grows with every captured state, and the steps in a row without a change.
    std::uint64_t version = 0;
    unsigned unchanged = 0;

    // The last step in which the object still rested before it moved.
    std::uint64_t restedUntil = 0;

    // Whether the app heard that the object appeared, that it left and that its owner changed.
    bool shown = false;
    bool left = false;
    bool ownerChanged = false;
    std::optional<Removal> removal;

    // Whether the states that arrived are those of an earlier authority, which the first one of the authority replaces whatever its step is.
    bool inherited = false;

    // Whether the app hears of the object only as this player becomes the authority, so its first subjects take the values that arrived.
    bool arriving = false;

    // What the last update showed: the step of the state it held, which no state has before the first one, whether it was settled and the values of that state, which tell a change that the app hears.
    std::uint64_t viewedStep = kNothingViewed;
    bool settled = false;
    std::vector<std::uint32_t> viewed;
    std::vector<Binding> bindings;
};

} // namespace haylen::net
