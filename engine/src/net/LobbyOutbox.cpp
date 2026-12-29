#include "net/LobbyOutbox.hpp"

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/net/Failure.hpp"

namespace haylen::net {

// Every lobby of a server tells the same rate, so only the first one starts the count.
void LobbyOutbox::setRate(double bytesPerSecond, double now) {
    if (!rated) {
        rated = true;
        rate = RateLimit(bytesPerSecond, now);
    }
}

void LobbyOutbox::sendRequest(std::span<const std::byte> bytes) {
    sendReliable(Peer::Channel::ReliableOrdered, 0.0, bytes);
}

void LobbyOutbox::sendCarried(Peer::Channel channel, std::span<const std::byte> bytes) {
    const auto cost = static_cast<double>(bytes.size());
    if (channel != Peer::Channel::Unreliable) {
        sendReliable(channel, cost, bytes);
        return;
    }

    if (waiting.empty()) {
        static_cast<void>(write(channel, cost, bytes));
    }
}

void LobbyOutbox::sendReliable(Peer::Channel channel, double cost, std::span<const std::byte> bytes) {
    if (closed || (waiting.empty() && write(channel, cost, bytes))) {
        return;
    }

    waiting.push_back({.channel = channel, .cost = cost, .bytes = {bytes.begin(), bytes.end()}});
    waitingBytes += bytes.size();
}

void LobbyOutbox::open(Peer& value, std::uint32_t player, std::span<const std::byte> greeting) {
    peer = &value;
    server = player;
    waiting.push_front({.channel = Peer::Channel::ReliableOrdered, .cost = 0.0, .bytes = {greeting.begin(), greeting.end()}});
    waitingBytes += greeting.size();
}

void LobbyOutbox::suspend() noexcept {
    peer = nullptr;
    waiting.clear();
    waitingBytes = 0;
}

void LobbyOutbox::close() noexcept {
    closed = true;
    suspend();
}

void LobbyOutbox::flush(double now) {
    time = now;
    while (!waiting.empty() && write(waiting.front().channel, waiting.front().cost, waiting.front().bytes)) {
        waitingBytes -= waiting.front().bytes.size();
        waiting.pop_front();
    }
}

// The connection may have ended without the player having read it, and then its peer takes nothing and tells the end at the next update.
bool LobbyOutbox::write(Peer::Channel channel, double cost, std::span<const std::byte> bytes) {
    if (peer == nullptr || (cost > 0.0 && !rate.hasRoom(time, cost))) {
        return false;
    }

    try {
        peer->send(server, channel, bytes);
    } catch (const core::ContractError& error) {
        if (Failure::hasCode(error, Failure::Code::Busy)) {
            return false;
        }

        core::Log::debug("A message to the lobby server was lost: {}", error.what());
    }

    rate.take(cost);
    return true;
}

} // namespace haylen::net
