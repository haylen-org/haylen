#include "haylen/net/DirectSession.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <stdexcept>
#include <system_error>
#include <tuple>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/UdpSocket.hpp"
#include "net/DirectExchange.hpp"
#include "net/DirectPeer.hpp"
#include "net/LocalAddresses.hpp"
#include "varn/socket/SocketTransport.h"

namespace haylen::net {

bool DirectSession::isSupported() noexcept {
    return LocalAddresses::isSupported();
}

bool DirectSession::isStunServer(std::string_view url) noexcept {
    return readServer(url).has_value();
}

// An IPv6 address stands in brackets, so the colon of the port is the one after them.
std::optional<DirectSession::Server> DirectSession::readServer(std::string_view url) {
    if (!url.starts_with(kScheme)) {
        return std::nullopt;
    }

    const std::string_view address = url.substr(kScheme.size());
    const std::size_t closing = address.starts_with('[') ? address.find(']') : std::string_view::npos;
    const bool bracketed = closing != std::string_view::npos;
    const std::size_t colon = address.find(':', bracketed ? closing : 0);
    const std::string_view host = bracketed ? address.substr(1, closing - 1) : address.substr(0, colon);
    const bool closed = !bracketed || closing + 1 == std::min(colon, address.size());
    if (host.empty() || host.find('[') != std::string_view::npos || !closed) {
        return std::nullopt;
    }

    Server server{.host = std::string(host), .port = kStunPort};
    if (colon == std::string_view::npos) {
        return server;
    }

    const std::string_view port = address.substr(colon + 1);
    const auto [next, error] = std::from_chars(port.data(), port.data() + port.size(), server.port);
    if (error != std::errc{} || next != port.data() + port.size() || server.port == 0) {
        return std::nullopt;
    }

    return server;
}

std::shared_ptr<DirectSession> DirectSession::create(core::JobSystem& jobSystem, Options options) {
    if (!isSupported()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "This platform gives an app no UDP socket, so its players reach each other directly over WebRTC alone, with a WebRTC session.");
    }

    std::vector<Server> stunServers;
    for (const WebRtcSession::IceServer& iceServer : options.iceServers) {
        for (const std::string& url : iceServer.urls) {
            if (url.starts_with("turn:") || url.starts_with("turns:")) {
                continue;
            }

            std::optional<Server> server = readServer(url);
            if (!server) {
                throw std::invalid_argument(std::format("The address \"{}\" names no STUN server. Write it such as \"stun:lobby.example.com:3478\".", url));
            }

            stunServers.push_back(*std::move(server));
        }
    }

    if (options.maxMessageSize == 0 || options.maxMessageSize > UdpConnection::kMaxMessageSize) {
        throw std::invalid_argument(std::format("A direct session needs a largest message between 1 and {} bytes.", UdpConnection::kMaxMessageSize));
    }

    if (!std::isfinite(options.timeout) || options.timeout <= 0.0) {
        throw std::invalid_argument("A direct session needs a timeout of more than 0 seconds.");
    }

    if (!std::isfinite(options.signalTimeout) || options.signalTimeout <= 0.0) {
        throw std::invalid_argument("A direct session needs a wait for signals of more than 0 seconds.");
    }

    if (!std::isfinite(options.maxPacketsPerSecond) || options.maxPacketsPerSecond <= 0.0) {
        throw std::invalid_argument("A direct session needs a rate of packets above 0 per second.");
    }

    return std::shared_ptr<DirectSession>(new DirectSession(jobSystem, std::move(options), std::move(stunServers)));
}

DirectSession::DirectSession(core::JobSystem& jobSystem, Options settings, std::vector<Server> stunServers) : jobs(&jobSystem), options(std::move(settings)), servers(std::move(stunServers)) {
    static_assert(kMaxUnreliableSize == UdpConnection::kMaxUnreliableSize);
    exchange = std::make_unique<DirectExchange>(DirectExchange::Options{.maxMessageSize = options.maxMessageSize, .timeout = options.timeout, .signalTimeout = options.signalTimeout, .maxPacketsPerSecond = options.maxPacketsPerSecond, .localAddresses = options.localAddresses});
}

DirectSession::~DirectSession() = default;

Peer DirectSession::addPeer(Peer::Role value, std::uint32_t player) {
    if (player == 0) {
        throw std::invalid_argument("The player of a direct session has an ID above 0.");
    }

    if (added) {
        throw std::logic_error("A direct session holds the peer of one player, which it already has.");
    }

    role = value;
    localPlayer = player;
    added = true;
    exchange->setPlayer(player, role == Peer::Role::Server);
    provider = std::make_unique<DirectPeer>(shared_from_this());
    findServers();
    for (std::size_t index = 0; index < ways.size(); ++index) {
        openSocket(index);
    }

    return Peer(provider->getClient());
}

// The names resolve on the event loop of the engine, and the end of the lifetime of the session keeps an answer from reaching a session that is gone.
void DirectSession::findServers() {
    searches = servers.size();
    if (searches == 0) {
        exchange->setServers({});
        return;
    }

    for (const Server& server : servers) {
        // clang-format off
        auto found = [this, port = server.port, alive = lifetime.getLifetime()](bool, std::vector<std::string> addresses, const varn::socket::Error&) {
            if (!alive.isEnded()) {
                hearServer(addresses, port);
            }
        };
        // clang-format on
        varn::socket::SocketTransport::resolveAsync(jobs->getScheduler(), server.host, std::move(found));
    }
}

// A name may have an address of each family, and the session asks one of each, so it learns how the network outside sees both of its sockets.
void DirectSession::hearServer(const std::vector<std::string>& addresses, std::uint16_t port) {
    for (const NetworkAddress::Family family : {NetworkAddress::Family::V4, NetworkAddress::Family::V6}) {
        for (const std::string& text : addresses) {
            const std::optional<NetworkAddress> address = NetworkAddress::parse(text);
            if (address && address->family == family) {
                foundServers.push_back({.address = *address, .port = port});
                break;
            }
        }
    }

    --searches;
    if (searches == 0) {
        exchange->setServers(foundServers);
    }
}

void DirectSession::openSocket(std::size_t index) {
    Way& way = ways[index];
    way.opened = false;
    way.ended = false;
    UdpSocket::Options settings;
    settings.host = index == 0 ? "0.0.0.0" : "::";
    settings.failureHint = options.failureHint;
    way.socket = std::make_unique<UdpSocket>(*jobs, std::move(settings));

    // clang-format off
    std::ignore = way.socket->opened.connect([this, &way] {
        way.opened = true;
        addressesDue = true;
    });
    std::ignore = way.socket->received.connect([this](std::span<const std::uint8_t> bytes, std::string_view host, int port) {
        hear(bytes, host, port);
    });
    std::ignore = way.socket->failed.connect([this](const Failure& reason) {
        failure = reason.message;
    });
    std::ignore = way.socket->closed.connect([&way] {
        way.ended = true;
    });
    // clang-format on
}

bool DirectSession::areSocketsReady() const noexcept {
    return std::ranges::all_of(ways, [](const Way& way) { return way.opened || way.ended; });
}

void DirectSession::shareLocalAddresses() {
    addressesDue = false;
    if (!options.localAddresses) {
        return;
    }

    std::vector<NetworkEndpoint> endpoints;
    for (const NetworkAddress& address : LocalAddresses::list()) {
        const Way& way = ways[address.family == NetworkAddress::Family::V6 ? 1 : 0];
        if (way.opened) {
            endpoints.push_back({.address = address, .port = static_cast<std::uint16_t>(way.socket->getPort())});
        }
    }

    exchange->setLocalEndpoints(std::move(endpoints));
}

void DirectSession::checkOpen() const {
    if (!provider) {
        throw std::logic_error(added ? "The peer of this direct session left the session, so the session connects no more." : "Add the peer of this direct session with \"addPeer\" before it connects.");
    }
}

void DirectSession::connect(std::uint32_t player) {
    checkOpen();
    checkConnection(role, localPlayer, player, exchange->knows(player), exchange->size());
    addressesDue = true;
    exchange->connect(player);
}

void DirectSession::signal(std::uint32_t player, std::string_view text) {
    if (added && !provider) {
        return;
    }

    checkOpen();
    if (!exchange->knows(player)) {
        checkConnection(role, localPlayer, player, false, exchange->size());
        addressesDue = true;
    }

    exchange->signal(player, text);
}

void DirectSession::receive(core::FunctionRef<void(const Event&)> visitor) {
    exchange->readNotices(visitor);
}

bool DirectSession::reaches(std::uint32_t player) const noexcept {
    return exchange->reaches(player);
}

bool DirectSession::hasEvents() const noexcept {
    return exchange->hasEvents();
}

// A socket that failed to receive opens again on another port, and its connections go on, since the other side follows them to the address of their newest packet.
void DirectSession::update(double time) {
    now = time;
    if (!provider) {
        return;
    }

    for (std::size_t index = 0; index < ways.size(); ++index) {
        if (!ways[index].ended) {
            ways[index].socket->pump();
        }

        if (ways[index].ended && ways[index].opened) {
            openSocket(index);
            exchange->forgetAddresses();
        }
    }

    if (!areSocketsReady()) {
        return;
    }

    if (std::ranges::none_of(ways, &Way::opened)) {
        exchange->fail(Failure::Code::Failed, failure);
        return;
    }

    if (addressesDue) {
        shareLocalAddresses();
    }

    exchange->update(now, [this](const NetworkEndpoint& endpoint, std::span<const std::byte> packet) { sendPacket(endpoint, packet); });
}

void DirectSession::flush(double time) {
    now = time;
    exchange->flush(now, [this](const NetworkEndpoint& endpoint, std::span<const std::byte> packet) { sendPacket(endpoint, packet); });
    for (const Way& way : ways) {
        if (way.opened && !way.ended) {
            way.socket->flush();
        }
    }
}

void DirectSession::hear(std::span<const std::uint8_t> bytes, std::string_view host, int port) {
    if (const std::optional<NetworkAddress> address = NetworkAddress::parse(host)) {
        exchange->hear({.address = *address, .port = static_cast<std::uint16_t>(port)}, std::as_bytes(bytes), now);
    }
}

// A packet to a family that the machine has no network of is dropped, as the network would drop it.
void DirectSession::sendPacket(const NetworkEndpoint& endpoint, std::span<const std::byte> packet) {
    const Way& way = ways[endpoint.address.family == NetworkAddress::Family::V6 ? 1 : 0];
    if (way.opened && !way.ended) {
        way.socket->send(endpoint.address.toText(), endpoint.port, std::span(reinterpret_cast<const std::uint8_t*>(packet.data()), packet.size()));
    }
}

std::uint64_t DirectSession::getMaxMessageSize(Peer::Channel channel) const noexcept {
    return channel == Peer::Channel::Unreliable ? std::min(options.maxMessageSize, kMaxUnreliableSize) : options.maxMessageSize;
}

void DirectSession::send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) {
    const std::uint64_t largest = getMaxMessageSize(channel);
    if (data.size() > largest) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A message of {} bytes is larger than the {} bytes that the channel \"{}\" carries.", data.size(), largest, core::EnumNames<Peer::Channel>::name(channel)));
    }

    exchange->send(player, channel, data);
}

void DirectSession::receivePeer(HaylenSink sink) {
    exchange->readEvents(sink);
}

Peer::Stats DirectSession::getStats(std::uint32_t player) const {
    return exchange->getStats(player);
}

void DirectSession::disconnect(std::uint32_t player) {
    exchange->disconnect(player, now, [this](const NetworkEndpoint& endpoint, std::span<const std::byte> packet) { sendPacket(endpoint, packet); });
}

// Every player that the peer reaches hears the messages that wait and the end, the sockets close once those packets left, and destroying the provider ends the peer, which makes no call after that.
void DirectSession::remove() noexcept {
    exchange->close(now, [this](const NetworkEndpoint& endpoint, std::span<const std::byte> packet) { sendPacket(endpoint, packet); });
    for (Way& way : ways) {
        if (way.socket) {
            way.socket->close();
        }

        way = {};
    }

    provider.reset();
}

void DirectSession::detach() noexcept {
    exchange->close(now, [](const NetworkEndpoint&, std::span<const std::byte>) {});
    for (Way& way : ways) {
        if (way.socket) {
            way.socket->detach();
        }

        way = {.socket = nullptr, .opened = false, .ended = true};
    }
}

} // namespace haylen::net
