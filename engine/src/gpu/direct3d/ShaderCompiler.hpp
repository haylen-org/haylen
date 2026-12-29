#pragma once

#include <d3dcompiler.h>
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

#include "gpu/CodeCache.hpp"
#include "gpu/direct3d/Bytecode.hpp"
#include "gpu/direct3d/CompileQueue.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::direct3d {

// Compiles the HLSL of shader packages into the bytecode of shader model 5.0, which Direct3D 11 runs and Direct3D 12 runs on a driver without shader model 6.1, through `D3DCompile` of the system library `d3dcompiler_47.dll`, which the first compiler of the process loads and nothing unloads, since the threads that compile with it may outlive every compiler. Programs prepared ahead compile on the threads of its `CompileQueue`, and the frame thread takes their bytecode when it makes the program, waiting only for a compilation of that program that runs and compiling one that did not start itself. Every method may run on any thread.
class ShaderCompiler final {
  public:
    // Loads the compiler, which keeps debug information in the bytecode for GPU debuggers when `debug` is on, and the bytecode that an earlier run of the app kept for the device of the API. Throws `std::runtime_error` when the system lacks it.
    ShaderCompiler(bool debug, const std::optional<PipelineFile::Location>& location, Api api);
    ShaderCompiler(const ShaderCompiler&) = delete;
    ShaderCompiler& operator=(const ShaderCompiler&) = delete;
    ~ShaderCompiler() = default;

    // The bytecode of a stage, which the stage brings itself, an earlier run kept or the compiler makes from its source. Throws `std::runtime_error` with the messages of the compiler when the source does not compile.
    [[nodiscard]] Bytecode compile(const Device::StageCode& stage, std::string_view label);

    // Starts compiling every stage of the program on the threads of the compiler, unless they compile already, and returns the preparation that ends with the last of them. A compilation holds only the function of the library, the flags and the bytecode that the compiler keeps, never the compiler, so the compilations that did not start when the compiler goes away never run.
    [[nodiscard]] Device::Preparation prepare(const Device::ProgramDesc& desc);

    // Writes the bytecode into its file on the queue of writes once the compiler made some since the last write.
    void keep(core::SerialQueue& writes) {
        cache.keep(writes);
    }

    // How many stages the compiler made and how many an earlier run kept.
    [[nodiscard]] Device::PipelineCounts getCounts() const noexcept {
        return cache.getCounts();
    }

  private:
    struct Result {
        Bytecode code;
        std::string error;
    };

    // A compilation that `prepare` started, with the ticket of its job in the queue.
    struct Prepared {
        std::shared_future<Result> result;
        std::uint64_t ticket = 0;
    };

    [[nodiscard]] static std::string makeKey(const Device::StageCode& stage);
    void start(const Device::StageCode& stage, std::vector<std::shared_future<Result>>& compilations);

    // The function `D3DCompile` of the compiler library, which stays loaded until the process ends.
    [[nodiscard]] static pD3DCompile getFunction();
    [[nodiscard]] static Result run(pD3DCompile function, UINT options, const std::string& key);
    [[nodiscard]] static Result obtain(pD3DCompile function, UINT options, const std::string& key, CodeCache::Shared& kept);
    [[nodiscard]] static PipelineFile::Driver describe(bool debug, Api api);
    [[nodiscard]] static pD3DCompile loadFunction();

    pD3DCompile function;
    UINT flags = 0;
    CodeCache cache;
    std::mutex mutex;
    // The compilations that `prepare` started, under the profile, entry point and source of the stage they compile, until a program takes them.
    std::unordered_map<std::string, Prepared> started;
    CompileQueue queue{std::max(std::thread::hardware_concurrency() / 2, 1U)};
};

} // namespace haylen::gpu::direct3d
