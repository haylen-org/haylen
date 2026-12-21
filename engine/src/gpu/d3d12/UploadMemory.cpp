#include "gpu/d3d12/UploadMemory.hpp"

#include <format>

#include "gpu/d3d12/StateDescriptions.hpp"
#include "gpu/direct3d/HResult.hpp"

namespace haylen::gpu::d3d12 {

UploadMemory::Memory UploadMemory::make(std::size_t size) {
    const D3D12_HEAP_PROPERTIES heap = StateDescriptions::makeHeap(D3D12_HEAP_TYPE_UPLOAD);
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = size;
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    Memory made;
    direct3d::HResult::check(device.CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(made.resource.GetAddressOf())), std::format("create {} bytes of upload memory", size));
    made.resource->SetName(L"haylen-upload");
    const D3D12_RANGE nothing{.Begin = 0, .End = 0};
    void* mapped = nullptr;
    direct3d::HResult::check(made.resource->Map(0, &nothing, &mapped), "map the upload memory");
    made.data = static_cast<std::byte*>(mapped);
    made.address = made.resource->GetGPUVirtualAddress();
    return made;
}

} // namespace haylen::gpu::d3d12
