#include "gpu/direct3d/ShaderCompiler.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

namespace haylen::gpu::direct3d {

using Microsoft::WRL::ComPtr;

ShaderCompiler::ShaderCompiler(bool debug, const std::optional<PipelineFile::Location>& location, Api api) : library(getLibrary()), flags(debug ? D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION : D3DCOMPILE_OPTIMIZATION_LEVEL3), cache(location, describe(debug, api)) {}

// The bytecode runs on every GPU and driver, so only what the compiler puts in it tells two files apart.
PipelineFile::Driver ShaderCompiler::describe(bool debug, Api api) {
    return {.api = api, .adapter = "d3dcompiler_47", .version = debug ? "debug" : "optimized"};
}

// A library that fails to load leaves nothing behind, so the next compiler tries again.
const ShaderCompiler::Library& ShaderCompiler::getLibrary() {
    static const Library* const loaded = loadLibrary();
    return *loaded;
}

const ShaderCompiler::Library* ShaderCompiler::loadLibrary() {
    const HMODULE handle = LoadLibraryExW(L"d3dcompiler_47.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (handle == nullptr) {
        throw std::runtime_error("The shader compiler of Direct3D, \"d3dcompiler_47.dll\", is missing from the system.");
    }

    const auto compileFunction = reinterpret_cast<pD3DCompile>(reinterpret_cast<void*>(GetProcAddress(handle, "D3DCompile")));
    const auto blobFunction = reinterpret_cast<CreateBlob>(reinterpret_cast<void*>(GetProcAddress(handle, "D3DCreateBlob")));
    if (compileFunction == nullptr || blobFunction == nullptr) {
        FreeLibrary(handle);
        throw std::runtime_error("The shader compiler of Direct3D, \"d3dcompiler_47.dll\", lacks the functions \"D3DCompile\" and \"D3DCreateBlob\".");
    }

    return new Library{.compile = compileFunction, .createBlob = blobFunction};
}

// The key holds the profile and the entry point before the source, each ending in a null character, so `run` reads all three back from it.
std::string ShaderCompiler::makeKey(const Device::StageCode& stage) {
    std::string key;
    key.reserve(stage.profile.size() + stage.entry.size() + stage.source.size() + 2);
    key.append(stage.profile).push_back('\0');
    key.append(stage.entry).push_back('\0');
    key.append(stage.source);
    return key;
}

ComPtr<ID3DBlob> ShaderCompiler::compile(const Device::StageCode& stage, std::string_view label) {
    if (!stage.bytecode.empty()) {
        ComPtr<ID3DBlob> code;
        if (FAILED(library.createBlob(stage.bytecode.size(), code.GetAddressOf()))) {
            throw std::runtime_error(std::format("The graphics device found no memory for the bytecode of the shader \"{}\".", label));
        }

        std::memcpy(code->GetBufferPointer(), stage.bytecode.data(), stage.bytecode.size());
        return code;
    }

    const std::string key = makeKey(stage);
    std::optional<Prepared> prepared;
    {
        const std::scoped_lock lock(mutex);
        const auto found = started.find(key);
        if (found != started.end()) {
            prepared = std::move(found->second);
            started.erase(found);
        }
    }

    // A prepared compilation that waits behind others in the queue compiles here, so the frame waits only for its own program.
    const bool waits = prepared.has_value() && !queue.withdraw(prepared->ticket);
    Result result = waits ? prepared->result.get() : obtain(library, flags, key, *cache.getShared());
    if (result.code == nullptr) {
        throw std::runtime_error(std::format("The shader \"{}\" does not compile for Direct3D: {}", label, result.error));
    }

    return std::move(result.code);
}

ShaderCompiler::Result ShaderCompiler::obtain(const Library& functions, UINT options, const std::string& key, CodeCache::Shared& kept) {
    PipelineKey stage;
    stage.mix(key);
    if (const std::optional<CodeStore::Code> code = kept.store.find(stage)) {
        Result result;
        if (SUCCEEDED(functions.createBlob(code->bytes.size(), result.code.GetAddressOf()))) {
            std::memcpy(result.code->GetBufferPointer(), code->bytes.data(), code->bytes.size());
            kept.tally.record(true);
            return result;
        }
    }

    Result result = run(functions, options, key);
    if (result.code != nullptr) {
        const auto* bytes = static_cast<const std::byte*>(result.code->GetBufferPointer());
        kept.store.add(stage, {.bytes = {bytes, bytes + result.code->GetBufferSize()}});
        kept.tally.record(false);
    }

    return result;
}

ShaderCompiler::Result ShaderCompiler::run(const Library& functions, UINT options, const std::string& key) {
    const std::size_t entryStart = key.find('\0') + 1;
    const std::size_t sourceStart = key.find('\0', entryStart) + 1;
    const char* profile = key.c_str();
    const char* entry = key.c_str() + entryStart;
    const char* source = key.c_str() + sourceStart;

    Result result;
    ComPtr<ID3DBlob> errors;
    const HRESULT status = functions.compile(source, key.size() - sourceStart, nullptr, nullptr, nullptr, entry, profile, options, 0, result.code.GetAddressOf(), errors.GetAddressOf());
    if (SUCCEEDED(status)) {
        return result;
    }

    result.code.Reset();
    result.error = errors != nullptr ? std::string(static_cast<const char*>(errors->GetBufferPointer()), errors->GetBufferSize()) : std::format("the compiler failed with the error 0x{:08X}.", static_cast<unsigned long>(status));
    return result;
}

Device::Preparation ShaderCompiler::prepare(const Device::ProgramDesc& desc) {
    std::vector<std::shared_future<Result>> compilations;
    start(desc.vertex, compilations);
    start(desc.fragment, compilations);
    start(desc.compute, compilations);

    // clang-format off
    return Device::Preparation([compilations = std::move(compilations)] {
        return std::ranges::all_of(compilations, [](const std::shared_future<Result>& compilation) { return compilation.wait_for(std::chrono::seconds(0)) == std::future_status::ready; });
    });
    // clang-format on
}

// The library outlives every compiler, so a compilation that runs while its compiler goes away finishes on its thread without keeping the compiler, and the queue of the compiler drops the ones that wait.
void ShaderCompiler::start(const Device::StageCode& stage, std::vector<std::shared_future<Result>>& compilations) {
    if (!stage.bytecode.empty() || stage.source.empty()) {
        return;
    }

    std::string key = makeKey(stage);
    auto task = std::make_shared<std::packaged_task<Result()>>();
    {
        const std::scoped_lock lock(mutex);
        if (const auto found = started.find(key); found != started.end()) {
            compilations.push_back(found->second.result);
            return;
        }

        // clang-format off
        *task = std::packaged_task<Result()>([&functions = library, options = flags, kept = cache.getShared(), key] {
            return obtain(functions, options, key, *kept);
        });
        // clang-format on
        const std::uint64_t ticket = queue.post([task] { (*task)(); });
        const auto added = started.emplace(std::move(key), Prepared{.result = task->get_future().share(), .ticket = ticket}).first;
        compilations.push_back(added->second.result);
    }
}

} // namespace haylen::gpu::direct3d
