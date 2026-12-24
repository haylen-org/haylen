#include "net/quic/QuicConnection.hpp"

#include <openssl/rand.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <stdexcept>
#include <utility>

#include "platform/BoundaryGuard.hpp"

namespace haylen::net {

QuicConnection::QuicConnection(Listener& value, Routes* serverRoutes) : listener(value), routes(serverRoutes), packet(kMaxPacketSize) {
    reference.get_conn = &QuicConnection::getConnection;
    reference.user_data = this;
    ngtcp2_ccerr_default(&closing);
}

// The connection goes before its TLS, and the routes of a server forget every ID that it issued.
QuicConnection::~QuicConnection() {
    connection.reset();
    session.reset();
    if (routes != nullptr) {
        for (const std::vector<std::uint8_t>& id : issuedIds) {
            routes->removeRoute(id);
        }
    }
}

ngtcp2_tstamp QuicConnection::now() noexcept {
    const std::chrono::nanoseconds elapsed = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<ngtcp2_tstamp>(elapsed.count());
}

void QuicConnection::fillRandom(std::span<std::uint8_t> bytes) {
    if (RAND_bytes(bytes.data(), static_cast<int>(bytes.size())) != 1) {
        throw std::runtime_error("The random numbers of a QUIC connection could not be made.");
    }
}

// The crypto backend of ngtcp2 brings the callbacks of the handshake and the keys, and the connection brings those of its streams, its datagrams and its IDs.
ngtcp2_callbacks QuicConnection::makeCallbacks(bool client) {
    ngtcp2_callbacks callbacks{};
    callbacks.client_initial = client ? ngtcp2_crypto_client_initial_cb : nullptr;
    callbacks.recv_client_initial = client ? nullptr : ngtcp2_crypto_recv_client_initial_cb;
    callbacks.recv_retry = client ? ngtcp2_crypto_recv_retry_cb : nullptr;
    callbacks.recv_crypto_data = ngtcp2_crypto_recv_crypto_data_cb;
    callbacks.encrypt = ngtcp2_crypto_encrypt_cb;
    callbacks.decrypt = ngtcp2_crypto_decrypt_cb;
    callbacks.hp_mask = ngtcp2_crypto_hp_mask_cb;
    callbacks.update_key = ngtcp2_crypto_update_key_cb;
    callbacks.delete_crypto_aead_ctx = ngtcp2_crypto_delete_crypto_aead_ctx_cb;
    callbacks.delete_crypto_cipher_ctx = ngtcp2_crypto_delete_crypto_cipher_ctx_cb;
    callbacks.get_path_challenge_data2 = ngtcp2_crypto_get_path_challenge_data2_cb;
    callbacks.version_negotiation = ngtcp2_crypto_version_negotiation_cb;
    callbacks.rand = &QuicConnection::random;
    callbacks.get_new_connection_id2 = &QuicConnection::newConnectionId;
    callbacks.remove_connection_id = &QuicConnection::removeConnectionId;
    callbacks.handshake_completed = &QuicConnection::handshakeCompleted;
    callbacks.recv_stream_data = &QuicConnection::receiveStreamData;
    callbacks.acked_stream_data_offset = &QuicConnection::acknowledgeStreamData;
    callbacks.stream_close2 = &QuicConnection::closeStream;
    callbacks.stream_reset = &QuicConnection::resetStreamBy;
    callbacks.recv_stop_sending = &QuicConnection::stopStreamBy;
    callbacks.recv_datagram = &QuicConnection::receiveDatagram;
    return callbacks;
}

// The addresses of ngtcp2 are the generic ones, which only compare, so the port keeps its value and the family its constant of ngtcp2.
void QuicConnection::writeAddress(const NetworkAddress& address, int port, ngtcp2_sockaddr_union& storage, ngtcp2_addr& target) {
    storage = {};
    if (address.family == NetworkAddress::Family::V4) {
        storage.in.sin_family = NGTCP2_AF_INET;
        storage.in.sin_port = static_cast<ngtcp2_in_port>(port);
        std::memcpy(&storage.in.sin_addr, address.bytes.data(), sizeof(storage.in.sin_addr));
        target.addrlen = sizeof(storage.in);
    } else {
        storage.in6.sin6_family = NGTCP2_AF_INET6;
        storage.in6.sin6_port = static_cast<ngtcp2_in_port>(port);
        std::memcpy(&storage.in6.sin6_addr, address.bytes.data(), sizeof(storage.in6.sin6_addr));
        target.addrlen = sizeof(storage.in6);
    }

    target.addr = &storage.sa;
}

// The transport parameters of both sides: the windows of the streams and of the connection, the streams that the other side opens, the idle time and the datagrams that WebTransport sends.
void QuicConnection::writeParameters(ngtcp2_transport_params& parameters) {
    ngtcp2_transport_params_default(&parameters);
    parameters.initial_max_stream_data_bidi_local = kStreamWindow;
    parameters.initial_max_stream_data_bidi_remote = kStreamWindow;
    parameters.initial_max_stream_data_uni = kStreamWindow;
    parameters.initial_max_data = kConnectionWindow;
    parameters.initial_max_streams_bidi = kMaxStreams;
    parameters.initial_max_streams_uni = kMaxStreams;
    parameters.max_idle_timeout = kIdleSeconds * NGTCP2_SECONDS;
    parameters.max_datagram_frame_size = kMaxDatagramFrame;
}

// The packets keep the size that every path carries, so the room of a datagram never changes during the connection.
void QuicConnection::writeSettings(ngtcp2_settings& settings) {
    ngtcp2_settings_default(&settings);
    settings.initial_ts = now();
    settings.max_tx_udp_payload_size = kMaxPacketSize;
    settings.no_pmtud = 1;
}

std::unique_ptr<QuicConnection> QuicConnection::connect(const QuicTls& tls, std::string_view serverName, const NetworkAddress& address, int port, Listener& listener) {
    std::unique_ptr<QuicConnection> quic(new QuicConnection(listener, nullptr));
    ngtcp2_cid destination{};
    ngtcp2_cid source{};
    destination.datalen = kServerIdSize;
    source.datalen = kServerIdSize;
    fillRandom({destination.data, destination.datalen});
    fillRandom({source.data, source.datalen});
    quic->setPath(address, port);

    ngtcp2_settings settings{};
    ngtcp2_transport_params parameters{};
    writeSettings(settings);
    writeParameters(parameters);
    const ngtcp2_callbacks callbacks = makeCallbacks(true);
    ngtcp2_conn* raw = nullptr;
    if (ngtcp2_conn_client_new(&raw, &destination, &source, &quic->path.path, NGTCP2_PROTO_VER_V1, &callbacks, &settings, &parameters, nullptr, quic.get()) != 0) {
        throw std::runtime_error("A QUIC connection could not start.");
    }

    quic->start(tls, serverName, raw);
    return quic;
}

std::unique_ptr<QuicConnection> QuicConnection::accept(const QuicTls& tls, const NetworkAddress& address, int port, std::span<const std::byte> datagram, Listener& listener, Routes& routes) {
    ngtcp2_pkt_hd header{};
    if (ngtcp2_accept(&header, reinterpret_cast<const std::uint8_t*>(datagram.data()), datagram.size()) != 0) {
        return nullptr;
    }

    std::unique_ptr<QuicConnection> quic(new QuicConnection(listener, &routes));
    ngtcp2_cid source{};
    source.datalen = kServerIdSize;
    fillRandom({source.data, source.datalen});
    quic->setPath(address, port);

    ngtcp2_settings settings{};
    ngtcp2_transport_params parameters{};
    writeSettings(settings);
    writeParameters(parameters);
    parameters.original_dcid = header.dcid;
    parameters.original_dcid_present = 1;
    parameters.stateless_reset_token_present = 1;
    fillRandom(parameters.stateless_reset_token);

    const ngtcp2_callbacks callbacks = makeCallbacks(false);
    ngtcp2_conn* raw = nullptr;
    if (ngtcp2_conn_server_new(&raw, &header.scid, &source, &quic->path.path, header.version, &callbacks, &settings, &parameters, nullptr, quic.get()) != 0) {
        throw std::runtime_error("A QUIC connection could not start.");
    }

    quic->start(tls, {}, raw);

    // The client sends to the ID that it picked until it hears the ID of the server, so both reach the connection.
    quic->addRoute({header.dcid.data, header.dcid.datalen});
    quic->addRoute({source.data, source.datalen});

    // A first datagram without the start of a handshake ends the connection before its owner has it, so nobody hears of it, and the client sends the start again.
    quic->reportsClose = false;
    quic->receive(address, port, datagram);
    if (quic->isClosed()) {
        return nullptr;
    }

    quic->reportsClose = true;
    return quic;
}

bool QuicConnection::readDestination(std::span<const std::byte> datagram, std::span<const std::uint8_t>& id) {
    ngtcp2_version_cid version{};
    if (ngtcp2_pkt_decode_version_cid(&version, reinterpret_cast<const std::uint8_t*>(datagram.data()), datagram.size(), kServerIdSize) != 0) {
        return false;
    }

    id = {version.dcid, version.dcidlen};
    return true;
}

void QuicConnection::setPath(const NetworkAddress& address, int port) {
    const NetworkAddress local{.family = address.family};
    writeAddress(local, 0, path.local_addrbuf, path.path.local);
    writeAddress(address, port, path.remote_addrbuf, path.path.remote);
    remoteAddress = address;
    remotePort = port;
    remoteHost = address.toText();
}

void QuicConnection::start(const QuicTls& tls, std::string_view serverName, ngtcp2_conn* value) {
    connection.reset(value);
    session = tls.newSession(reference, serverName);
    ngtcp2_conn_set_tls_native_handle(value, session.get());
}

void QuicConnection::addRoute(std::span<const std::uint8_t> id) {
    issuedIds.emplace_back(id.begin(), id.end());
    routes->addRoute(id, *this);
}

void QuicConnection::receive(const NetworkAddress& address, int port, std::span<const std::byte> datagram) {
    if (state == State::Closing || state == State::Closed) {
        return;
    }

    ngtcp2_path_storage arrival{};
    arrival.path.local = path.path.local;
    writeAddress(address, port, arrival.remote_addrbuf, arrival.path.remote);
    ngtcp2_pkt_info info{};
    const int result = ngtcp2_conn_read_pkt(connection.get(), &arrival.path, &info, reinterpret_cast<const std::uint8_t*>(datagram.data()), datagram.size(), now());
    if (result != 0) {
        fail(result);
    }
}

void QuicConnection::flush(Send send) {
    if (state == State::Handshaking || state == State::Open || std::exchange(flushesBeforeClose, false)) {
        writePackets(send);
    }

    if (state == State::Closing) {
        writeClose(send);
    }
}

// The timers run first, since what expired may send again what the network lost, then the streams, the datagrams and what QUIC sends by itself, such as acknowledgements, while the congestion window has room.
void QuicConnection::writePackets(Send send) {
    const ngtcp2_tstamp time = now();
    if (time >= ngtcp2_conn_get_expiry2(connection.get())) {
        const int expired = ngtcp2_conn_handle_expiry(connection.get(), time);
        if (expired != 0) {
            fail(expired);
            return;
        }
    }

    int packets = 0;
    if (writeStreams(send, time, packets) && writeDatagrams(send, time, packets)) {
        while (packets < kMaxPacketsPerFlush) {
            const ngtcp2_ssize written = ngtcp2_conn_writev_stream(connection.get(), &path.path, nullptr, reinterpret_cast<std::uint8_t*>(packet.data()), packet.size(), nullptr, NGTCP2_WRITE_STREAM_FLAG_NONE, -1, nullptr, 0, time);
            if (written < 0) {
                fail(static_cast<int>(written));
                return;
            }

            if (written == 0) {
                break;
            }

            deliver(send, std::span(packet).first(static_cast<std::size_t>(written)));
            ++packets;
        }
    }

    ngtcp2_conn_update_pkt_tx_time(connection.get(), time);
}

// A stream that its window blocks or that the other side stopped waits, and a full congestion window ends the writing until the next flush.
bool QuicConnection::writeStreams(Send send, ngtcp2_tstamp time, int& packets) {
    for (auto& [stream, pending] : outgoing) {
        while (packets < kMaxPacketsPerFlush && (pending.sent < pending.bytes.size() || (pending.finish && !pending.finishSent))) {
            ngtcp2_vec data{.base = reinterpret_cast<std::uint8_t*>(pending.bytes.data() + pending.sent), .len = pending.bytes.size() - pending.sent};
            const std::uint32_t flags = pending.finish ? NGTCP2_WRITE_STREAM_FLAG_FIN : NGTCP2_WRITE_STREAM_FLAG_NONE;
            ngtcp2_ssize accepted = -1;
            const ngtcp2_ssize written = ngtcp2_conn_writev_stream(connection.get(), &path.path, nullptr, reinterpret_cast<std::uint8_t*>(packet.data()), packet.size(), &accepted, flags, stream, &data, 1, time);
            if (written == NGTCP2_ERR_STREAM_DATA_BLOCKED || written == NGTCP2_ERR_STREAM_SHUT_WR || written == NGTCP2_ERR_STREAM_NOT_FOUND) {
                break;
            }

            if (written < 0) {
                fail(static_cast<int>(written));
                return false;
            }

            if (accepted >= 0) {
                pending.sent += static_cast<std::size_t>(accepted);
                pending.finishSent = pending.finish && pending.sent == pending.bytes.size();
            }

            if (written == 0) {
                return false;
            }

            deliver(send, std::span(packet).first(static_cast<std::size_t>(written)));
            ++packets;
        }
    }

    return packets < kMaxPacketsPerFlush;
}

// A datagram larger than the other side takes is lost, as one of the network would be, and a packet that carried other frames first leaves the datagram for the next one.
bool QuicConnection::writeDatagrams(Send send, ngtcp2_tstamp time, int& packets) {
    while (datagramCount > 0 && packets < kMaxPacketsPerFlush) {
        std::vector<std::byte>& next = datagrams[firstDatagram];
        ngtcp2_vec data{.base = reinterpret_cast<std::uint8_t*>(next.data()), .len = next.size()};
        int accepted = 0;
        const ngtcp2_ssize written = ngtcp2_conn_writev_datagram(connection.get(), &path.path, nullptr, reinterpret_cast<std::uint8_t*>(packet.data()), packet.size(), &accepted, NGTCP2_WRITE_DATAGRAM_FLAG_NONE, 0, &data, 1, time);
        if (written == NGTCP2_ERR_INVALID_ARGUMENT) {
            dropDatagram();
            continue;
        }

        if (written < 0) {
            fail(static_cast<int>(written));
            return false;
        }

        if (accepted != 0) {
            dropDatagram();
        }

        if (written == 0) {
            return false;
        }

        deliver(send, std::span(packet).first(static_cast<std::size_t>(written)));
        ++packets;
    }

    return packets < kMaxPacketsPerFlush;
}

void QuicConnection::dropDatagram() noexcept {
    firstDatagram = (firstDatagram + 1) % datagrams.size();
    --datagramCount;
}

// The path of each packet is the one that ngtcp2 wrote it for, which moves when the other side moves to another address, so the text of the host follows it.
void QuicConnection::deliver(Send send, std::span<const std::byte> bytes) {
    const ngtcp2_addr& remote = path.path.remote;
    NetworkAddress address;
    int port = 0;
    if (remote.addr->sa_family == NGTCP2_AF_INET) {
        const ngtcp2_sockaddr_in& in = path.remote_addrbuf.in;
        std::memcpy(address.bytes.data(), &in.sin_addr, sizeof(in.sin_addr));
        port = in.sin_port;
    } else {
        const ngtcp2_sockaddr_in6& in6 = path.remote_addrbuf.in6;
        address.family = NetworkAddress::Family::V6;
        std::memcpy(address.bytes.data(), &in6.sin6_addr, sizeof(in6.sin6_addr));
        port = in6.sin6_port;
    }

    if (address != remoteAddress || port != remotePort) {
        remoteAddress = address;
        remotePort = port;
        remoteHost = address.toText();
    }

    send(remoteHost, remotePort, bytes);
}

void QuicConnection::writeClose(Send send) {
    const ngtcp2_ssize written = ngtcp2_conn_write_connection_close(connection.get(), &path.path, nullptr, reinterpret_cast<std::uint8_t*>(packet.data()), packet.size(), &closing, now());
    if (written > 0) {
        deliver(send, std::span(packet).first(static_cast<std::size_t>(written)));
    }

    end(closingReason);
}

// The other side that closed, a silent connection and a stateless reset end the connection at once, and every other failure sends the close that names it first.
void QuicConnection::fail(int error) {
    switch (error) {
    case NGTCP2_ERR_DRAINING: {
        const ngtcp2_ccerr* received = ngtcp2_conn_get_ccerr2(connection.get());
        const std::string_view reason(reinterpret_cast<const char*>(received->reason), received->reasonlen);
        end(reason.empty() ? "The other side closed the connection." : reason);
        return;
    }
    case NGTCP2_ERR_IDLE_CLOSE:
        end("The connection ended, since no packet of the other side arrived for 30 seconds.");
        return;
    case NGTCP2_ERR_DROP_CONN:
    case NGTCP2_ERR_RETRY:
        end("The connection ended, since the other side no longer knows it.");
        return;
    case NGTCP2_ERR_CRYPTO:
        closingReason = "The TLS handshake of the connection failed, such as for a certificate that the client does not trust.";
        break;
    case NGTCP2_ERR_CALLBACK_FAILURE:
        closingReason = "The connection failed, since this side could not use what arrived.";
        break;
    default:
        closingReason = "The connection failed, since a packet broke the rules of QUIC.";
        break;
    }

    ngtcp2_ccerr_set_liberr(&closing, error, nullptr, 0);
    state = State::Closing;
}

void QuicConnection::end(std::string_view reason) {
    const bool report = std::exchange(reportsClose, false);
    state = State::Closed;
    if (report) {
        listener.closed(reason);
    }
}

std::int64_t QuicConnection::openStream(bool bidirectional) {
    std::int64_t stream = -1;
    const int result = bidirectional ? ngtcp2_conn_open_bidi_stream(connection.get(), &stream, nullptr) : ngtcp2_conn_open_uni_stream(connection.get(), &stream, nullptr);
    return result == 0 ? stream : -1;
}

void QuicConnection::writeStream(std::int64_t stream, std::span<const std::byte> data, bool finish) {
    Outgoing& pending = outgoing[stream];
    pending.bytes.insert(pending.bytes.end(), data.begin(), data.end());
    pending.finish = pending.finish || finish;
}

void QuicConnection::resetStream(std::int64_t stream, std::uint64_t code) {
    outgoing.erase(stream);
    if (connection) {
        static_cast<void>(ngtcp2_conn_shutdown_stream(connection.get(), 0, stream, code));
    }
}

std::uint64_t QuicConnection::getBufferedAmount() const noexcept {
    std::uint64_t waiting = 0;
    for (const auto& [stream, pending] : outgoing) {
        waiting += pending.bytes.size() - pending.sent;
    }

    return waiting;
}

// A full queue loses its oldest datagram, so what waits stays the newest that the app sent.
void QuicConnection::writeDatagram(std::span<const std::byte> data) {
    if (datagrams.empty()) {
        datagrams.resize(kMaxQueuedDatagrams);
    }

    if (datagramCount == datagrams.size()) {
        dropDatagram();
    }

    datagrams[(firstDatagram + datagramCount) % datagrams.size()].assign(data.begin(), data.end());
    ++datagramCount;
}

void QuicConnection::close(std::uint64_t code, std::string_view reason) {
    if (state == State::Closing || state == State::Closed) {
        return;
    }

    reportsClose = false;
    flushesBeforeClose = state == State::Open;
    closingReason = reason;
    ngtcp2_ccerr_set_application_error(&closing, code, reinterpret_cast<const std::uint8_t*>(closingReason.data()), closingReason.size());
    state = State::Closing;
}

std::uint64_t QuicConnection::getMaxDatagramSize() const noexcept {
    if (state != State::Open) {
        return 0;
    }

    const ngtcp2_transport_params* remote = ngtcp2_conn_get_remote_transport_params2(connection.get());
    if (remote == nullptr || remote->max_datagram_frame_size <= kDatagramFrameOverhead) {
        return 0;
    }

    return std::min(remote->max_datagram_frame_size - kDatagramFrameOverhead, kMaxPacketSize - kPacketOverhead);
}

double QuicConnection::getRoundTrip() const noexcept {
    ngtcp2_conn_info info{};
    ngtcp2_conn_get_conn_info2(connection.get(), &info);
    return static_cast<double>(info.smoothed_rtt) / static_cast<double>(NGTCP2_SECONDS);
}

float QuicConnection::getLoss() const noexcept {
    ngtcp2_conn_info info{};
    ngtcp2_conn_get_conn_info2(connection.get(), &info);
    return info.pkt_sent == 0 ? 0.0F : static_cast<float>(static_cast<double>(info.pkt_lost) / static_cast<double>(info.pkt_sent));
}

ngtcp2_conn* QuicConnection::getConnection(ngtcp2_crypto_conn_ref* value) {
    return platform::BoundaryGuard::run(__func__, nullptr, [&] { return static_cast<QuicConnection*>(value->user_data)->connection.get(); });
}

void QuicConnection::random(std::uint8_t* destination, std::size_t size, const ngtcp2_rand_ctx*) {
    platform::BoundaryGuard::run(__func__, [&] { fillRandom({destination, size}); });
}

int QuicConnection::newConnectionId(ngtcp2_conn*, ngtcp2_cid* id, ngtcp2_stateless_reset_token* token, std::size_t size, void* user) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, NGTCP2_ERR_CALLBACK_FAILURE, [&] {
        auto* self = static_cast<QuicConnection*>(user);
        id->datalen = size;
        fillRandom({id->data, size});
        fillRandom(token->data);
        if (self->routes != nullptr) {
            self->addRoute({id->data, id->datalen});
        }

        return 0;
    });
    // clang-format on
}

int QuicConnection::removeConnectionId(ngtcp2_conn*, const ngtcp2_cid* id, void* user) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, NGTCP2_ERR_CALLBACK_FAILURE, [&] {
        auto* self = static_cast<QuicConnection*>(user);
        const std::span<const std::uint8_t> removed(id->data, id->datalen);
        for (auto issued = self->issuedIds.begin(); issued != self->issuedIds.end(); ++issued) {
            if (std::ranges::equal(*issued, removed)) {
                self->routes->removeRoute(removed);
                self->issuedIds.erase(issued);
                break;
            }
        }

        return 0;
    });
    // clang-format on
}

int QuicConnection::handshakeCompleted(ngtcp2_conn*, void* user) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, NGTCP2_ERR_CALLBACK_FAILURE, [&] {
        auto* self = static_cast<QuicConnection*>(user);
        self->state = State::Open;
        self->listener.opened();
        return 0;
    });
    // clang-format on
}

// The reader consumes every byte at once, so the windows of the stream and of the connection grow by what arrived.
int QuicConnection::receiveStreamData(ngtcp2_conn* conn, std::uint32_t flags, std::int64_t stream, std::uint64_t, const std::uint8_t* data, std::size_t size, void* user, void*) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, NGTCP2_ERR_CALLBACK_FAILURE, [&] {
        auto* self = static_cast<QuicConnection*>(user);
        self->listener.streamData(stream, std::as_bytes(std::span(data, size)), (flags & NGTCP2_STREAM_DATA_FLAG_FIN) != 0);
        static_cast<void>(ngtcp2_conn_extend_max_stream_offset(conn, stream, size));
        ngtcp2_conn_extend_max_offset(conn, size);
        return 0;
    });
    // clang-format on
}

int QuicConnection::acknowledgeStreamData(ngtcp2_conn*, std::int64_t stream, std::uint64_t offset, std::uint64_t size, void* user, void*) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, NGTCP2_ERR_CALLBACK_FAILURE, [&] {
        auto* self = static_cast<QuicConnection*>(user);
        const auto found = self->outgoing.find(stream);
        if (found == self->outgoing.end()) {
            return 0;
        }

        Outgoing& pending = found->second;
        pending.acknowledged = static_cast<std::size_t>(offset + size - pending.offset);
        if (pending.acknowledged * 2 >= pending.bytes.size()) {
            pending.bytes.erase(pending.bytes.begin(), pending.bytes.begin() + static_cast<std::ptrdiff_t>(pending.acknowledged));
            pending.offset += pending.acknowledged;
            pending.sent -= pending.acknowledged;
            pending.acknowledged = 0;
        }

        return 0;
    });
    // clang-format on
}

// A stream of the other side that closed gives it room for a new one, so it opens any number of them over the connection.
int QuicConnection::closeStream(ngtcp2_conn* conn, std::uint32_t, std::int64_t stream, std::uint64_t, std::uint64_t, void* user, void*) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, NGTCP2_ERR_CALLBACK_FAILURE, [&] {
        auto* self = static_cast<QuicConnection*>(user);
        self->outgoing.erase(stream);
        self->listener.streamClosed(stream);
        if (ngtcp2_conn_is_local_stream2(conn, stream) == 0) {
            if (ngtcp2_is_bidi_stream(stream) != 0) {
                ngtcp2_conn_extend_max_streams_bidi(conn, 1);
            } else {
                ngtcp2_conn_extend_max_streams_uni(conn, 1);
            }
        }

        return 0;
    });
    // clang-format on
}

int QuicConnection::resetStreamBy(ngtcp2_conn*, std::int64_t stream, std::uint64_t, std::uint64_t code, void* user, void*) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, NGTCP2_ERR_CALLBACK_FAILURE, [&] {
        static_cast<QuicConnection*>(user)->listener.streamReset(stream, code);
        return 0;
    });
    // clang-format on
}

// QUIC answers the other side with a reset of the stream by itself, so nothing more is written on it.
int QuicConnection::stopStreamBy(ngtcp2_conn*, std::int64_t stream, std::uint64_t code, void* user, void*) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, NGTCP2_ERR_CALLBACK_FAILURE, [&] {
        auto* self = static_cast<QuicConnection*>(user);
        self->outgoing.erase(stream);
        self->listener.streamStopped(stream, code);
        return 0;
    });
    // clang-format on
}

int QuicConnection::receiveDatagram(ngtcp2_conn*, std::uint32_t, const std::uint8_t* data, std::size_t size, void* user) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, NGTCP2_ERR_CALLBACK_FAILURE, [&] {
        static_cast<QuicConnection*>(user)->listener.datagramReceived(std::as_bytes(std::span(data, size)));
        return 0;
    });
    // clang-format on
}

} // namespace haylen::net
