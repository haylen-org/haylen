#pragma once

#include <d3d11_1.h>
#include <wrl/client.h>

#include <cstddef>

#include "gpu/MappedReadback.hpp"

namespace haylen::gpu::d3d11 {

// A copy into a staging resource behind an event query, which maps the resource only once the query says the GPU finished the copy, so it never waits.
class Staging final : public MappedReadback::Staging {
  public:
    // Ends the copy into the resource that the context recorded last with an event query. The copy holds rows of `rowBytes` bytes, one for a buffer. Throws `std::runtime_error` when the device makes no query.
    Staging(ID3D11Device& device, Microsoft::WRL::ComPtr<ID3D11DeviceContext> owner, Microsoft::WRL::ComPtr<ID3D11Resource> copy, std::size_t rows, std::size_t rowBytes);

    [[nodiscard]] Status map(MappedReadback::Mapping& mapping) override;
    void unmap() noexcept override;

  private:
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    Microsoft::WRL::ComPtr<ID3D11Resource> staging;
    Microsoft::WRL::ComPtr<ID3D11Query> done;
    std::size_t rowCount = 0;
    std::size_t rowSize = 0;
};

} // namespace haylen::gpu::d3d11
