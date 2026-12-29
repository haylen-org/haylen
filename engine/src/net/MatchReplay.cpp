#include "haylen/net/MatchReplay.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>
#include <utility>

#include "haylen/core/ByteReader.hpp"
#include "haylen/net/Failure.hpp"
#include "net/MatchRecorder.hpp"
#include "net/ReplayPeer.hpp"

namespace haylen::net {

std::shared_ptr<MatchReplay> MatchReplay::create(std::vector<std::byte> recording) {
    return std::shared_ptr<MatchReplay>(new MatchReplay(std::move(recording)));
}

MatchReplay::MatchReplay(std::vector<std::byte> recording) : bytes(std::move(recording)) {
    try {
        read();
    } catch (const std::invalid_argument&) {
        refuse();
    }
}

MatchReplay::~MatchReplay() = default;

void MatchReplay::refuse() {
    throw Failure::makeError(Failure::Code::BadData, "These bytes are no recording of a match, or they are damaged. Play the bytes that \"stopRecording\" of a peer returned.");
}

// Every record is checked before the first one plays, so a damaged recording never stops in the middle of a match. A message comes only from a player that joined.
void MatchReplay::read() {
    core::ByteReader reader(bytes);
    const std::span<const std::byte> mark = reader.readBytes(MatchRecorder::kMark.size());
    if (!std::ranges::equal(mark, std::as_bytes(std::span(MatchRecorder::kMark)))) {
        refuse();
    }

    if (reader.readInteger<std::uint8_t>() != MatchRecorder::kVersion) {
        throw Failure::makeError(Failure::Code::VersionMismatch, "Another version of Haylen made this recording of a match. Play it with the version that made it.");
    }

    // clang-format off
    const auto readPlayer = [&reader] {
        const std::uint64_t player = reader.readVarint();
        if (player > std::numeric_limits<std::uint32_t>::max()) {
            refuse();
        }

        return static_cast<std::uint32_t>(player);
    };
    // clang-format on

    const auto readRole = reader.readInteger<std::uint8_t>();
    if (readRole >= core::EnumNames<Peer::Role>::kNames.size()) {
        refuse();
    }

    role = static_cast<Peer::Role>(readRole);
    localPlayer = readPlayer();
    maxReliableSize = reader.readVarint();
    maxUnreliableSize = reader.readVarint();

    constexpr auto kMost = static_cast<std::uint64_t>(kMaxLength * 1000000.0);
    std::set<std::uint32_t> joined;
    std::uint64_t moment = 0;
    while (true) {
        const auto record = static_cast<MatchRecorder::Record>(reader.readInteger<std::uint8_t>());
        const std::uint64_t passed = reader.readVarint();
        if (passed > kMost - moment) {
            refuse();
        }

        moment += passed;
        Entry entry{.time = static_cast<double>(moment) / 1000000.0};
        if (record == MatchRecorder::Record::End) {
            duration = entry.time;
            break;
        }

        if (record == MatchRecorder::Record::Joined || record == MatchRecorder::Record::Left) {
            entry.player = readPlayer();
            entry.kind = record == MatchRecorder::Record::Joined ? Peer::EventKind::Joined : Peer::EventKind::Left;
            const bool changed = entry.kind == Peer::EventKind::Joined ? joined.insert(entry.player).second : joined.erase(entry.player) > 0;
            if (!changed) {
                refuse();
            }
        } else if (record == MatchRecorder::Record::Received || record == MatchRecorder::Record::Sent) {
            const auto channel = reader.readInteger<std::uint8_t>();
            entry.player = readPlayer();
            entry.sent = record == MatchRecorder::Record::Sent;
            const std::uint64_t size = reader.readVarint();
            if (channel >= core::EnumNames<Peer::Channel>::kNames.size() || size > reader.getRemaining() || (!entry.sent && !joined.contains(entry.player))) {
                refuse();
            }

            entry.channel = static_cast<Peer::Channel>(channel);
            entry.offset = reader.getPosition();
            entry.size = static_cast<std::size_t>(size);
            reader.skip(entry.size);
        } else {
            refuse();
        }

        entries.push_back(entry);
    }

    if (reader.getRemaining() > 0) {
        refuse();
    }
}

Peer MatchReplay::addPeer() {
    if (peer) {
        throw std::logic_error("A replay holds one peer. Close it before another one plays.");
    }

    time = 0.0;
    played = 0;
    readSent = 0;
    peer = std::make_unique<ReplayPeer>(shared_from_this());
    return Peer(peer->getClient());
}

void MatchReplay::advance(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        throw std::invalid_argument("A replay advances by a finite step of 0 seconds or more.");
    }

    if (!peer) {
        throw std::logic_error("A replay plays through its peer. Add the peer before the replay advances.");
    }

    time = std::min(time + seconds, duration);
    while (played < entries.size() && entries[played].time <= time) {
        const Entry& entry = entries[played];
        if (!entry.sent) {
            peer->hear(entry.kind, entry.player, entry.channel, getData(entry));
        }

        ++played;
    }
}

void MatchReplay::receiveSent(core::FunctionRef<void(const Sent& message)> visitor) {
    while (readSent < played) {
        const Entry& entry = entries[readSent];
        ++readSent;
        if (entry.sent) {
            visitor(Sent{.player = entry.player, .channel = entry.channel, .data = getData(entry)});
        }
    }
}

std::span<const std::byte> MatchReplay::getData(const Entry& entry) const noexcept {
    return std::span(bytes).subspan(entry.offset, entry.size);
}

} // namespace haylen::net
