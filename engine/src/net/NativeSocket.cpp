#include "net/NativeSocket.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "net/SocketFailure.hpp"
#include "varn/runtime/Scheduler.h"
#include "varn/socket/SocketTransport.h"

namespace haylen::net {

NativeSocket::NativeSocket(varn::runtime::Scheduler& scheduler, const std::string& host, int port, const Socket::Options& options, Sink sink) : link(std::make_shared<Link>()) {
    link->sink = std::move(sink);
    const int timeoutMs = std::max(1, static_cast<int>(std::ceil(options.connectTimeout * 1000.0F)));

    // clang-format off
    auto connected = [target = link, withoutDelay = options.noDelay](std::shared_ptr<varn::socket::TcpConnection> socket, const varn::socket::Error& error) {
        target->attempt.reset();
        if (target->finished) {
            if (socket) {
                socket->close();
            }
            return;
        }

        if (!socket) {
            fail(*target, error.message, SocketFailure::toCode(error.code));
            return;
        }

        // The system refuses an option of a connection that the server already reset, which ends this socket alone.
        target->socket = std::move(socket);
        try {
            target->socket->setNoDelay(withoutDelay);
        } catch (const std::runtime_error& refused) {
            fail(*target, refused.what());
            return;
        }

        target->sink({.kind = Event::Kind::Opened});
        receive(target);
    };
    // clang-format on

    std::shared_ptr<varn::socket::ConnectAttempt> attempt;
    if (options.security != Socket::Security::Plain) {
        const bool verify = options.security == Socket::Security::Tls;
        attempt = varn::socket::SocketTransport::connectTlsAsync(scheduler, host, port, timeoutMs, verify, kMaxQueuedBytes, std::move(connected));
    } else {
        attempt = varn::socket::SocketTransport::connectAsync(scheduler, host, port, timeoutMs, kMaxQueuedBytes, std::move(connected));
    }

    // A connection that settled at once, such as one that the build cannot make, has no attempt left to cancel.
    if (!link->finished && !link->socket) {
        link->attempt = std::move(attempt);
    }
}

NativeSocket::~NativeSocket() {
    link->sink = {};
    finish(*link);
}

// An empty piece is the end of what the server sends, and the connection closes once both sides ended.
void NativeSocket::receive(const std::shared_ptr<Link>& target) {
    // clang-format off
    target->socket->receiveAsync(kReadSize, [target](bool ok, std::string data, const varn::socket::Error& error) {
        if (target->finished) {
            return;
        }

        if (!ok) {
            fail(*target, error.message, SocketFailure::toCode(error.code));
            return;
        }

        if (data.empty()) {
            target->remoteEnded = true;
            target->sink({.kind = Event::Kind::Ended});
            if (target->localEnded) {
                finish(*target);
            }
            return;
        }

        target->held += data.size();
        target->sink({.kind = Event::Kind::Received, .data = std::move(data)});
        target->paused = target->held >= kMaxHeldBytes;
        if (!target->paused) {
            receive(target);
        }
    });
    // clang-format on
}

// A connection that ended in this turn of the event loop has no socket left, and its closed event is on its way to the owner, which still counts the socket as open.
void NativeSocket::send(std::string bytes) {
    if (link->finished) {
        return;
    }

    const std::size_t size = bytes.size();
    link->waiting += size;
    // clang-format off
    link->socket->sendAsync(std::move(bytes), [target = link, size](bool ok, const varn::socket::Error& error) {
        target->waiting -= size;
        if (!ok && !target->finished) {
            fail(*target, error.message, SocketFailure::toCode(error.code));
        }
    });
    // clang-format on
}

void NativeSocket::shutdownSend() {
    if (link->finished) {
        return;
    }

    // clang-format off
    link->socket->shutdownSendAsync([target = link](bool ok, const varn::socket::Error& error) {
        if (target->finished) {
            return;
        }

        if (!ok) {
            fail(*target, error.message, SocketFailure::toCode(error.code));
            return;
        }

        target->localEnded = true;
        if (target->remoteEnded) {
            finish(*target);
        }
    });
    // clang-format on
}

void NativeSocket::flush() {
    if (link->socket) {
        link->socket->flush();
    }
}

void NativeSocket::resume() {
    link->held = 0;
    if (std::exchange(link->paused, false) && !link->finished) {
        receive(link);
    }
}

void NativeSocket::close() {
    finish(*link);
}

std::size_t NativeSocket::getBufferedAmount() const noexcept {
    return link->waiting;
}

void NativeSocket::fail(Link& target, const std::string& reason, Failure::Code code) {
    if (target.sink) {
        target.sink({.kind = Event::Kind::Failed, .data = reason, .failure = code});
    }

    finish(target);
}

void NativeSocket::finish(Link& target) {
    if (std::exchange(target.finished, true)) {
        return;
    }

    if (target.attempt) {
        target.attempt->cancel();
        target.attempt.reset();
    }

    if (target.socket) {
        target.socket->close();
        target.socket.reset();
    }

    target.waiting = 0;
    if (target.sink) {
        target.sink({.kind = Event::Kind::Closed});
    }
}

} // namespace haylen::net
