#pragma once

#include <d3d12.h>
#include <wrl/client.h>

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::d3d12 {

// Builds the root signature of a program from its reflection: a root constant buffer view for each uniform block, which points into the upload memory of the frame or into a uniform buffer, a root shader resource view for each storage buffer that a stage reads and a root unordered access view for each one that a compute program writes, which reach their raw buffers, for each stage a descriptor table of its textures and one of its samplers, and a descriptor table of the unordered access views of the storage images of a compute program, with every register where the HLSL of the package puts it. The stages of a render program are the vertex and the fragment stage, and a compute program has the compute stage alone, whose parameters every stage sees, as Direct3D 12 requires of the root signatures of compute. Programs of the same layout share one root signature, so switching between their pipelines keeps every root argument.
class RootSignatures final {
  public:
    // The places of the vertex, the fragment and the compute stage in the tables of a layout.
    static constexpr std::size_t kStages = 3;
    static constexpr std::size_t kComputeStage = 2;

    // A descriptor table of one stage, with the slots of the bindings in the order of its descriptors.
    struct Table {
        int parameter = -1;
        std::vector<int> slots;
    };

    struct Layout {
        Microsoft::WRL::ComPtr<ID3D12RootSignature> signature;
        std::array<int, Device::kMaxBlocks> blockParameters{};
        std::array<int, Device::kMaxStorageBuffers> storageParameters{};
        // The storage slots whose buffers a compute program writes, through root unordered access views.
        std::array<bool, Device::kMaxStorageBuffers> writable{};
        std::array<Table, kStages> textures;
        std::array<Table, kStages> samplers;
        Table storageImages;
        bool compute = false;
    };

    explicit RootSignatures(ID3D12Device& owner);

    [[nodiscard]] Layout make(const Device::ProgramDesc& desc);

  private:
    static void addTable(std::vector<D3D12_ROOT_PARAMETER1>& parameters, Table& table, const std::vector<D3D12_DESCRIPTOR_RANGE1>& ranges, D3D12_SHADER_VISIBILITY visibility);
    [[nodiscard]] static std::size_t toStageIndex(Device::Stage stage) noexcept;
    [[nodiscard]] static D3D12_SHADER_VISIBILITY toVisibility(std::size_t stage) noexcept;

    ID3D12Device& device;
    // The root signatures under their serialized descriptions.
    std::unordered_map<std::string, Microsoft::WRL::ComPtr<ID3D12RootSignature>> signatures;
};

} // namespace haylen::gpu::d3d12
