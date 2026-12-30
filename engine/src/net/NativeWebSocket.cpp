#include "net/NativeWebSocket.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "net/SocketFailure.hpp"
#include "varn/runtime/Scheduler.h"
#include "varn/socket/SocketTransport.h"

namespace haylen::net {

NativeWebSocket::NativeWebSocket(varn::runtime::Scheduler& scheduler, const std::string& url, std::vector<std::string> protocols, std::size_t maxMessageSize, float connectTimeout, Sink sink) : connection(std::make_shared<Connection>(Connection{.scheduler = scheduler, .url = url, .protocols = std::move(protocols), .maxMessageSize = maxMessageSize, .sink = std::move(sink)})) {
    start(connection, connectTimeout);
}

// A connection that is still open says goodbye, and one that already finished hangs up on its own once its last frame is written.
NativeWebSocket::~NativeWebSocket() {
    connection->stopped = true;
    if (connection->finished) {
        return;
    }

    connection->finished = true;
    if (connection->opened && !connection->closing) {
        hangUpAfter(connection, WebSocketProtocol::makeClose(WebSocketProtocol::kGoingAway, {}));
        return;
    }

    hangUp(connection);
}

void NativeWebSocket::send(std::string data, bool binary) {
    const std::size_t size = data.size();
    write(connection, WebSocketProtocol::makeFrame(binary ? WebSocketProtocol::Opcode::Binary : WebSocketProtocol::Opcode::Text, data), size);
}

void NativeWebSocket::ping(std::string payload) {
    write(connection, WebSocketProtocol::makeFrame(WebSocketProtocol::Opcode::Ping, payload), 0);
}

// A connection that has not opened yet ends at once, as in browsers, and an open one waits a bounded time for the close frame of the server.
void NativeWebSocket::close(int code, std::string reason) {
    if (connection->finished || connection->closing) {
        return;
    }

    connection->closing = true;
    if (!connection->opened) {
        finish(connection, WebSocketProtocol::kAbnormalClosure, {});
        hangUp(connection);
        return;
    }

    write(connection, WebSocketProtocol::makeClose(code, reason), 0);
    // clang-format off
    connection->scheduler.mainLoop().postDelayed(kCloseTimeoutMs, [target = connection] {
        if (target->finished) {
            return;
        }

        finish(target, WebSocketProtocol::kAbnormalClosure, {});
        hangUp(target);
    });
    // clang-format on
}

void NativeWebSocket::abandon() {
    connection->stopped = true;
    if (!std::exchange(connection->finished, true)) {
        hangUp(connection);
    }
}

void NativeWebSocket::resume() {
    connection->held = 0;
    if (std::exchange(connection->paused, false) && !connection->finished) {
        receive(connection);
    }
}

void NativeWebSocket::flush() {
    if (connection->socket) {
        connection->socket->flush();
    }
}

std::size_t NativeWebSocket::getBufferedAmount() const noexcept {
    return connection->buffered;
}

void NativeWebSocket::start(const std::shared_ptr<Connection>& target, float connectTimeout) {
    target->address = WebSocketProtocol::parseAddress(target->url);
    target->key = WebSocketProtocol::makeKey();
    const int timeoutMs = std::max(1, static_cast<int>(std::ceil(connectTimeout * 1000.0F)));

    // clang-format off
    auto connected = [target](std::shared_ptr<varn::socket::TcpConnection> socket, const varn::socket::Error& error) {
        target->attempt.reset();
        if (!socket) {
            fail(target, error.message, SocketFailure::toCode(error.code));
            return;
        }

        // The system would hold a small message back until the server acknowledged the one before it, a whole round trip for each. It refuses the option of a connection that the server already reset.
        target->socket = std::move(socket);
        try {
            target->socket->setNoDelay(true);
        } catch (const std::runtime_error& refused) {
            fail(target, refused.what());
            return;
        }

        write(target, WebSocketProtocol::makeRequest(target->address, target->key, target->protocols), 0);
        receive(target);
    };
    // clang-format on

    const WebSocketProtocol::Address& address = target->address;
    std::shared_ptr<varn::socket::ConnectAttempt> attempt;
    if (address.secure) {
        attempt = varn::socket::SocketTransport::connectTlsAsync(target->scheduler, address.host, address.port, timeoutMs, true, kMaxQueuedBytes, std::move(connected));
    } else {
        attempt = varn::socket::SocketTransport::connectAsync(target->scheduler, address.host, address.port, timeoutMs, kMaxQueuedBytes, std::move(connected));
    }

    // A connection that settled at once, such as one to a number without a network, has no attempt left to cancel.
    if (!target->finished && !target->socket) {
        target->attempt = std::move(attempt);
    }
}

// An empty piece is the end of the stream, which ends an open connection without a close frame as an abnormal closure, and as a failure when it cuts a frame or a message short.
void NativeWebSocket::receive(const std::shared_ptr<Connection>& target) {
    // clang-format off
    target->socket->receiveAsync(kReadSize, [target](bool ok, std::string data, const varn::socket::Error& error) {
        if (target->finished) {
            return;
        }

        if (!ok) {
            fail(target, error.message, SocketFailure::toCode(error.code));
            return;
        }

        if (data.empty()) {
            if (!target->opened) {
                fail(target, "The server closed the connection before it accepted the WebSocket.");
                return;
            }

            if (!target->incoming.empty() || target->messageStarted) {
                fail(target, "The server closed the connection in the middle of a message.");
                return;
            }

            finish(target, WebSocketProtocol::kAbnormalClosure, {});
            hangUp(target);
            return;
        }

        target->held += data.size();
        target->incoming += data;
        if (target->opened) {
            readFrames(target);
        } else {
            readHead(target);
        }

        target->paused = target->held >= kMaxHeldBytes;
        if (!target->finished && !target->paused) {
            receive(target);
        }
    });
    // clang-format on
}

// Frames that follow the answer in the same piece stay in the bytes received and are read right after it.
void NativeWebSocket::readHead(const std::shared_ptr<Connection>& target) {
    const std::size_t end = target->incoming.find("\r\n\r\n");
    if (end == std::string::npos) {
        if (target->incoming.size() > WebSocketProtocol::kMaxHeadSize) {
            fail(target, "The server answered the upgrade request with a head longer than " + std::to_string(WebSocketProtocol::kMaxHeadSize) + " bytes.");
        }

        return;
    }

    const std::size_t headSize = end + 4;
    WebSocketProtocol::Upgrade upgrade = WebSocketProtocol::readUpgrade(std::string_view(target->incoming).substr(0, headSize), target->key, target->protocols);
    if (!upgrade.failure.empty()) {
        fail(target, upgrade.failure);
        return;
    }

    target->incoming.erase(0, headSize);
    target->opened = true;
    report(*target, {.kind = Event::Kind::Opened, .text = std::move(upgrade.protocol)});
    readFrames(target);
}

// The bytes of the frames that were read leave the buffer once, after the loop, so a piece that holds many small frames moves the rest only once.
void NativeWebSocket::readFrames(const std::shared_ptr<Connection>& target) {
    std::size_t offset = 0;
    while (!target->finished) {
        WebSocketProtocol::Read read = WebSocketProtocol::readFrame(std::string_view(target->incoming).substr(offset), target->maxMessageSize);
        if (read.failureCode != 0) {
            refuse(target, read.failureCode, read.failure);
            return;
        }

        if (!read.frame) {
            break;
        }

        offset += read.consumed;
        handleFrame(target, std::move(*read.frame));
    }

    target->incoming.erase(0, offset);
}

void NativeWebSocket::handleFrame(const std::shared_ptr<Connection>& target, WebSocketProtocol::Frame frame) {
    switch (frame.opcode) {
    case WebSocketProtocol::Opcode::Text:
    case WebSocketProtocol::Opcode::Binary:
        if (target->messageStarted) {
            refuse(target, WebSocketProtocol::kProtocolError, "The server started a message before it finished the one before.");
            return;
        }

        target->message = std::move(frame.payload);
        target->messageBinary = frame.opcode == WebSocketProtocol::Opcode::Binary;
        target->messageStarted = true;
        break;
    case WebSocketProtocol::Opcode::Continuation:
        if (!target->messageStarted) {
            refuse(target, WebSocketProtocol::kProtocolError, "The server continued a message that it never started.");
            return;
        }

        target->message += frame.payload;
        break;
    case WebSocketProtocol::Opcode::Ping:
        write(target, WebSocketProtocol::makeFrame(WebSocketProtocol::Opcode::Pong, frame.payload), 0);
        return;
    case WebSocketProtocol::Opcode::Pong:
        report(*target, {.kind = Event::Kind::Ponged, .text = std::move(frame.payload)});
        return;
    case WebSocketProtocol::Opcode::Close:
        handleClose(target, frame.payload);
        return;
    }

    if (target->message.size() > target->maxMessageSize) {
        refuse(target, WebSocketProtocol::kMessageTooBig, "The server sent a WebSocket message larger than the maximum of " + std::to_string(target->maxMessageSize) + " bytes.");
        return;
    }

    if (frame.final) {
        target->messageStarted = false;
        report(*target, {.kind = Event::Kind::Received, .text = std::exchange(target->message, {}), .binary = target->messageBinary});
    }
}

// The server that closes first hears its own code back, and a close frame of the app that the server answers ends with the code of the server.
void NativeWebSocket::handleClose(const std::shared_ptr<Connection>& target, const std::string& payload) {
    if (payload.size() == 1) {
        refuse(target, WebSocketProtocol::kProtocolError, "The server sent a close frame of one byte, which holds no whole code.");
        return;
    }

    const int code = payload.empty() ? WebSocketProtocol::kNoStatus : (static_cast<unsigned char>(payload[0]) << 8U) | static_cast<unsigned char>(payload[1]);
    std::string reason = payload.size() > 2 ? payload.substr(2) : std::string{};
    if (target->closing) {
        finish(target, code, std::move(reason));
        hangUp(target);
        return;
    }

    target->closing = true;
    finish(target, code, std::move(reason));
    hangUpAfter(target, WebSocketProtocol::makeClose(code == WebSocketProtocol::kNoStatus ? WebSocketProtocol::kNormalClosure : code, {}));
}

// A message of the app counts in the bytes that wait to be written until the socket wrote it, while frames of the protocol do not.
void NativeWebSocket::write(const std::shared_ptr<Connection>& target, std::string frame, std::size_t counted) {
    target->buffered += counted;
    // clang-format off
    target->socket->sendAsync(std::move(frame), [target, counted](bool ok, const varn::socket::Error& error) {
        target->buffered -= counted;
        if (!ok && !target->finished) {
            fail(target, error.message, SocketFailure::toCode(error.code));
        }
    });
    // clang-format on
}

void NativeWebSocket::report(Connection& target, Event event) {
    if (!target.stopped) {
        target.sink(std::move(event));
    }
}

void NativeWebSocket::fail(const std::shared_ptr<Connection>& target, const std::string& reason, Failure::Code code) {
    report(*target, {.kind = Event::Kind::Failed, .text = "The WebSocket connection to \"" + target->url + "\" failed. " + reason, .failure = code});
    finish(target, WebSocketProtocol::kAbnormalClosure, {});
    hangUp(target);
}

// A frame that breaks the protocol or a message over the limit ends the connection with the code that says why, which the server hears unless the connection already closes.
void NativeWebSocket::refuse(const std::shared_ptr<Connection>& target, int code, const std::string& reason) {
    const Failure::Code failure = code == WebSocketProtocol::kMessageTooBig ? Failure::Code::TooLarge : Failure::Code::BadData;
    report(*target, {.kind = Event::Kind::Failed, .text = "The WebSocket connection to \"" + target->url + "\" failed. " + reason, .failure = failure});
    const bool closing = std::exchange(target->closing, true);
    finish(target, code, {});
    if (closing) {
        hangUp(target);
        return;
    }

    hangUpAfter(target, WebSocketProtocol::makeClose(code, {}));
}

void NativeWebSocket::finish(const std::shared_ptr<Connection>& target, int code, std::string reason) {
    if (std::exchange(target->finished, true)) {
        return;
    }

    report(*target, {.kind = Event::Kind::Closed, .text = std::move(reason), .code = code});
}

// A connect that has not settled is given up, so its callback never runs and the server sees the end of the connection at once.
void NativeWebSocket::hangUp(const std::shared_ptr<Connection>& target) {
    if (target->attempt) {
        target->attempt->cancel();
        target->attempt.reset();
    }

    if (target->socket) {
        target->socket->close();
    }
}

// The last frame gets a bounded time to leave, so a server that reads nothing never holds the socket open.
void NativeWebSocket::hangUpAfter(const std::shared_ptr<Connection>& target, std::string frame) {
    // clang-format off
    target->socket->sendAsync(std::move(frame), [target](bool, const varn::socket::Error&) {
        hangUp(target);
    });
    target->scheduler.mainLoop().postDelayed(kCloseTimeoutMs, [target] {
        hangUp(target);
    });
    // clang-format on
}

} // namespace haylen::net
