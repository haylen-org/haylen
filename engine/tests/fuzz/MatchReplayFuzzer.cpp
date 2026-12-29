#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/net/MatchReplay.hpp"
#include "haylen/net/Peer.hpp"

// The entry point libFuzzer calls with each input it generates, which must either play to its end as the recording of a match or fail as bytes that are no recording.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::span<const std::byte> bytes = std::as_bytes(std::span(data, size));
    try {
        const std::shared_ptr<haylen::net::MatchReplay> replay = haylen::net::MatchReplay::create({bytes.begin(), bytes.end()});
        const haylen::net::Peer peer = replay->addPeer();
        replay->advance(replay->getDuration());
        peer.receive([](const haylen::net::Peer::Event&) {});
        replay->receiveSent([](const haylen::net::MatchReplay::Sent&) {});
    } catch (const haylen::core::ContractError&) {}
    return 0;
}
