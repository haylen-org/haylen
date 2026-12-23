#include "gpu/d3d12/PipelineLibrary.hpp"

#include <format>
#include <string>

#include "core/WideText.hpp"
#include "gpu/direct3d/HResult.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/SerialQueue.hpp"

namespace haylen::gpu::d3d12 {

using direct3d::HResult;
using Microsoft::WRL::ComPtr;

PipelineLibrary::PipelineLibrary(ID3D12Device& owner, IDXGIAdapter1& adapter, const std::optional<PipelineFile::Location>& location) : device(owner), file(location, describe(adapter)) {
    if (file.isEnabled()) {
        open();
    }
}

// A write that runs reads the library, so the file ends it before the library goes away.
PipelineLibrary::~PipelineLibrary() {
    file.close();
}

// The version of the driver is the one that the adapter reports for the interface of DXGI, which every driver of Windows answers.
PipelineFile::Driver PipelineLibrary::describe(IDXGIAdapter1& adapter) {
    DXGI_ADAPTER_DESC1 description{};
    HResult::check(adapter.GetDesc1(&description), "read the description of the GPU");
    LARGE_INTEGER version{};
    HResult::check(adapter.CheckInterfaceSupport(__uuidof(IDXGIDevice), &version), "read the version of the driver");
    return {.api = Api::Direct3D12, .adapter = std::format("{:08x}-{:08x}-{:08x}-{:08x}", description.VendorId, description.DeviceId, description.SubSysId, description.Revision), .version = std::format("{:016x}", static_cast<std::uint64_t>(version.QuadPart))};
}

// Direct3D refuses the library of another driver or adapter itself, and the device then starts an empty one, as the first run of an app does.
void PipelineLibrary::open() {
    D3D12_FEATURE_DATA_SHADER_CACHE support{};
    ComPtr<ID3D12Device1> libraries;
    if (FAILED(device.CheckFeatureSupport(D3D12_FEATURE_SHADER_CACHE, &support, sizeof(support))) || (support.SupportFlags & D3D12_SHADER_CACHE_SUPPORT_LIBRARY) == 0 || FAILED(device.QueryInterface(IID_PPV_ARGS(libraries.GetAddressOf())))) {
        return;
    }

    bytes = file.read();
    if (!bytes.empty() && SUCCEEDED(libraries->CreatePipelineLibrary(bytes.data(), bytes.size(), IID_PPV_ARGS(library.GetAddressOf())))) {
        return;
    }

    bytes.clear();
    library.Reset();
    const HRESULT result = libraries->CreatePipelineLibrary(nullptr, 0, IID_PPV_ARGS(library.GetAddressOf()));
    if (FAILED(result)) {
        core::Log::info("Direct3D 12 keeps no compiled pipelines for the next start, because {}.", HResult::describe(result));
    }
}

// The driver compiles outside of the lock, so the pipelines of the frame thread and of the workers compile at the same time. Direct3D refuses a second pipeline under a key, which two threads that compile the same one reach, and the first one stays.
template <typename Load, typename Create> ComPtr<ID3D12PipelineState> PipelineLibrary::obtain(const PipelineKey& key, std::string_view label, Load&& load, Create&& create) {
    const std::wstring name = core::WideText::toWide(key.toText());
    ComPtr<ID3D12PipelineState> state;
    if (library != nullptr) {
        const std::scoped_lock lock(mutex);
        if (SUCCEEDED(load(name.c_str(), IID_PPV_ARGS(state.GetAddressOf())))) {
            tally.record(true);
            return state;
        }
    }

    state.Reset();
    HResult::check(create(IID_PPV_ARGS(state.GetAddressOf())), std::format("create the pipeline \"{}\"", label));
    tally.record(false);
    if (library != nullptr) {
        const std::scoped_lock lock(mutex);
        static_cast<void>(library->StorePipeline(name.c_str(), state.Get()));
    }

    return state;
}

ComPtr<ID3D12PipelineState> PipelineLibrary::make(const PipelineKey& key, const D3D12_GRAPHICS_PIPELINE_STATE_DESC& description, std::string_view label) {
    // clang-format off
    return obtain(key, label, [&](const wchar_t* name, const IID& type, void** state) {
        return library->LoadGraphicsPipeline(name, &description, type, state);
    }, [&](const IID& type, void** state) {
        return device.CreateGraphicsPipelineState(&description, type, state);
    });
    // clang-format on
}

ComPtr<ID3D12PipelineState> PipelineLibrary::make(const PipelineKey& key, const D3D12_COMPUTE_PIPELINE_STATE_DESC& description, std::string_view label) {
    // clang-format off
    return obtain(key, label, [&](const wchar_t* name, const IID& type, void** state) {
        return library->LoadComputePipeline(name, &description, type, state);
    }, [&](const IID& type, void** state) {
        return device.CreateComputePipelineState(&description, type, state);
    });
    // clang-format on
}

ComPtr<ID3D12PipelineState> PipelineLibrary::make(const PipelineKey& key, const D3D12_PIPELINE_STATE_STREAM_DESC& description, std::string_view label) {
    ComPtr<ID3D12Device2> streams;
    HResult::check(device.QueryInterface(IID_PPV_ARGS(streams.GetAddressOf())), "reach the pipelines of several views of Direct3D 12");
    // clang-format off
    return obtain(key, label, [&](const wchar_t* name, const IID& type, void** state) {
        return library->LoadPipeline(name, &description, type, state);
    }, [&](const IID& type, void** state) {
        return streams->CreatePipelineState(&description, type, state);
    });
    // clang-format on
}

std::vector<std::byte> PipelineLibrary::serialize() {
    const std::scoped_lock lock(mutex);
    std::vector<std::byte> written(library->GetSerializedSize());
    HResult::check(library->Serialize(written.data(), written.size()), "keep the compiled pipelines for the next start");
    return written;
}

void PipelineLibrary::keep(core::SerialQueue& queue) {
    const std::uint64_t compiled = tally.getCounts().compiled;
    if (library == nullptr || compiled == kept) {
        return;
    }

    kept = compiled;
    file.write(queue, [this] { return serialize(); });
}

} // namespace haylen::gpu::d3d12
