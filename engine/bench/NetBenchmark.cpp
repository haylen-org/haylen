#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <functional>
#include <memory>
#include <new>
#include <vector>

#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/Peer.hpp"

namespace haylen::bench {

// Times the steps of the network of a session on the local network, which carries every message through the plugin contract like every transport, with the allocations of each step, so the goals of the network guide, no allocation for each send or step once warm, show in the numbers.
class NetBenchmark final {
  public:
    // Counts the allocations of the whole process while a measurement runs, which the replaced global allocation functions report.
    class AllocationMeter final {
      public:
        static void reset() noexcept {
            count.store(0, std::memory_order_relaxed);
        }

        static void record() noexcept {
            count.fetch_add(1, std::memory_order_relaxed);
        }

        [[nodiscard]] static std::uint64_t getCount() noexcept {
            return count.load(std::memory_order_relaxed);
        }

      private:
        static inline std::atomic<std::uint64_t> count{0};
    };

    static int run() {
        std::printf("%-64s %12s %12s %8s\n", "Measurement", "Average us", "Allocations", "Runs");
        try {
            measureServer();
            measureMembers();
            measureMessages();
        } catch (const std::exception& error) {
            std::fprintf(stderr, "The benchmark failed: %s\n", error.what());
            return 1;
        }

        return 0;
    }

  private:
    static constexpr std::size_t kClients = 64;
    static constexpr std::size_t kMembers = 8;
    static constexpr std::size_t kMessages = 10000;
    static constexpr double kStepSeconds = 1.0 / 60.0;
    static constexpr int kWarmRuns = 8;

    // Runs the work once for each warm run, then times its runs and counts their allocations.
    static void measure(const char* name, int runs, const std::function<void()>& work) {
        for (int run = 0; run < kWarmRuns; ++run) {
            work();
        }

        AllocationMeter::reset();
        const auto start = std::chrono::steady_clock::now();
        for (int run = 0; run < runs; ++run) {
            work();
        }

        const double elapsed = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
        const double allocations = static_cast<double>(AllocationMeter::getCount()) / runs;
        std::printf("%-64s %12.3f %12.2f %8d\n", name, elapsed / runs, allocations, runs);
    }

    [[nodiscard]] static std::shared_ptr<net::LocalNetwork> makeNetwork() {
        return net::LocalNetwork::create({.latency = 0.03, .jitter = 0.01, .loss = 0.02F, .seed = 5});
    }

    // Reads every event of a peer, which the benchmark only counts.
    static void drain(const net::Peer& peer, std::uint64_t& events) {
        peer.receive([&events](const net::Peer::Event&) { ++events; });
    }

    // A server step of a match with a server: each client sends its input unreliably, and the server sends each client its state reliably.
    static void measureServer() {
        const std::shared_ptr<net::LocalNetwork> network = makeNetwork();
        const net::Peer server = network->addPeer(net::Peer::Role::Server);
        std::vector<net::Peer> clients;
        for (std::size_t index = 0; index < kClients; ++index) {
            clients.push_back(network->addPeer(net::Peer::Role::Client));
        }

        const std::vector<std::byte> input(16, std::byte{1});
        const std::vector<std::byte> state(256, std::byte{2});
        std::uint64_t events = 0;
        // clang-format off
        measure("step of a server with 64 clients, 16-byte inputs, 256-byte states", 600, [&] {
            for (const net::Peer& client : clients) {
                client.send(server.getLocalPlayer(), net::Peer::Channel::Unreliable, input);
                server.send(client.getLocalPlayer(), net::Peer::Channel::ReliableOrdered, state);
            }

            network->advance(kStepSeconds);
            drain(server, events);
            for (const net::Peer& client : clients) {
                drain(client, events);
            }
        });
        // clang-format on
    }

    // A step of a match of members that roll back: every member sends its input to every other.
    static void measureMembers() {
        const std::shared_ptr<net::LocalNetwork> network = makeNetwork();
        std::vector<net::Peer> members;
        for (std::size_t index = 0; index < kMembers; ++index) {
            members.push_back(network->addPeer(net::Peer::Role::Member));
        }

        const std::vector<std::byte> input(16, std::byte{3});
        std::uint64_t events = 0;
        // clang-format off
        measure("step of 8 members that send their 16-byte input to each other", 600, [&] {
            for (const net::Peer& member : members) {
                for (const net::Peer& other : members) {
                    if (other.getLocalPlayer() != member.getLocalPlayer()) {
                        member.send(other.getLocalPlayer(), net::Peer::Channel::Unreliable, input);
                    }
                }
            }

            network->advance(kStepSeconds);
            for (const net::Peer& member : members) {
                drain(member, events);
            }
        });
        // clang-format on
    }

    // Many messages of one step between two peers, which shows the cost of one message through the contract.
    static void measureMessages() {
        const std::shared_ptr<net::LocalNetwork> network = net::LocalNetwork::create({});
        const net::Peer server = network->addPeer(net::Peer::Role::Server);
        const net::Peer client = network->addPeer(net::Peer::Role::Client);
        const std::vector<std::byte> message(64, std::byte{4});
        std::uint64_t events = 0;
        // clang-format off
        measure("10000 messages of 64 bytes sent, carried and received", 60, [&] {
            for (std::size_t index = 0; index < kMessages; ++index) {
                client.send(server.getLocalPlayer(), net::Peer::Channel::ReliableUnordered, message);
            }

            network->advance(0.0);
            drain(server, events);
        });
        // clang-format on
    }
};

} // namespace haylen::bench

int main() {
    return haylen::bench::NetBenchmark::run();
}

// The standard names the replaceable allocation functions, so the benchmark replaces them here, and they only forward to the meter and to `malloc` and `free`. The array and nothrow forms are replaced too, since a sanitizer that replaces the forms a program leaves out would free its own allocations with the `free` of these, while the aligned forms keep their own pair.
void* operator new(std::size_t size) {
    haylen::bench::NetBenchmark::AllocationMeter::record();

    if (void* memory = std::malloc(size == 0 ? 1 : size)) {
        return memory;
    }

    throw std::bad_alloc();
}

void* operator new[](std::size_t size) {
    return operator new(size);
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    haylen::bench::NetBenchmark::AllocationMeter::record();
    return std::malloc(size == 0 ? 1 : size);
}

void* operator new[](std::size_t size, const std::nothrow_t& tag) noexcept {
    return operator new(size, tag);
}

void operator delete(void* memory) noexcept {
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}

void operator delete[](void* memory) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, std::size_t) noexcept {
    std::free(memory);
}

void operator delete(void* memory, const std::nothrow_t&) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, const std::nothrow_t&) noexcept {
    std::free(memory);
}
