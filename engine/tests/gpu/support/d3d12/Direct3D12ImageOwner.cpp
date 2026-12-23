#include "gpu/support/d3d12/Direct3D12ImageOwner.hpp"

#include <wrl/wrappers/corewrappers.h>

#include <array>
#include <cstddef>
#include <cstring>
#include <stdexcept>

namespace haylen::test {

Direct3D12ImageOwner::Direct3D12ImageOwner(const gpu::NativeHandles& handles, const Layout& value) : ImageOwner(value), device(reinterpret_cast<ID3D12Device*>(static_cast<std::uintptr_t>(handles.device))), queue(reinterpret_cast<ID3D12CommandQueue*>(static_cast<std::uintptr_t>(handles.queue))) {
    const D3D12_HEAP_PROPERTIES heap{.Type = D3D12_HEAP_TYPE_DEFAULT, .CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN, .MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN, .CreationNodeMask = 1, .VisibleNodeMask = 1};
    D3D12_RESOURCE_DESC description{};
    description.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    description.Width = static_cast<UINT64>(layout.width);
    description.Height = static_cast<UINT>(layout.height);
    description.DepthOrArraySize = static_cast<UINT16>(layout.layers);
    description.MipLevels = 1;
    description.Format = layout.depth ? DXGI_FORMAT_D32_FLOAT : DXGI_FORMAT_R8G8B8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    description.Flags = layout.depth ? D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL : D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    const D3D12_RESOURCE_STATES state = layout.depth ? D3D12_RESOURCE_STATE_DEPTH_WRITE : D3D12_RESOURCE_STATE_RENDER_TARGET;
    check(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &description, state, nullptr, IID_PPV_ARGS(texture.GetAddressOf())), "Direct3D 12 made no texture for the test.");
}

std::uint64_t Direct3D12ImageOwner::getHandle() const {
    return reinterpret_cast<std::uintptr_t>(texture.Get());
}

// The queue of the device runs the copy after the lists that the device submitted before, and the texture goes back to the state of render targets after it.
std::vector<std::uint8_t> Direct3D12ImageOwner::read(int layer) {
    const D3D12_RESOURCE_DESC description = texture->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    UINT64 bytes = 0;
    const auto subresource = static_cast<UINT>(layer);
    device->GetCopyableFootprints(&description, subresource, 1, 0, &footprint, nullptr, nullptr, &bytes);

    const D3D12_HEAP_PROPERTIES heap{.Type = D3D12_HEAP_TYPE_READBACK, .CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN, .MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN, .CreationNodeMask = 1, .VisibleNodeMask = 1};
    D3D12_RESOURCE_DESC bufferDescription{};
    bufferDescription.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    bufferDescription.Width = bytes;
    bufferDescription.Height = 1;
    bufferDescription.DepthOrArraySize = 1;
    bufferDescription.MipLevels = 1;
    bufferDescription.SampleDesc.Count = 1;
    bufferDescription.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    Microsoft::WRL::ComPtr<ID3D12Resource> buffer;
    check(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &bufferDescription, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(buffer.GetAddressOf())), "Direct3D 12 made no buffer that the test reads.");

    Microsoft::WRL::ComPtr<ID3D12CommandAllocator> allocator;
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> list;
    check(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(allocator.GetAddressOf())), "Direct3D 12 made no command allocator for the test.");
    check(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator.Get(), nullptr, IID_PPV_ARGS(list.GetAddressOf())), "Direct3D 12 made no command list for the test.");

    const D3D12_RESOURCE_BARRIER toCopy = moveTexture(D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
    const D3D12_RESOURCE_BARRIER toTarget = moveTexture(D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
    D3D12_TEXTURE_COPY_LOCATION source{};
    source.pResource = texture.Get();
    source.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    source.SubresourceIndex = subresource;
    D3D12_TEXTURE_COPY_LOCATION destination{};
    destination.pResource = buffer.Get();
    destination.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    destination.PlacedFootprint = footprint;
    list->ResourceBarrier(1, &toCopy);
    list->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);
    list->ResourceBarrier(1, &toTarget);
    runAndWait(*list.Get());

    void* mapped = nullptr;
    const D3D12_RANGE readRange{.Begin = 0, .End = static_cast<SIZE_T>(bytes)};
    check(buffer->Map(0, &readRange, &mapped), "Direct3D 12 mapped no buffer that the test reads.");
    const std::size_t rowBytes = static_cast<std::size_t>(layout.width) * 4U;
    std::vector<std::uint8_t> pixels(rowBytes * static_cast<std::size_t>(layout.height));
    const auto* rows = static_cast<const std::uint8_t*>(mapped) + footprint.Offset;
    for (int row = 0; row < layout.height; ++row) {
        std::memcpy(pixels.data() + (static_cast<std::size_t>(row) * rowBytes), rows + (static_cast<std::size_t>(row) * footprint.Footprint.RowPitch), rowBytes);
    }

    const D3D12_RANGE written{.Begin = 0, .End = 0};
    buffer->Unmap(0, &written);
    return pixels;
}

// Direct3D counts the references to the texture, so the last reference of its owner is the last one once the device let go of it after the fences of its frames.
::testing::AssertionResult Direct3D12ImageOwner::release() {
    const unsigned long remaining = texture.Reset();
    if (remaining != 0) {
        return ::testing::AssertionFailure() << "Something besides its owner still holds " << remaining << " references to the texture.";
    }

    return ::testing::AssertionSuccess();
}

D3D12_RESOURCE_BARRIER Direct3D12ImageOwner::moveTexture(D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to) const {
    D3D12_RESOURCE_BARRIER moved{};
    moved.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    moved.Transition.pResource = texture.Get();
    moved.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    moved.Transition.StateBefore = from;
    moved.Transition.StateAfter = to;
    return moved;
}

// Closes the list, runs it on the queue of the device and waits for a fence of the test behind it, within a bound.
void Direct3D12ImageOwner::runAndWait(ID3D12GraphicsCommandList& list) {
    check(list.Close(), "Direct3D 12 closed no command list of the test.");
    const std::array<ID3D12CommandList*, 1> lists{&list};
    queue->ExecuteCommandLists(static_cast<UINT>(lists.size()), lists.data());

    Microsoft::WRL::ComPtr<ID3D12Fence> fence;
    check(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(fence.GetAddressOf())), "Direct3D 12 made no fence for the test.");
    check(queue->Signal(fence.Get(), 1), "The queue of the device signaled no fence of the test.");
    const Microsoft::WRL::Wrappers::Event finished(CreateEventW(nullptr, FALSE, FALSE, nullptr));
    if (!finished.IsValid()) {
        throw std::runtime_error("Windows made no event for the fence of the test.");
    }

    const HRESULT armed = fence->SetEventOnCompletion(1, finished.Get());
    const DWORD waited = SUCCEEDED(armed) ? WaitForSingleObject(finished.Get(), kWaitMilliseconds) : WAIT_FAILED;
    if (waited != WAIT_OBJECT_0) {
        throw std::runtime_error("The queue of the device did not run the copy of the test within ten seconds.");
    }
}

void Direct3D12ImageOwner::check(HRESULT result, const char* message) {
    if (FAILED(result)) {
        throw std::runtime_error(message);
    }
}

} // namespace haylen::test
