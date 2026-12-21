#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/Peer.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkTable.hpp"
#include "support/BenchmarkProgram.hpp"

namespace haylen::bench {

// Times the steps of the network of a session on the local network, which carries every message through the plugin contract like every transport, with the allocations of each step, so the goals of the network guide, no allocation for each send or step once warm, show in the numbers. It also times how long Lua takes to decode the state of a match of 64 players that a game server sends, with `string.unpack`, a byte reader and MessagePack.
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
        BenchmarkTable::printTitles("Measurement", std::array{kAllocations});
        try {
            measureServer();
            measureMembers();
            measureMessages();
        } catch (const std::exception& error) {
            std::fprintf(stderr, "The benchmark failed: %s\n", error.what());
            return 1;
        }

        return measureLuaDecoding();
    }

  private:
    static constexpr std::size_t kClients = 64;
    static constexpr std::size_t kMembers = 8;
    static constexpr std::size_t kMessages = 10000;
    static constexpr double kStepSeconds = 1.0 / 60.0;
    static constexpr int kWarmRuns = 8;
    static constexpr std::string_view kAllocations = "Allocations";

    // The Lua that builds the state of 64 players in binary and in MessagePack, and the functions that decode it, each 100 times for one run.
    static constexpr std::string_view kDecoding = R"(
        local collections = require('haylen.collections')
        local net = require('haylen.net')

        local writer = collections.newByteWriter()
        local players = {}
        writer:writeVarint(64)
        for id = 1, 64 do
            local player = {id = id, x = id * 1.5, y = 2.0, z = -id * 0.5, health = 100 - id, flags = id % 4, name = string.format('Player %05d', id)}
            players[id] = player
            writer:writeU32(player.id)
            writer:writeF32(player.x)
            writer:writeF32(player.y)
            writer:writeF32(player.z)
            writer:writeU8(player.health)
            writer:writeU8(player.flags)
            writer:writeVarint(#player.name)
            writer:writeBytes(player.name)
        end

        binaryState = writer:toString()
        packedState = net.encodeMessagePack(players)

        function decodeWithUnpack()
            for _ = 1, 100 do
                local count, position = string.unpack('<I1', binaryState)
                local decoded = {}
                for index = 1, count do
                    local id, x, y, z, health, flags, length
                    id, x, y, z, health, flags, length, position = string.unpack('<I4fffI1I1I1', binaryState, position)
                    local name = binaryState:sub(position, position + length - 1)
                    position = position + length
                    decoded[index] = {id = id, x = x, y = y, z = z, health = health, flags = flags, name = name}
                end
            end
        end

        function decodeWithReader()
            for _ = 1, 100 do
                local reader = collections.newByteReader(binaryState)
                local count = reader:readVarint()
                local decoded = {}
                for index = 1, count do
                    local player = {id = reader:readU32(), x = reader:readF32(), y = reader:readF32(), z = reader:readF32(), health = reader:readU8(), flags = reader:readU8()}
                    player.name = reader:readBytes(reader:readVarint())
                    decoded[index] = player
                end
            end
        end

        function decodeWithMessagePack()
            for _ = 1, 100 do
                local decoded = net.decodeMessagePack(packedState)
            end
        end
    )";

    // Runs the work once for each warm run, then times its runs and counts their allocations.
    // Times each run on its own after the warm runs, with the allocations of one run as a column of its own, since a session of players allocates nothing in a step once it warmed up.
    static void measure(const char* name, int runs, const std::function<void()>& work) {
        for (int run = 0; run < kWarmRuns; ++run) {
            work();
        }

        std::vector<double> milliseconds;
        milliseconds.reserve(static_cast<std::size_t>(runs));
        AllocationMeter::reset();
        for (int run = 0; run < runs; ++run) {
            const auto start = std::chrono::steady_clock::now();
            work();
            milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        }

        const double allocations = static_cast<double>(AllocationMeter::getCount()) / runs;
        const std::array<BenchmarkTable::Column, 1> columns{{{kAllocations, std::format("{:.2f}", allocations)}}};
        BenchmarkTable::addRow(name, milliseconds, columns);
    }

    static void runLua(core::Engine& engine, std::string_view source) {
        lua::Runtime::runChunk(engine.getService<lua::ScriptPlugin>().getState(), std::string(source), "=benchmark");
    }

    // Plays a Lua app on the headless platform and times its decoding of the state of a match, 100 states for each run.
    static int measureLuaDecoding() {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-net-benchmark");
        std::map<std::string, std::vector<std::uint8_t>> files;
        const std::string_view manifest = R"({"name": "Net Benchmark", "identifier": "com.haylen.app.netbenchmark"})";
        files.insert_or_assign("haylen.json", std::vector<std::uint8_t>(manifest.begin(), manifest.end()));
        files.insert_or_assign("source/main.lua", std::vector<std::uint8_t>());
        const auto package = std::make_shared<io::MemoryPackage>("net-benchmark", std::move(files));
        core::Engine& engine = app.play(package, [] { return std::make_unique<lua::Application>(); });

        std::string failure;
        try {
            runLua(engine, kDecoding);
            measure("100 states of 64 players decoded in Lua with string.unpack", 20, [&engine] { runLua(engine, "decodeWithUnpack()"); });
            measure("100 states of 64 players decoded in Lua with a byte reader", 20, [&engine] { runLua(engine, "decodeWithReader()"); });
            measure("100 states of 64 players decoded from MessagePack", 20, [&engine] { runLua(engine, "decodeWithMessagePack()"); });
        } catch (const std::exception& error) {
            failure = error.what();
        }

        if (failure.empty() && engine.getError() != nullptr) {
            failure = engine.getError()->what();
        }

        engine.stop();
        if (!failure.empty()) {
            std::fprintf(stderr, "The benchmark failed: %s\n", failure.c_str());
            return 1;
        }

        return 0;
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

int BenchmarkProgram::run(int, char**) {
    return NetBenchmark::run();
}

} // namespace haylen::bench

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
