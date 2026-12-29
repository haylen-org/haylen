#include <windows.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "gpu/direct3d/Bytecode.hpp"
#include "gpu/direct3d/ShaderCompiler.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/gpu/PipelineFile.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::gpu::direct3d {

class ShaderCompilerTest : public ::testing::Test {
  protected:
    // The iterations of the unrolled loop of a stage that takes the compiler about two seconds, within the 1024 iterations that the compiler unrolls at most.
    static constexpr int kUnrolled = 1000;

    // A stage that differs from every other index, so each one compiles on its own.
    [[nodiscard]] static std::string makeSlowSource(int index) {
        return std::format("float4 main(float4 position : POSITION) : SV_Position {{ float4 value = position; [unroll] for (int step = 0; step < {}; ++step) {{ value = sin(value * {}.0 + step); }} return value; }}", kUnrolled, index + 1);
    }

    // A small stage that differs from every other index.
    [[nodiscard]] static std::string makeSource(int index) {
        return std::format("float4 main(float4 position : POSITION) : SV_Position {{ return position * {}.0; }}", index + 1);
    }

    [[nodiscard]] static std::vector<std::byte> toBytes(const Bytecode& code) {
        return {code.getData(), code.getData() + code.getSize()};
    }

    // The processor time of the process, which only the threads of the compiler spend while the test sleeps.
    [[nodiscard]] static std::chrono::milliseconds getProcessorTime() {
        FILETIME created{};
        FILETIME exited{};
        FILETIME kernel{};
        FILETIME user{};
        EXPECT_TRUE(GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user));
        return std::chrono::milliseconds((toTicks(kernel) + toTicks(user)) / 10'000);
    }

    // The ticks of 100 nanoseconds that a time of the system holds.
    [[nodiscard]] static std::uint64_t toTicks(const FILETIME& time) {
        return (static_cast<std::uint64_t>(time.dwHighDateTime) << 32U) | time.dwLowDateTime;
    }

    // Waits until the process spends almost no processor time and returns how long that took, or the bound when it never fell idle.
    [[nodiscard]] static std::chrono::milliseconds waitUntilIdle(std::chrono::seconds bound) {
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < bound) {
            const std::chrono::milliseconds before = getProcessorTime();
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            if (getProcessorTime() - before < std::chrono::milliseconds(25)) {
                return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
            }
        }

        return bound;
    }
};

// The frame thread and the threads that compile pipelines hold the bytecode of one stage at once, and each of them takes and lets go of it whenever it wants.
TEST_F(ShaderCompilerTest, SharesTheBytecodeOfAStageBetweenThreads) {
    static constexpr int kThreads = 4;
    static constexpr int kCopies = 500'000;
    const std::string source = makeSource(0);
    ShaderCompiler compiler(false, std::nullopt, Api::Direct3D11);
    const Bytecode code = compiler.compile({.source = source, .entry = "main", .profile = "vs_5_0"}, "shared");
    const std::vector<std::byte> bytes = toBytes(code);
    std::vector<std::thread> holders;
    for (int thread = 0; thread < kThreads; ++thread) {
        // clang-format off
        holders.emplace_back([&code] {
            for (int copy = 0; copy < kCopies; ++copy) {
                const Bytecode held = code;
                static_cast<void>(held.getSize());
            }
        });
        // clang-format on
    }

    for (std::thread& holder : holders) {
        holder.join();
    }

    EXPECT_EQ(toBytes(code), bytes);
}

// The bytecode of a compilation that no program took goes with its compiler, while the system library stays loaded for the next one.
TEST_F(ShaderCompilerTest, ReleasesTheBytecodeThatNoProgramTookWhileItsLibraryStays) {
    static constexpr std::string_view kSource = "float4 main() : SV_Position { return float4(0.0, 0.0, 0.0, 1.0); }";
    static constexpr std::chrono::seconds kCompileTime{2};
    for (int round = 0; round < 4; ++round) {
        auto compiler = std::make_unique<ShaderCompiler>(false, std::nullopt, Api::Direct3D11);
        static_cast<void>(compiler->prepare({.vertex = {.source = kSource, .entry = "main", .profile = "vs_5_0"}}));
        std::this_thread::sleep_for(kCompileTime);
        compiler.reset();
    }

    SUCCEED();
}

// The bytecode that a compiler made reaches the compiler of the next run without a compilation, for the stages that a program prepared and those that it asked for at once, and a compiler with other flags takes none of it.
TEST_F(ShaderCompilerTest, TakesTheBytecodeThatAnEarlierRunKept) {
    const test::TemporaryDirectory folder;
    const PipelineFile::Location location{.folder = folder.getPath(), .build = "1"};
    const std::array<std::string, 2> sources{makeSource(0), makeSource(1)};
    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    core::SerialQueue queue{jobs, core::JobSystem::Pool::Io};
    std::vector<std::byte> made;
    {
        ShaderCompiler compiler(false, location, Api::Direct3D11);
        static_cast<void>(compiler.prepare({.vertex = {.source = sources[0], .entry = "main", .profile = "vs_5_0"}}));
        for (const std::string& source : sources) {
            made = toBytes(compiler.compile({.source = source, .entry = "main", .profile = "vs_5_0"}, "kept"));
        }

        EXPECT_EQ(compiler.getCounts(), (Device::PipelineCounts{.compiled = 2, .restored = 0}));
        compiler.keep(queue);
        EXPECT_FALSE(queue.drain());
    }

    ShaderCompiler next(false, location, Api::Direct3D11);
    static_cast<void>(next.prepare({.vertex = {.source = sources[0], .entry = "main", .profile = "vs_5_0"}}));
    ASSERT_FALSE(next.compile({.source = sources[0], .entry = "main", .profile = "vs_5_0"}, "kept").isEmpty());
    EXPECT_EQ(toBytes(next.compile({.source = sources[1], .entry = "main", .profile = "vs_5_0"}, "kept")), made);
    EXPECT_EQ(next.getCounts(), (Device::PipelineCounts{.compiled = 0, .restored = 2}));

    ShaderCompiler debugging(true, location, Api::Direct3D11);
    ASSERT_FALSE(debugging.compile({.source = sources[0], .entry = "main", .profile = "vs_5_0"}, "kept").isEmpty());
    EXPECT_EQ(debugging.getCounts(), (Device::PipelineCounts{.compiled = 1, .restored = 0}));
}

// The compiler hands the program of a stage that does not compile the label of the program and the messages that say why.
TEST_F(ShaderCompilerTest, ReportsTheErrorsOfAShaderThatDoesNotCompile) {
    ShaderCompiler compiler(false, std::nullopt, Api::Direct3D11);
    try {
        static_cast<void>(compiler.compile({.source = "float4 main() : SV_Target0 { return missing; }", .entry = "main", .profile = "ps_5_0"}, "haylen-test-broken"));
        FAIL() << "The broken shader compiled.";
    } catch (const std::runtime_error& error) {
        EXPECT_NE(std::string(error.what()).find("The shader \"haylen-test-broken\" does not compile for Direct3D"), std::string::npos) << error.what();
        EXPECT_NE(std::string(error.what()).find("missing"), std::string::npos) << error.what();
    }
}

// A compilation holds the library and never the compiler, so a compiler that goes away while its threads compile drops every compilation that waits, and the threads fall idle once the ones that run finish, as when a device goes away with an app that restarts.
TEST_F(ShaderCompilerTest, DropsTheCompilationsThatWaitOnceItGoes) {
    const int threads = static_cast<int>(std::max(std::thread::hardware_concurrency() / 2, 1U));
    std::vector<std::string> sources;
    for (int index = 0; index <= threads * 8; ++index) {
        sources.push_back(makeSlowSource(index));
    }

    auto compiler = std::make_shared<ShaderCompiler>(false, std::nullopt, Api::Direct3D11);
    const auto single = std::chrono::steady_clock::now();
    ASSERT_FALSE(compiler->compile({.source = sources.back(), .entry = "main", .profile = "vs_5_0"}, "slow").isEmpty());
    const auto once = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - single);
    sources.pop_back();

    for (const std::string& source : sources) {
        static_cast<void>(compiler->prepare({.vertex = {.source = source, .entry = "main", .profile = "vs_5_0"}}));
    }

    compiler.reset();
    const std::chrono::milliseconds idle = waitUntilIdle(std::chrono::seconds(120));
    EXPECT_LT(idle, once * 3 + std::chrono::seconds(1)) << "The compilations of a compiler that went away ran on for " << idle.count() << " ms, while one takes " << once.count() << " ms.";
}

} // namespace haylen::gpu::direct3d
