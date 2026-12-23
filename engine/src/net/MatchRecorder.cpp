#include "net/MatchRecorder.hpp"

#include <algorithm>

#include "haylen/core/Log.hpp"

namespace haylen::net {

void MatchRecorder::addEvent(double time, const Peer::Event& event) {
    if (event.kind == Peer::EventKind::Received) {
        if (begin(Record::Received, time, event.data.size())) {
            writer.writeInteger(static_cast<std::uint8_t>(event.channel));
            writer.writeVarint(event.player);
            writer.writeVarint(event.data.size());
            writer.writeBytes(event.data);
        }
    } else if (begin(event.kind == Peer::EventKind::Joined ? Record::Joined : Record::Left, time, 0)) {
        writer.writeVarint(event.player);
    }
}

void MatchRecorder::addSent(double time, std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) {
    if (begin(Record::Sent, time, data.size())) {
        writer.writeInteger(static_cast<std::uint8_t>(channel));
        writer.writeVarint(player);
        writer.writeVarint(data.size());
        writer.writeBytes(data);
    }
}

bool MatchRecorder::begin(Record record, double time, std::size_t size) {
    if (full) {
        return false;
    }

    if (record != Record::End && kMaxHead + writer.size() + size + 2 * kMaxRecordHead > maxBytes) {
        full = true;
        core::Log::warning("The recording of the match reached its {} bytes and ends there. Give it a larger bound to record longer.", maxBytes);
        return false;
    }

    const auto now = static_cast<std::uint64_t>(std::max(0.0, (time - startTime) * 1000000.0));
    const std::uint64_t moment = std::max(now, lastTime);
    writer.writeInteger(static_cast<std::uint8_t>(record));
    writer.writeVarint(moment - lastTime);
    lastTime = moment;
    return true;
}

// A full recording ends at its last record, since nothing tells what followed.
std::vector<std::byte> MatchRecorder::finish(double time, const Head& head) {
    const double end = full ? startTime + static_cast<double>(lastTime) / 1000000.0 : time;
    full = false;
    static_cast<void>(begin(Record::End, end, 0));
    core::ByteWriter recording;
    recording.writeBytes(std::as_bytes(std::span(kMark)));
    recording.writeInteger(kVersion);
    recording.writeInteger(static_cast<std::uint8_t>(head.role));
    recording.writeVarint(head.localPlayer);
    recording.writeVarint(head.maxReliableSize);
    recording.writeVarint(head.maxUnreliableSize);
    recording.writeBytes(writer.getBytes());
    const std::span<const std::byte> bytes = recording.getBytes();
    return {bytes.begin(), bytes.end()};
}

} // namespace haylen::net
