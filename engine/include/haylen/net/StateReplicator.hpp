#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/net/StateSchema.hpp"

namespace haylen::net {

class StateLayout;
class StateLink;
class StateObjects;
struct StateObject;

// Shares the state of the objects of a match from the authority, such as the server or the host, to every player over unreliable packets. The authority adds the objects and captures their fields once for each step, and `write` packs what changed for one player: each object as the difference to the last state that the player confirmed, the most urgent objects first, only the objects near the viewpoint of the player and in its groups, and within its bandwidth. A lost packet needs no repeat of its own, since the next one carries the newest state, and a player that confirms nothing for some seconds of steps, such as one whose app is halted, gets no state until it confirms again. A player reads the packets, shows the objects at a time between two steps, and sends the fields that it writes as the owner of an object the same way. Every packet that arrives must reach `read`, and every packet that `write` returns must be sent, in any order and with any loss. Once the buffers have grown, a step allocates nothing, besides the texts of strings.
class StateReplicator final {
  public:
    static constexpr std::size_t kMinHistory = 64;
    static constexpr std::size_t kMaxHistory = 1024;
    static constexpr std::size_t kMaxPacketSize = 65535;
    static constexpr std::size_t kMaxObjects = 65536;

    enum class EventKind : std::uint8_t {
        // An object appeared, whose fields hold their first values.
        Created,
        // An object left, whose fields keep their last values until the next update.
        Removed,
        // The owner of an object that shows changed.
        OwnerChanged,
        // A field that notifies its changes shows another value.
        Changed,
    };

    struct Event {
        EventKind kind = EventKind::Created;
        std::uint32_t object = 0;

        // The index of the field that changed.
        std::size_t field = 0;

        // Whether the authority removed the object that left, rather than the object leaving the radius or the groups of this player.
        bool destroyed = false;
    };

    struct Options {
        StateSchema schema{};

        // Whether this replicator adds the objects and decides their state.
        bool authority = false;

        // The player of this replicator, as its peer numbers it, or nothing for a server without a player.
        std::optional<std::uint32_t> localPlayer{};

        // The most bytes of a packet, which must fit in one unreliable message of the peer. The default fits every peer of the engine, a lobby among them, with room for what the app puts in front.
        std::size_t packetSize = 1000;

        // The states of each object that the replicator keeps, which bounds how far back `getValueAt` reaches.
        std::size_t history = 64;

        // The most steps that a moving value goes on past the newest state that arrived, before it waits for the next one.
        double extrapolation = 6.0;

        // The most objects at once.
        std::size_t maxObjects = 16384;
    };

    struct ObjectOptions {
        std::optional<std::uint32_t> owner{};

        // The groups of players that receive the object, one for each bit, or 0 for every player.
        std::uint32_t groups = 0;

        // The priority and the radius of the object, or those of its type.
        std::optional<double> priority{};
        std::optional<double> radius{};
    };

    struct PlayerOptions {
        // The groups that the player is in, one for each bit.
        std::uint32_t groups = 0;

        // The bytes that the packets to the player take in a step on average, or 0 for no bound.
        double bytesPerStep = 0.0;

        // The objects that the player shows already, which it had from an earlier authority. It hears which of them it no longer has.
        std::vector<std::uint32_t> objects{};
    };

    struct Stats {
        std::uint64_t sentBytes = 0;
        std::uint64_t receivedBytes = 0;
        std::uint64_t sentPackets = 0;
        std::uint64_t receivedPackets = 0;

        // The packets that arrived and could not apply because they build on a state that this player no longer has, which their sender repeats.
        std::uint64_t rejectedPackets = 0;

        // The states of objects that travelled, and the objects whose change waits for the next step.
        std::uint64_t sentObjects = 0;
        std::uint64_t receivedObjects = 0;
        std::size_t waitingObjects = 0;

        // The steps between a packet and its confirmation, smoothed.
        double roundTripSteps = 0.0;
    };

    // What holds the fields of an object in the app, such as a node or a table, which the replicator reads when it captures a step and writes when it shows one, so no call for each object is needed.
    class Subject {
      public:
        Subject() = default;
        virtual ~Subject() = default;
        Subject(const Subject&) = delete;
        Subject& operator=(const Subject&) = delete;
        Subject(Subject&&) = delete;
        Subject& operator=(Subject&&) = delete;

        // Reads and writes the field with the index in its type, and calls nothing of the replicator meanwhile. A subject that lost what it holds, such as a destroyed node, throws.
        [[nodiscard]] virtual core::Variant read(std::size_t field) = 0;
        virtual void write(std::size_t field, const core::Variant& value) = 0;
    };

    // Throws `std::invalid_argument` for options out of their ranges, a schema without a type and a type whose whole state does not fit in a packet.
    explicit StateReplicator(Options value);
    ~StateReplicator();

    StateReplicator(StateReplicator&& other) noexcept;
    StateReplicator& operator=(StateReplicator&& other) noexcept;
    StateReplicator(const StateReplicator&) = delete;
    StateReplicator& operator=(const StateReplicator&) = delete;

    [[nodiscard]] const StateSchema& getSchema() const noexcept;
    [[nodiscard]] bool isAuthority() const noexcept;

    // Adds a player that packets travel to and from. The authority adds every other player, one that joins in the middle of a match included, which then receives every object, and any other player adds the authority alone. A player that leaves gives up the objects that it owned.
    void addPlayer(std::uint32_t player);
    void addPlayer(std::uint32_t player, const PlayerOptions& settings);
    void removePlayer(std::uint32_t player);
    [[nodiscard]] bool hasPlayer(std::uint32_t player) const noexcept;

    // Goes on with another authority after the one of this player left the match, and fills the events as an update does. When the player with the ID is this one, it becomes the authority: it decides the newest state that arrived, with the same objects, identifiers, owners and subjects, while the objects of the authority that left have no owner, and their groups, priorities and radii are those of a new object. Otherwise this player follows the other one, which adds it with the objects that it shows, and keeps showing what it has until the new state arrives. Throws `std::logic_error` when this player is the authority.
    void changeAuthority(std::uint32_t player);

    // Moves the place from which the distances of a player to the objects count. A player without one receives the objects at any distance.
    void setViewpoint(std::uint32_t player, std::optional<math::Vec3> place);
    void setPlayerGroups(std::uint32_t player, std::uint32_t groups);

    // Changes the bytes that the packets to a player take in a step on average, such as after its connection got slower, or takes the bound away with 0.
    void setBytesPerStep(std::uint32_t player, double bytes);
    [[nodiscard]] Stats getStats(std::uint32_t player) const;

    // Adds and removes objects, which only the authority does. The identifier of an object is the same for every player and never comes back.
    std::uint32_t addObject(std::size_t type);
    std::uint32_t addObject(std::size_t type, const ObjectOptions& settings);
    void removeObject(std::uint32_t object);

    // Gives the object to another player or takes it back, which only the authority does.
    void setOwner(std::uint32_t object, std::optional<std::uint32_t> player);
    void setGroups(std::uint32_t object, std::uint32_t groups);

    [[nodiscard]] bool hasObject(std::uint32_t object) const noexcept;

    // Whether the object travels to the player as of the step that was written last to it, by the groups, the viewpoint and the owner of that step, such as before a message about the object leaves. Throws `std::invalid_argument` for an object or a player that the replicator does not have.
    [[nodiscard]] bool isRelevant(std::uint32_t object, std::uint32_t player) const;

    // Whether the player confirmed the state of the object as of the step that was written last to it, so what it holds is what the object is now, such as for a player that predicts the object and corrects itself. Throws `std::invalid_argument` for an object or a player that the replicator does not have.
    [[nodiscard]] bool isConfirmed(std::uint32_t object, std::uint32_t player) const;

    // The objects of the authority, or the ones that this player shows.
    [[nodiscard]] std::vector<std::uint32_t> getObjects() const;
    [[nodiscard]] std::size_t getType(std::uint32_t object) const;
    [[nodiscard]] std::optional<std::uint32_t> getOwner(std::uint32_t object) const;

    // Whether this player writes the field: the authority writes the fields of the authority and those of objects without another owner, and an owner writes its own.
    [[nodiscard]] bool isWritable(std::uint32_t object, std::size_t field) const;

    // Writes a field that this player writes, rounded to its precision as every player reads it.
    void setValue(std::uint32_t object, std::size_t field, const core::Variant& value);

    // Returns the value that this player writes, or the one that the last update shows.
    [[nodiscard]] core::Variant getValue(std::uint32_t object, std::size_t field) const;

    // Returns the newest value that arrived, before the time that the updates show, with the step of the newest state from `getNewestStep`, from which a model that predicts starts.
    [[nodiscard]] core::Variant getNewestValue(std::uint32_t object, std::size_t field) const;
    [[nodiscard]] std::optional<std::uint64_t> getNewestStep(std::uint32_t object) const;

    // Returns the value of a time in the past, such as the place of a target when another player saw it, from the captured states of the authority or the received ones of a player, and the oldest one that the history holds for a time before it.
    [[nodiscard]] core::Variant getValueAt(std::uint32_t object, std::size_t field, double step) const;

    // Lets a subject hold some fields of the object, which leave the subject that held them before.
    void bind(std::uint32_t object, std::unique_ptr<Subject> subject, std::span<const std::size_t> fields);

    // Binds the fields to the properties with their names of an object of a registered type, which the replicator keeps. Throws `std::invalid_argument` for a field without a property of its kind.
    void bind(std::uint32_t object, const core::TypeDescriptor& type, std::shared_ptr<void> target, std::span<const std::size_t> fields);

    // Whether a property of the type with the name of the field holds its values and can be written.
    [[nodiscard]] static bool canHold(const core::TypeDescriptor& type, const StateSchema::Field& field) noexcept;

    // Lets go of every subject of the object.
    void unbind(std::uint32_t object);

    // Captures the state of a step, which every player does once for each step before it writes the packets. Throws `std::invalid_argument` for a step that does not come after the last one.
    void capture(std::uint64_t step);

    // Returns the next packet of the captured step for a player, valid until the next call, or no bytes once nothing more is to send in this step.
    [[nodiscard]] std::span<const std::byte> write(std::uint32_t player);

    // Takes a packet of a player. Throws the failure `Failure::Code::BadData` for bytes that no replicator of the same schema wrote, after which nothing changed.
    void read(std::uint32_t player, std::span<const std::byte> packet);

    // Shows the state of a time in steps, usually some steps before the newest one so the next one already arrived, and fills the events of what changed since the last update.
    void update(double step);

    // The events of the last update, valid until the next one.
    [[nodiscard]] std::span<const Event> getEvents() const noexcept {
        return events;
    }

  private:
    // Reads and writes the properties of an object of a registered type.
    class PropertySubject;

    struct Player {
        std::uint32_t id = 0;
        std::unique_ptr<StateLink> link;
    };

    void validate() const;
    static void checkBytesPerStep(double bytes);
    void requireAuthority() const;
    [[nodiscard]] StateLink& getLink(std::uint32_t player) const;
    [[nodiscard]] StateObject& getObject(std::uint32_t object) const;
    void checkField(const StateObject& object, std::size_t field) const;

    // The fields of the object that this player writes, as a set of bits.
    [[nodiscard]] std::uint64_t getWritten(const StateObject& object) const noexcept;

    void captureObject(StateObject& object, std::uint64_t step);
    void readSubjects(StateObject& object);

    static void giveObject(StateObject& object, std::optional<std::uint32_t> player);

    // Destroys the objects whose removal the last events told.
    void removeLeft();

    // Moves an object to the authority that follows, and takes over what the earlier one decided when that is this player.
    void inherit(StateObject& object, bool local);
    void takeOver(StateObject& object, std::optional<std::uint32_t> earlier);

    // The fields that the earlier authority or another owner wrote, as a set of bits.
    [[nodiscard]] std::uint64_t getTaken(const StateObject& object) const noexcept;

    // Whether an update shows what the last one showed, which it remembers for the next.
    [[nodiscard]] static bool isSettled(StateObject& object, std::uint64_t step, bool settled);
    void updateOwned(StateObject& object);
    void updateShown(StateObject& object);
    void notifyChanges(StateObject& object, std::span<const std::uint32_t> held, std::uint64_t fields);
    void writeSubjects(StateObject& object, std::uint64_t fields);

    Options options;
    std::vector<StateLayout> layouts;
    std::unique_ptr<StateObjects> objects;
    std::vector<Player> players;
    std::vector<Event> events;

    // The objects whose removal the last update showed.
    std::vector<std::uint32_t> left;
    std::uint32_t nextObject = 1;
    std::optional<std::uint64_t> capturedStep;
    double viewStep = 0.0;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::StateReplicator::EventKind> : EnumTable<haylen::net::StateReplicator::EventKind> {
    static constexpr std::array<Entry, 4> kNames{{{"created", Value::Created}, {"removed", Value::Removed}, {"ownerChanged", Value::OwnerChanged}, {"changed", Value::Changed}}};
};

} // namespace haylen::core
