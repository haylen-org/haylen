#include "gpu/d3d12/RootSignatures.hpp"

#include <format>
#include <stdexcept>

#include "gpu/direct3d/HResult.hpp"

namespace haylen::gpu::d3d12 {

using Microsoft::WRL::ComPtr;

RootSignatures::RootSignatures(ID3D12Device& owner) : device(owner) {}

std::size_t RootSignatures::toStageIndex(Device::Stage stage) noexcept {
    switch (stage) {
    case Device::Stage::Vertex:
        return 0;
    case Device::Stage::Fragment:
        return 1;
    case Device::Stage::Compute:
        return kComputeStage;
    }

    return 0;
}

D3D12_SHADER_VISIBILITY RootSignatures::toVisibility(std::size_t stage) noexcept {
    switch (stage) {
    case 0:
        return D3D12_SHADER_VISIBILITY_VERTEX;
    case 1:
        return D3D12_SHADER_VISIBILITY_PIXEL;
    default:
        return D3D12_SHADER_VISIBILITY_ALL;
    }
}

void RootSignatures::addTable(std::vector<D3D12_ROOT_PARAMETER1>& parameters, Table& table, const std::vector<D3D12_DESCRIPTOR_RANGE1>& ranges, D3D12_SHADER_VISIBILITY visibility) {
    if (ranges.empty()) {
        return;
    }

    table.parameter = static_cast<int>(parameters.size());
    D3D12_ROOT_PARAMETER1 parameter{};
    parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    parameter.DescriptorTable = {.NumDescriptorRanges = static_cast<UINT>(ranges.size()), .pDescriptorRanges = ranges.data()};
    parameter.ShaderVisibility = visibility;
    parameters.push_back(parameter);
}

RootSignatures::Layout RootSignatures::make(const Device::ProgramDesc& desc) {
    Layout layout;
    layout.blockParameters.fill(-1);
    layout.storageParameters.fill(-1);
    std::vector<D3D12_ROOT_PARAMETER1> parameters;

    // A uniform buffer that a view points at takes new bytes between passes while the view stays set, so the data of the views is volatile. A block that both stages read takes one register in both, which the parameter shows every stage.
    for (const Device::BlockBinding& block : desc.blocks) {
        D3D12_ROOT_PARAMETER1 parameter{};
        parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
        parameter.Descriptor = {.ShaderRegister = static_cast<UINT>(block.binding), .RegisterSpace = 0, .Flags = D3D12_ROOT_DESCRIPTOR_FLAG_DATA_VOLATILE};
        const bool both = block.stages.vertex && block.stages.fragment;
        parameter.ShaderVisibility = both || block.stages.compute ? D3D12_SHADER_VISIBILITY_ALL : toVisibility(block.stages.vertex ? 0 : 1);
        layout.blockParameters[static_cast<std::size_t>(block.slot)] = static_cast<int>(parameters.size());
        parameters.push_back(parameter);
    }

    // A dynamic storage buffer takes new bytes between passes while its view stays set, so the data of the views is volatile, as that of the uniform blocks is, and a compute program writes a writable one through a root unordered access view of the same buffer.
    for (const Device::StorageBinding& storage : desc.storageBuffers) {
        const auto slot = static_cast<std::size_t>(storage.slot);
        D3D12_ROOT_PARAMETER1 parameter{};
        parameter.ParameterType = storage.writable ? D3D12_ROOT_PARAMETER_TYPE_UAV : D3D12_ROOT_PARAMETER_TYPE_SRV;
        parameter.Descriptor = {.ShaderRegister = static_cast<UINT>(storage.binding), .RegisterSpace = 0, .Flags = D3D12_ROOT_DESCRIPTOR_FLAG_DATA_VOLATILE};
        parameter.ShaderVisibility = toVisibility(toStageIndex(storage.stage));
        layout.storageParameters[slot] = static_cast<int>(parameters.size());
        layout.writable[slot] = storage.writable;
        parameters.push_back(parameter);
    }

    // The ranges of the tables of textures and of samplers of each stage and of the table of storage images, which the parameters point into until the description is serialized.
    std::array<std::vector<D3D12_DESCRIPTOR_RANGE1>, kStages * 2> ranges;
    std::vector<D3D12_DESCRIPTOR_RANGE1> storageImageRanges;
    for (const Device::TextureBinding& texture : desc.textures) {
        const std::size_t stage = toStageIndex(texture.stage);
        layout.textures[stage].slots.push_back(texture.slot);
        ranges[stage].push_back({.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV, .NumDescriptors = 1, .BaseShaderRegister = static_cast<UINT>(texture.binding), .RegisterSpace = 0, .Flags = D3D12_DESCRIPTOR_RANGE_FLAG_NONE, .OffsetInDescriptorsFromTableStart = static_cast<UINT>(ranges[stage].size())});
    }

    for (const Device::SamplerBinding& sampler : desc.samplers) {
        const std::size_t stage = toStageIndex(sampler.stage);
        layout.samplers[stage].slots.push_back(sampler.slot);
        ranges[kStages + stage].push_back({.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER, .NumDescriptors = 1, .BaseShaderRegister = static_cast<UINT>(sampler.binding), .RegisterSpace = 0, .Flags = D3D12_DESCRIPTOR_RANGE_FLAG_NONE, .OffsetInDescriptorsFromTableStart = static_cast<UINT>(ranges[kStages + stage].size())});
    }

    for (const Device::StorageImageBinding& image : desc.storageImages) {
        layout.storageImages.slots.push_back(image.slot);
        storageImageRanges.push_back({.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV, .NumDescriptors = 1, .BaseShaderRegister = static_cast<UINT>(image.binding), .RegisterSpace = 0, .Flags = D3D12_DESCRIPTOR_RANGE_FLAG_NONE, .OffsetInDescriptorsFromTableStart = static_cast<UINT>(storageImageRanges.size())});
    }

    for (std::size_t table = 0; table < ranges.size(); ++table) {
        Table& target = table < kStages ? layout.textures[table] : layout.samplers[table - kStages];
        addTable(parameters, target, ranges[table], toVisibility(table % kStages));
    }

    addTable(parameters, layout.storageImages, storageImageRanges, D3D12_SHADER_VISIBILITY_ALL);

    // A compute program reads no vertices and runs no stage of the draws.
    layout.compute = desc.isCompute();
    const D3D12_ROOT_SIGNATURE_FLAGS drawFlags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT | D3D12_ROOT_SIGNATURE_FLAG_DENY_HULL_SHADER_ROOT_ACCESS | D3D12_ROOT_SIGNATURE_FLAG_DENY_DOMAIN_SHADER_ROOT_ACCESS | D3D12_ROOT_SIGNATURE_FLAG_DENY_GEOMETRY_SHADER_ROOT_ACCESS;
    D3D12_VERSIONED_ROOT_SIGNATURE_DESC signature{};
    signature.Version = D3D_ROOT_SIGNATURE_VERSION_1_1;
    signature.Desc_1_1.NumParameters = static_cast<UINT>(parameters.size());
    signature.Desc_1_1.pParameters = parameters.data();
    signature.Desc_1_1.Flags = layout.compute ? D3D12_ROOT_SIGNATURE_FLAG_NONE : drawFlags;

    ComPtr<ID3DBlob> serialized;
    ComPtr<ID3DBlob> errors;
    if (FAILED(D3D12SerializeVersionedRootSignature(&signature, serialized.GetAddressOf(), errors.GetAddressOf()))) {
        const std::string reason = errors != nullptr ? std::string(static_cast<const char*>(errors->GetBufferPointer()), errors->GetBufferSize()) : "Direct3D 12 refused it.";
        throw std::runtime_error(std::format("The root signature of the program \"{}\" could not be built: {}", desc.label, reason));
    }

    std::string key(static_cast<const char*>(serialized->GetBufferPointer()), serialized->GetBufferSize());
    ComPtr<ID3D12RootSignature>& shared = signatures[std::move(key)];
    if (shared == nullptr) {
        direct3d::HResult::check(device.CreateRootSignature(0, serialized->GetBufferPointer(), serialized->GetBufferSize(), IID_PPV_ARGS(shared.GetAddressOf())), std::format("create the root signature of the program \"{}\"", desc.label));
    }

    layout.signature = shared;
    return layout;
}

} // namespace haylen::gpu::d3d12
