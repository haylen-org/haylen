#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"

namespace haylen::core {

// The parts of the state of a simulation, such as a physics world or the state of a game, which a network model, a replay or a tool saves at every step, takes back to a step it saved and compares between machines by the hash of each part. Whoever runs the simulation names the steps, and each part keeps its own states by their numbers. While the steps after a restore play again, the snapshots are resimulating, so the effects that cannot be taken back, such as sounds, do not repeat. Each engine has one, which `haylen.core.Snapshots` serves to plugins, and an app that runs one more simulation, such as each player of a match that plays inside it, makes another one for it.
class Snapshots final {
  public:
    // The steps that the snapshots keep at once, so a model that never discards the steps that every player confirmed fails with a sentence instead of growing without a bound.
    static constexpr std::size_t kMaxSteps = 1024;

    // The hash of one part in a step.
    struct PartHash {
        std::string name;
        std::uint64_t hash = 0;
    };

    // A part whose hash differs between two machines in a step, with the hash of each side, or none for a side that has no part of the name.
    struct Difference {
        std::string name;
        std::optional<std::uint64_t> local;
        std::optional<std::uint64_t> remote;
    };

    // The report of a desync: the step and every part that differs in it.
    struct Desync {
        std::uint64_t step = 0;
        std::vector<Difference> parts;
    };

    // The snapshots started or stopped playing steps again, which the plugins of effects follow, such as the audio, which holds the plays of sounds meanwhile.
    struct ResimulationChanged {
        bool resimulating = false;
        bool simulating = false;

        static void describe(TypeBuilder<ResimulationChanged>& type) {
            type.name("ResimulationChanged").category(TypeDescriptor::Category::Event).field<&ResimulationChanged::resimulating>("resimulating");
        }
    };

    // The snapshots publish `ResimulationChanged` on the event bus, whose type the engine registers.
    explicit Snapshots(EventBus& bus) noexcept : events(bus) {}

    Snapshots(const Snapshots&) = delete;
    Snapshots& operator=(const Snapshots&) = delete;

    // Adds a part under a name that no other part holds, which the owner removes when it ends. Throws `ContractError` with `HAYLEN_RESULT_INVALID` for an empty name, a name that another part holds or a part without its object.
    Connection add(std::string_view name, SnapshotPartClient part, Lifetime owner = {});

    // Makes room for the records of the steps, so saving that many allocates none.
    void reserve(std::size_t steps) {
        records.reserve(steps);
    }

    // Saves every part as the state of a step, in place of what the snapshots kept for the same step, and returns the hash of the whole state.
    std::uint64_t save(std::uint64_t step);

    // Takes every part back to the state that it saved for a step. Throws `ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a step that the snapshots do not keep and with `HAYLEN_RESULT_INVALID` while a part that was added after the step holds no state of it.
    void restore(std::uint64_t step);

    // Forgets the states of the steps before one, in the snapshots and in every part.
    void discard(std::uint64_t before);

    // Removes every part and forgets every step, such as at the end of a simulation. Throws `std::logic_error` when a part calls it while the snapshots run over their parts.
    void clear();

    [[nodiscard]] bool hasStep(std::uint64_t step) const noexcept;

    // Returns the hash of the whole state of a step, which joins the hashes of the parts in the order of their names. Throws `ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a step that the snapshots do not keep.
    [[nodiscard]] std::uint64_t getHash(std::uint64_t step) const;

    // Returns the hash of every part in a step, in the order of their names. Throws `ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a step that the snapshots do not keep.
    [[nodiscard]] std::span<const PartHash> getHashes(std::uint64_t step) const;

    // Compares the hashes of the parts in a step with the ones that another machine saved for it, and returns the report of the parts that differ, or nothing when every part agrees.
    [[nodiscard]] std::optional<Desync> compare(std::uint64_t step, std::span<const PartHash> remote) const;

    // Marks whether the steps that run now play again steps that already ran once, from a restore until the simulation caught up, and publishes `ResimulationChanged` when the mark changes.
    void setResimulating(bool value);
    [[nodiscard]] bool isResimulating() const noexcept {
        return resimulating;
    }

    // Marks whether the code that runs now is a step of the simulation, from its start to its end, so the checks of development tell where that code reads what differs between machines, such as the clock of the system.
    void setSimulating(bool value) noexcept {
        simulating = value;
    }
    [[nodiscard]] bool isSimulating() const noexcept {
        return simulating;
    }

    // The parts that are added now.
    [[nodiscard]] std::size_t size();

  private:
    struct Entry final : Connection::Link {
        std::string name;
        SnapshotPartClient part;
        Lifetime owner;
        std::uint64_t id = 0;
        bool removed = false;

        void disconnect() override {
            removed = true;
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return !isEnded();
        }
        void setBlocked(bool) override {}
        [[nodiscard]] bool isBlocked() const noexcept override {
            return false;
        }
        [[nodiscard]] bool isEnded() const noexcept {
            return removed || owner.isEnded();
        }
    };

    // What the snapshots saved for one step: the hash of each part in the order of their names with the id of the entry that saved it.
    struct Record {
        std::uint64_t step = 0;
        std::uint64_t hash = 0;
        std::vector<PartHash> hashes;
        std::vector<std::uint64_t> ids;
        bool used = false;
    };

    // Whether a part that came later holds the name of the part, whose owner retires, and stands right before it.
    [[nodiscard]] bool isReplaced(std::size_t index) const noexcept;

    [[nodiscard]] static std::uint64_t join(std::span<const PartHash> hashes) noexcept;

    [[nodiscard]] const Record* find(std::uint64_t step) const noexcept;
    [[nodiscard]] const Record& require(std::uint64_t step) const;
    [[nodiscard]] Record& take(std::uint64_t step);

    // Drops the entries that were removed or whose owners ended, and copies the others into the list that a pass visits, so a part that adds or removes parts while it runs changes nothing that the pass reads.
    void collect();

    // Marks a pass of the snapshots over their parts, which refuses another pass that a part starts while it runs.
    class Pass final {
      public:
        explicit Pass(Snapshots& owner);
        ~Pass();

        Pass(const Pass&) = delete;
        Pass& operator=(const Pass&) = delete;

      private:
        Snapshots& snapshots;
    };

    EventBus& events;
    std::vector<std::shared_ptr<Entry>> entries;
    std::vector<std::shared_ptr<Entry>> visiting;
    std::vector<Record> records;
    std::uint64_t nextId = 1;
    bool resimulating = false;
    bool simulating = false;
    bool passing = false;
};

} // namespace haylen::core
