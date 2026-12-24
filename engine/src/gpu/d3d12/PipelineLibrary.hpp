#pragma once

#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <string_view>
#include <vector>

#include "gpu/PipelineKey.hpp"
#include "gpu/PipelineTally.hpp"
#include "haylen/gpu/PipelineFile.hpp"

namespace haylen::core {
class SerialQueue;
}

namespace haylen::gpu::d3d12 {

// The library of the pipelines of a device, which starts with what an earlier run of the app kept in its file and which every pipeline goes through under its key. A driver without libraries compiles every pipeline, as does a tool that captures the graphics API and refuses them. Every method but `keep` may run on any thread.
class PipelineLibrary final {
  public:
    PipelineLibrary(ID3D12Device& owner, IDXGIAdapter1& adapter, const std::optional<PipelineFile::Location>& location);
    ~PipelineLibrary();

    PipelineLibrary(const PipelineLibrary&) = delete;
    PipelineLibrary& operator=(const PipelineLibrary&) = delete;

    // Takes the pipeline of the key from the library, or has the driver compile it from the description. Throws `std::runtime_error` when the driver refuses it.
    [[nodiscard]] Microsoft::WRL::ComPtr<ID3D12PipelineState> make(const PipelineKey& key, const D3D12_GRAPHICS_PIPELINE_STATE_DESC& description, std::string_view label);
    [[nodiscard]] Microsoft::WRL::ComPtr<ID3D12PipelineState> make(const PipelineKey& key, const D3D12_COMPUTE_PIPELINE_STATE_DESC& description, std::string_view label);
    [[nodiscard]] Microsoft::WRL::ComPtr<ID3D12PipelineState> make(const PipelineKey& key, const D3D12_PIPELINE_STATE_STREAM_DESC& description, std::string_view label);

    // Writes the library into its file on the queue once the driver compiled a pipeline since the last write.
    void keep(core::SerialQueue& queue);

    [[nodiscard]] Device::PipelineCounts getCounts() const noexcept {
        return tally.getCounts();
    }

  private:
    [[nodiscard]] static PipelineFile::Driver describe(IDXGIAdapter1& adapter);
    void open();
    [[nodiscard]] std::span<const std::byte> readFile();
    [[nodiscard]] std::vector<std::byte> serialize();
    template <typename Load, typename Create> [[nodiscard]] Microsoft::WRL::ComPtr<ID3D12PipelineState> obtain(const PipelineKey& key, std::string_view label, Load&& load, Create&& create);

    ID3D12Device& device;
    PipelineFile file;
    PipelineTally tally;
    // The bytes that the library was opened from, which Direct3D reads for as long as the library lives.
    std::vector<std::byte> bytes;
    std::mutex mutex;
    Microsoft::WRL::ComPtr<ID3D12PipelineLibrary1> library;
    // The keys of the pipelines that the library holds, since Direct3D lists none and its debug layer warns of a lookup that finds none.
    std::set<PipelineKey> keys;
    std::uint64_t kept = 0;
};

} // namespace haylen::gpu::d3d12
