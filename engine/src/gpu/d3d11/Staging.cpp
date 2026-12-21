#include "gpu/d3d11/Staging.hpp"

#include <span>
#include <utility>

#include "gpu/direct3d/HResult.hpp"

namespace haylen::gpu::d3d11 {

Staging::Staging(ID3D11Device& device, Microsoft::WRL::ComPtr<ID3D11DeviceContext> owner, Microsoft::WRL::ComPtr<ID3D11Resource> copy, std::size_t rows, std::size_t rowBytes) : context(std::move(owner)), staging(std::move(copy)), rowCount(rows), rowSize(rowBytes) {
    const D3D11_QUERY_DESC event{.Query = D3D11_QUERY_EVENT, .MiscFlags = 0};
    direct3d::HResult::check(device.CreateQuery(&event, done.GetAddressOf()), "create the query of a readback");
    context->End(done.Get());
}

// A removed device refuses to map the resource, so the copy fails instead of waiting.
MappedReadback::Staging::Status Staging::map(MappedReadback::Mapping& mapping) {
    if (context->GetData(done.Get(), nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_FALSE) {
        return Status::Copying;
    }

    D3D11_MAPPED_SUBRESOURCE mapped{};
    const HRESULT result = context->Map(staging.Get(), 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped);
    if (result == DXGI_ERROR_WAS_STILL_DRAWING) {
        return Status::Copying;
    }

    if (FAILED(result)) {
        return Status::Failed;
    }

    const std::size_t bytes = static_cast<std::size_t>(mapped.RowPitch) * (rowCount - 1) + rowSize;
    mapping = {.bytes = std::span<const std::byte>(static_cast<const std::byte*>(mapped.pData), bytes), .rowPitch = mapped.RowPitch};
    return Status::Mapped;
}

void Staging::unmap() noexcept {
    context->Unmap(staging.Get(), 0);
}

} // namespace haylen::gpu::d3d11
