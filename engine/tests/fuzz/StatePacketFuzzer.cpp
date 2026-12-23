#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/net/StateReplicator.hpp"

namespace haylen::net {

// Reads the packets that a fuzzer makes, the way a player reads what the authority of a match sends and the authority what any player sends.
class StatePacketFuzzer final {
  public:
    using Kind = StateSchema::FieldKind;

    StatePacketFuzzer() : authority({.schema = makeSchema(), .authority = true}), player({.schema = makeSchema(), .localPlayer = 2}) {
        authority.addPlayer(2);
        player.addPlayer(1);
        static_cast<void>(authority.addObject(0, {.owner = 2}));
        static_cast<void>(authority.addObject(0));
        advance();
    }

    // Each packet of the input starts with a byte that tells its size and the side that reads it, and the hash of the schema goes in front, which every packet of the match carries.
    void run(std::span<const std::byte> bytes) {
        const std::uint32_t hash = authority.getSchema().getHash();
        while (!bytes.empty()) {
            const auto head = static_cast<std::uint8_t>(bytes.front());
            bytes = bytes.subspan(1);
            const std::size_t size = std::min<std::size_t>(head >> 1U, bytes.size());
            std::vector<std::byte> packet{static_cast<std::byte>(hash & 0xFFU), static_cast<std::byte>((hash >> 8U) & 0xFFU)};
            packet.insert(packet.end(), bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size));
            bytes = bytes.subspan(size);
            if ((head & 1U) != 0) {
                read(player, 1, packet);
            } else {
                read(authority, 2, packet);
            }

            advance();
        }
    }

  private:
    static StateSchema makeSchema() {
        StateSchema schema;
        schema.add({.name = "unit", .fields = {{.name = "position", .kind = Kind::Vec3, .min = -100.0, .max = 100.0, .precision = 0.01, .interpolate = true}, {.name = "rotation", .kind = Kind::Quat, .interpolate = true}, {.name = "title", .kind = Kind::String, .maxSize = 8}, {.name = "speed", .writer = StateSchema::Writer::Owner, .interpolate = true}, {.name = "ammunition", .kind = Kind::Integer, .audience = StateSchema::Audience::Owner, .notify = true}}, .position = "position"});
        return schema;
    }

    // A refused packet changes nothing, and no player adds or removes an object of the authority.
    void read(StateReplicator& reader, std::uint32_t from, std::span<const std::byte> packet) {
        const std::size_t before = reader.getObjects().size();
        try {
            reader.read(from, packet);
        } catch (const core::ContractError&) {
            if (reader.getObjects().size() != before) {
                std::abort();
            }
        }

        if (authority.getObjects().size() != 2) {
            std::abort();
        }
    }

    // Whatever arrived, both sides show the state, capture the next step and write their packets.
    void advance() {
        ++step;
        for (StateReplicator* side : {&authority, &player}) {
            side->update(static_cast<double>(step) - 0.5);
            side->capture(step);
            const std::uint32_t other = side == &authority ? 2 : 1;
            while (!side->write(other).empty()) {}
        }
    }

    StateReplicator authority;
    StateReplicator player;
    std::uint64_t step = 0;
};

} // namespace haylen::net

// The entry point libFuzzer calls with each input it generates.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    haylen::net::StatePacketFuzzer fuzzer;
    fuzzer.run(std::as_bytes(std::span(data, size)));
    return 0;
}
