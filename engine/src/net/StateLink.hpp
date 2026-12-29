#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/math/Vec3.hpp"
#include "haylen/net/StateReplicator.hpp"
#include "net/BitReader.hpp"
#include "net/BitWriter.hpp"
#include "net/StateLayout.hpp"
#include "net/StateObjects.hpp"

namespace haylen::net {

// The packets between a `StateReplicator` and one player: which state of each object the player confirmed, what is still on its way, what matters most to it, and the packets that arrived from it. A packet starts with the hash of the schema, its number and the confirmations of the latest 33 packets of the other side, and an object in it is its whole state, its changes since a confirmed state or its removal.
class StateLink final {
  public:
    // What the links of one replicator share, which outlives them.
    struct Context {
        std::span<const StateLayout> layouts;
        const StateObjects& objects;
        std::uint32_t schemaHash = 0;
        std::optional<std::uint32_t> localPlayer;
        bool authority = false;
        std::size_t packetSize = 0;
        std::size_t maxObjects = 0;
    };

    enum class EntryKind : std::uint8_t { Changes, Whole, Removal };

    // One object of a packet that arrived, whose values sit in the words of the packet.
    struct Entry {
        EntryKind kind = EntryKind::Changes;
        std::uint32_t id = 0;
        std::size_t type = 0;
        std::size_t words = 0;
        std::optional<std::uint32_t> owner;
        std::uint8_t ownership = 0;
        bool resting = false;

        // The steps since the object left its rest, when it did since the state that the changes build on.
        std::optional<std::uint32_t> awakeFor;

        // The step of a removal, and whether the authority removed the object for every player.
        std::uint64_t removalStep = 0;
        bool destroyed = false;
    };

    // The objects of a packet that arrived whole.
    struct Received {
        std::uint64_t step = 0;
        std::vector<Entry> entries;
        std::vector<std::uint32_t> words;
    };

    StateLink(const Context& shared, std::uint32_t id, const StateReplicator::PlayerOptions& options);

    void setViewpoint(std::optional<math::Vec3> place) noexcept {
        viewpoint = place;
    }
    void setBytesPerStep(double value) noexcept;

    void setGroups(std::uint32_t value) noexcept {
        groups = value;
    }

    // Returns the next packet of the step, or no bytes once nothing more is to send.
    [[nodiscard]] std::span<const std::byte> write(std::uint64_t step);

    // Reads a packet and returns its objects, or null for one that holds none, that arrived twice or that builds on a state that this side does not have. Throws the failure `Failure::Code::BadData` for malformed bytes before it changes anything.
    [[nodiscard]] const Received* read(std::span<const std::byte> packet);

    [[nodiscard]] StateReplicator::Stats getStats() const noexcept;

    // Whether the object travels to the player since the step that was written last.
    [[nodiscard]] bool isSending(std::uint32_t object) const noexcept;

    // Whether the player confirmed the newest state of the object that this link knows of.
    [[nodiscard]] bool isConfirmed(const StateObject& object) const noexcept;

    // The most bits of a packet besides the values of one object.
    static constexpr std::size_t kOverheadBits = 230;

  private:
    static constexpr std::size_t kSentPackets = 256;
    static constexpr unsigned kConfirmedBefore = 32;

    // A packet counts as lost once one that left this many packets later arrived.
    static constexpr std::uint64_t kReorder = 3;

    // The most states sent since the confirmed one that the other side surely still has, which is a little below the shortest history. At 60 steps in a second, it lasts for a round trip of 0.9 seconds.
    static constexpr std::uint64_t kMaxUnconfirmed = 56;
    static constexpr unsigned kAwakeBits = 6;

    // The steps without a confirmation after which the player gets no state, such as while its app is halted, and the steps between the empty packets that ask it for one from then on.
    static constexpr std::uint64_t kSilentSteps = 300;
    static constexpr std::uint64_t kAskSteps = 20;
    static constexpr std::size_t kMaxReceivedWords = std::size_t{1} << 20U;
    static constexpr double kFirstRoundTrip = 16.0;
    static constexpr double kTimeoutMargin = 8.0;

    // The share that keeps an object that a player has a little beyond its radius, so an object at the edge does not come and go.
    static constexpr double kRadiusMargin = 1.1;

    // What this side knows of one object on the other side.
    struct Sending {
        std::uint32_t id = 0;
        std::uint32_t epoch = 0;
        std::uint8_t ownership = 0;

        std::uint64_t sends = 0;

        // The step of the state that left last, and its packet.
        std::uint64_t sentStep = 0;
        std::uint64_t sentPacket = 0;

        std::uint64_t confirmedVersion = 0;
        std::uint64_t confirmedSend = 0;
        std::optional<std::uint64_t> baselineStep;
        bool baselineResting = false;
        std::vector<std::uint32_t> baseline;

        double urgency = 0.0;
    };

    // An object that the other side should forget.
    struct Removal {
        std::uint32_t id = 0;
        std::uint64_t step = 0;
        bool destroyed = false;
        std::uint64_t sentPacket = 0;
    };

    // What one packet carried, which its confirmation needs.
    struct SentEntry {
        std::uint32_t id = 0;
        std::size_t slot = 0;
        std::uint32_t epoch = 0;
        std::uint64_t recordStep = 0;
        std::uint64_t version = 0;
        std::uint64_t send = 0;
        bool removal = false;
    };

    struct SentPacket {
        std::uint64_t number = 0;
        std::uint64_t step = 0;
        bool confirmed = false;
        std::vector<SentEntry> entries;
    };

    struct Candidate {
        std::size_t slot = 0;
        double urgency = 0.0;
    };

    // The confirmations at the start of a packet that arrived.
    struct Confirmation {
        std::uint64_t newest = 0;
        std::uint32_t before = 0;
    };

    void prepare(std::uint64_t step);
    void prepareObject(std::size_t slot);
    void start(Sending& sending, const StateObject& object);
    void retire(Sending& sending, bool destroyed);

    // Whether the newest state of the object is the same for this player as the other one.
    [[nodiscard]] bool isSame(const StateObject& object, std::span<const std::uint32_t> words, bool resting) const;

    // Whether the newest state is on its way already.
    [[nodiscard]] bool isWaiting(const Sending& sending, const StateObject& object) const;
    [[nodiscard]] bool isRelevant(const StateObject& object, bool had) const;
    [[nodiscard]] double getNearness(const StateObject& object) const;

    // The fields that travel to this player, and those that arrive from it.
    [[nodiscard]] StateLayout::Fields getSent(const StateObject& object, bool whole) const noexcept;

    [[nodiscard]] bool isOnItsWay(std::uint64_t packet) const noexcept;
    [[nodiscard]] bool hasRemovalToSend() const noexcept;

    // Whether the player confirmed nothing for so long that it only hears an empty packet from time to time.
    [[nodiscard]] bool isSilent() const noexcept;

    // Whether the captured step has something left to send.
    [[nodiscard]] bool hasContent() const noexcept;
    void writeHeader(bool content);
    void writeRemovals(std::size_t limit, SentPacket& packet);
    void writeObjects(std::size_t limit, SentPacket& packet);
    void writeObject(const StateObject& object, const Sending& sending);

    [[nodiscard]] std::uint64_t readNumber(std::uint32_t wire) const;
    [[nodiscard]] bool hasArrived(std::uint64_t number) const noexcept;
    void markArrived(std::uint64_t number) noexcept;
    [[nodiscard]] Confirmation readConfirmation(BitReader& reader) const;
    void confirm(const Confirmation& confirmation);
    void confirmPacket(SentPacket& packet);

    // Reads the objects of a packet, and returns whether this side has every state that they build on.
    [[nodiscard]] bool readEntries(BitReader& reader);
    void readRemoval(BitReader& reader, Entry& entry);
    void readWhole(BitReader& reader, Entry& entry, std::size_t& created);
    [[nodiscard]] bool readChanges(BitReader& reader, Entry& entry);

    // Adds the words of an entry to the packet, which hold its baseline, and then keeps the entry or drops it with its words.
    [[nodiscard]] std::span<std::uint32_t> addWords(Entry& entry, std::span<const std::uint32_t> baseline);
    void keep(const Entry& entry, bool counts);
    [[nodiscard]] bool isFromOwner(const StateObject* object) const noexcept;

    Context context;
    std::uint32_t player;
    std::uint32_t groups;
    double bytesPerStep;
    std::optional<math::Vec3> viewpoint;

    // The writing side.
    std::vector<Sending> sendings;
    std::vector<Removal> removals;

    // The objects that the player had from an earlier authority in ascending order, and whether it still has to hear which of them it no longer has.
    std::vector<std::uint32_t> held;
    bool greeting = false;
    std::vector<Candidate> candidates;
    std::size_t nextCandidate = 0;
    std::optional<std::uint64_t> currentStep;
    double credit = 0.0;
    std::uint32_t epochs = 0;
    std::array<SentPacket, kSentPackets> sentPackets;
    std::uint64_t sentNumber = 0;
    std::uint64_t confirmedNumber = 0;

    // The step of the first packet that left since the last confirmation.
    std::optional<std::uint64_t> unansweredStep;
    double roundTrip = kFirstRoundTrip;
    BitWriter writer;

    // The reading side.
    std::uint64_t arrivedNumber = 0;
    std::uint32_t arrivedBefore = 0;
    bool confirmationDue = false;
    Received received;

    StateReplicator::Stats stats;
};

} // namespace haylen::net
