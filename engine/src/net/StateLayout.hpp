#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/net/StateSchema.hpp"
#include "net/BitReader.hpp"
#include "net/BitWriter.hpp"
#include "net/StateField.hpp"

namespace haylen::net {

// The place of every field of a type in the block of words that holds the values of one object, and the groups of its fields as sets of bits.
class StateLayout final {
  public:
    // A set of fields, with one bit for each field from the lowest bit up.
    using Fields = std::uint64_t;

    explicit StateLayout(const StateSchema::Type& type);

    [[nodiscard]] const StateSchema::Type& getType() const noexcept {
        return definition;
    }
    [[nodiscard]] std::size_t getFieldCount() const noexcept {
        return fields.size();
    }
    [[nodiscard]] const StateField& getField(std::size_t field) const noexcept {
        return fields[field];
    }
    [[nodiscard]] std::size_t getWordCount() const noexcept {
        return initial.size();
    }
    [[nodiscard]] std::span<const std::uint32_t> getInitial() const noexcept {
        return initial;
    }

    [[nodiscard]] std::span<const std::uint32_t> select(std::span<const std::uint32_t> words, std::size_t field) const noexcept {
        return words.subspan(offsets[field], fields[field].getWordCount());
    }
    [[nodiscard]] std::span<std::uint32_t> select(std::span<std::uint32_t> words, std::size_t field) const noexcept {
        return words.subspan(offsets[field], fields[field].getWordCount());
    }

    [[nodiscard]] static constexpr bool holds(Fields set, std::size_t field) noexcept {
        return ((set >> field) & 1U) != 0;
    }

    [[nodiscard]] Fields getAll() const noexcept {
        return all;
    }

    // The fields that the owner of an object writes.
    [[nodiscard]] Fields getOwnerWritten() const noexcept {
        return ownerWritten;
    }
    [[nodiscard]] Fields getInterpolated() const noexcept {
        return interpolated;
    }
    [[nodiscard]] Fields getNotified() const noexcept {
        return notified;
    }

    // The fields that the authority sends to the owner of an object or to another player, where only a whole state holds the fields that the owner itself writes.
    [[nodiscard]] Fields getSent(bool owner, bool whole) const noexcept;

    // Whether the changes of an object that travel to its owner hold other fields than those to another player.
    [[nodiscard]] bool hasOwnerView() const noexcept {
        return getSent(true, false) != getSent(false, false);
    }

    // The place of the object by its position field, or nothing for a type without one.
    [[nodiscard]] std::optional<math::Vec3> getPlace(std::span<const std::uint32_t> words) const;

    [[nodiscard]] bool isDifferent(std::span<const std::uint32_t> words, std::span<const std::uint32_t> baseline, Fields set) const noexcept;

    // The most bits that `encode` writes.
    [[nodiscard]] std::size_t getMaxBits() const noexcept;

    // Writes one bit for each field of the set that tells whether it changed since the baseline, with its change.
    void encode(BitWriter& writer, std::span<const std::uint32_t> words, std::span<const std::uint32_t> baseline, Fields set) const;

    // Reads the changes that `encode` wrote into words that hold the baseline already.
    void decode(BitReader& reader, std::span<const std::uint32_t> baseline, std::span<std::uint32_t> words, Fields set, bool known) const;

  private:
    StateSchema::Type definition;
    std::vector<StateField> fields;
    std::vector<std::size_t> offsets;
    std::vector<std::uint32_t> initial;
    std::optional<std::size_t> position;
    Fields all = 0;
    Fields ownerWritten = 0;
    Fields ownerOnly = 0;
    Fields othersOnly = 0;
    Fields interpolated = 0;
    Fields notified = 0;
};

} // namespace haylen::net
