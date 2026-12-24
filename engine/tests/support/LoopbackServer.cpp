#include "support/LoopbackServer.hpp"

#include <gtest/gtest.h>

#include <exception>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "varn/runtime/EventLoop.h"
#include "varn/runtime/Scheduler.h"
#include "varn/socket/SocketTransport.h"

namespace haylen::test {

// The resolver of the address runs on the I/O pool, so the scheduler keeps one worker in each pool, which starts only for it.
LoopbackServer::LoopbackServer(Handler connectionHandler) : handler(std::move(connectionHandler)), scheduler(std::make_unique<varn::runtime::Scheduler>(varn::runtime::Scheduler::Options{.taskThreads = 1, .ioThreads = 1})), loopThread([this] { runLoop(); }) {
    // clang-format off
    const bool listening = LoopbackPeer::runOnLoop(*scheduler, [this](std::function<void(bool)> done) {
        varn::socket::SocketTransport::listenAsync(*scheduler, "127.0.0.1", 0, {}, [this, done = std::move(done)](std::shared_ptr<varn::socket::TcpListener> opened, const varn::socket::Error&) {
            if (!opened) {
                done(false);
                return;
            }

            listener = std::move(opened);
            port = listener->endpoint().port.value_or(0);
            acceptNext();
            done(true);
        });
    });
    // clang-format on

    if (!listening) {
        stopping = true;
        loopThread.join();
        throw std::runtime_error("The loopback server of the test could not listen on 127.0.0.1.");
    }
}

// The listener closes first, so no connection arrives while the handlers end. Closing the peers ends every read that waits for a client.
LoopbackServer::~LoopbackServer() {
    // clang-format off
    std::ignore = LoopbackPeer::runOnLoop(*scheduler, [this](std::function<void(bool)> done) {
        listener->close();
        done(true);
    });
    // clang-format on

    std::vector<std::shared_ptr<LoopbackPeer>> open;
    {
        const std::scoped_lock lock(mutex);
        open = peers;
    }

    for (const std::shared_ptr<LoopbackPeer>& peer : open) {
        peer->close();
    }

    for (std::thread& thread : handlers) {
        thread.join();
    }

    stopping = true;
    loopThread.join();
}

std::string LoopbackServer::getUrl(std::string_view scheme, std::string_view path) const {
    return std::string(scheme) + "://127.0.0.1:" + std::to_string(port) + std::string(path);
}

// The scheduler runs on the calling thread here, and each attempt waits a bounded time for the answer of its listen.
int LoopbackServer::findRefusedPort() {
    varn::runtime::Scheduler probe(varn::runtime::Scheduler::Options{.taskThreads = 1, .ioThreads = 1});
    for (int candidate = kFirstRefusedPort; candidate < kFirstEphemeralPort; ++candidate) {
        std::optional<bool> free;
        // clang-format off
        varn::socket::SocketTransport::listenAsync(probe, "127.0.0.1", candidate, {}, [&free](std::shared_ptr<varn::socket::TcpListener> opened, const varn::socket::Error&) {
            free = opened != nullptr;
            if (opened) {
                opened->close();
            }
        });
        // clang-format on

        const auto deadline = std::chrono::steady_clock::now() + kListenWait;
        while (!free && std::chrono::steady_clock::now() < deadline) {
            std::ignore = probe.poll(kPollBudget);
        }

        if (free.value_or(false)) {
            return candidate;
        }
    }

    throw std::runtime_error("No port from " + std::to_string(kFirstRefusedPort) + " to " + std::to_string(kFirstEphemeralPort - 1) + " is free on 127.0.0.1 for a refused address.");
}

void LoopbackServer::runLoop() {
    while (!stopping) {
        const varn::runtime::EventLoop::PollResult result = scheduler->poll(kPollBudget);
        if (!result.ran) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
}

// Runs on the event loop, which accepts one connection at a time and asks for the next once a handler took it.
void LoopbackServer::acceptNext() {
    // clang-format off
    listener->acceptAsync([this](std::shared_ptr<varn::socket::TcpConnection> connection, const varn::socket::Error&) {
        if (!connection) {
            return;
        }

        const auto peer = std::make_shared<LoopbackPeer>(*scheduler, std::move(connection));
        {
            const std::scoped_lock lock(mutex);
            peers.push_back(peer);
            handlers.emplace_back([this, peer] { serve(peer); });
        }

        acceptNext();
    });
    // clang-format on
}

void LoopbackServer::serve(const std::shared_ptr<LoopbackPeer>& peer) {
    try {
        handler(*peer);
    } catch (const std::exception& error) {
        ADD_FAILURE() << "The loopback server of the test failed to serve a connection: " << error.what();
    }

    peer->close();
}

} // namespace haylen::test
