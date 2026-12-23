#pragma once

#include <d3d11_4.h>
#include <wrl/client.h>

#include <array>
#include <cstddef>
#include <string_view>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::direct3d {
class ShaderCompiler;
}

namespace haylen::gpu::d3d11 {

// Copies the blocks of a buffer into block compressed textures, which Direct3D 11 has no command for. A small compute program writes each block into one texel of a texture of integers, and `CopySubresourceRegion` copies those texels into the texture as blocks, the reinterpretation that Direct3D documents between integers of 64 bits and BC1 and BC4, and between integers of 128 bits and BC2, BC3 and BC5. It documents none for BC6H and BC7, so those take no copies on this device. The program compiles on the threads of the shader compiler of the device from the moment the copier starts, and the textures of integers grow to the largest level and stay for the next copies.
class BlockCopier final {
  public:
    // Where the blocks lie in the buffer, from the byte of the first one on, with the bytes between two rows and the bytes of one block, and how many columns and rows of them the level holds.
    struct Region {
        UINT offset = 0;
        UINT rowPitch = 0;
        UINT blockBytes = 0;
        UINT columns = 0;
        UINT rows = 0;
    };

    BlockCopier(ID3D11Device& owner, direct3d::ShaderCompiler& shaders);
    BlockCopier(const BlockCopier&) = delete;
    BlockCopier& operator=(const BlockCopier&) = delete;
    ~BlockCopier() = default;

    [[nodiscard]] static bool takes(gpu::Device::PixelFormat format) noexcept;

    // Leaves no compute shader, no shader resource and no unordered access view bound at the registers it used.
    void copy(ID3D11DeviceContext& context, ID3D11ShaderResourceView& blocks, const Region& region, ID3D11Resource& destination, UINT subresource);

  private:
    static constexpr std::string_view kLabel = "haylen-block-copies";
    static constexpr UINT kGroupSize = 8;

    static constexpr std::string_view kSource = R"(
cbuffer Region : register(b0) {
    uint4 region;
};

ByteAddressBuffer blocks : register(t0);
RWTexture2D<uint4> texels : register(u0);

[numthreads(8, 8, 1)]
void main(uint3 place : SV_DispatchThreadID) {
    uint start = region.x + place.y * region.y + place.x * region.z;
    texels[place.xy] = region.z == 16 ? blocks.Load4(start) : uint4(blocks.Load2(start), 0, 0);
}
)";

    // A texture of integers that holds one block in each texel.
    struct Texels {
        UINT width = 0;
        UINT height = 0;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture{};
        Microsoft::WRL::ComPtr<ID3D11UnorderedAccessView> view{};
    };

    [[nodiscard]] static gpu::Device::StageCode makeStage() noexcept;
    [[nodiscard]] ID3D11ComputeShader& getProgram();
    [[nodiscard]] const Texels& getTexels(const Region& region);

    ID3D11Device& device;
    direct3d::ShaderCompiler& compiler;
    Microsoft::WRL::ComPtr<ID3D11ComputeShader> program;
    Microsoft::WRL::ComPtr<ID3D11Buffer> constants;
    // The texels of blocks of 8 bytes and the ones of blocks of 16 bytes.
    std::array<Texels, 2> texels{};
};

} // namespace haylen::gpu::d3d11
