#include "net/UdpBacklog.hpp"

#include "net/PeerBacklog.hpp"
#include "net/UdpConnection.hpp"

namespace haylen::net {

UdpBacklog::Line& UdpBacklog::getLine(Peer::Channel channel) noexcept {
    return lines[channel == Peer::Channel::ReliableOrdered ? 0 : 1];
}

bool UdpBacklog::send(UdpConnection& connection, Peer::Channel channel, std::span<const std::byte> data) {
    Line& line = getLine(channel);
    if (line.empty() && connection.canSend(channel, data.size())) {
        connection.send(channel, data);
        return true;
    }

    if (PeerBacklog::isFull(waitingBytes)) {
        return false;
    }

    line.emplace_back(data.begin(), data.end());
    waitingBytes += data.size();
    return true;
}

void UdpBacklog::flush(UdpConnection& connection) {
    for (const Peer::Channel channel : {Peer::Channel::ReliableOrdered, Peer::Channel::ReliableUnordered}) {
        Line& line = getLine(channel);
        while (!line.empty() && connection.canSend(channel, line.front().size())) {
            connection.send(channel, line.front());
            waitingBytes -= line.front().size();
            line.pop_front();
        }
    }
}

} // namespace haylen::net
