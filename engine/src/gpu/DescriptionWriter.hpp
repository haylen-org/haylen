#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/DeviceCapabilities.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"
#include "haylen/gpu/GraphicsQueueClient.hpp"

namespace haylen::gpu {

// Writes what `gpu::Device` takes and answers in the structs of `haylen.gpu.GraphicsDevice`. The lists of a struct lie in the writer until it writes the next struct of the same kind, and their room stays, so the passes and the draws of a frame that repeats allocate nothing.
class DescriptionWriter final {
  public:
    [[nodiscard]] static DeviceCapabilities write(const Device::Capabilities& capabilities) noexcept;
    [[nodiscard]] static GraphicsDeviceClient::FormatSupport write(const Device::FormatSupport& support) noexcept;
    [[nodiscard]] static GraphicsDeviceClient::Size write(const Surface::Size& size) noexcept;
    [[nodiscard]] static NativeInteropClient::Image write(const Device::NativeImage& image) noexcept;
    [[nodiscard]] static NativeInteropClient::Buffer write(const Device::NativeBuffer& buffer) noexcept;
    [[nodiscard]] static NativeInteropClient::Scope write(const Device::NativeScope& scope) noexcept;
    [[nodiscard]] static GraphicsDeviceClient::BufferOptions write(const Device::BufferDesc& desc) noexcept;
    [[nodiscard]] static GraphicsDeviceClient::ViewOptions write(const Device::ViewDesc& desc) noexcept;
    [[nodiscard]] static GraphicsDeviceClient::SamplerOptions write(const Device::SamplerDesc& desc) noexcept;
    [[nodiscard]] static GraphicsDeviceClient::ExternalImage write(const Device::ExternalImage& image) noexcept;
    [[nodiscard]] static GraphicsDeviceClient::IndirectDraws write(const Device::IndirectDraws& draws) noexcept;
    [[nodiscard]] static GraphicsDeviceClient::ComputePipelineOptions write(const Device::ComputePipelineDesc& desc, GraphicsQueueClient queue) noexcept;

    [[nodiscard]] GraphicsDeviceClient::ImageOptions write(const Device::ImageDesc& desc);
    [[nodiscard]] GraphicsDeviceClient::ProgramOptions write(const Device::ProgramDesc& desc);
    [[nodiscard]] GraphicsDeviceClient::PipelineOptions write(const Device::PipelineDesc& desc, GraphicsQueueClient queue);
    [[nodiscard]] GraphicsDeviceClient::PassOptions write(const Device::PassDesc& desc);
    [[nodiscard]] GraphicsDeviceClient::BundleOptions write(const Device::BundleDesc& desc);
    [[nodiscard]] GraphicsDeviceClient::Bindings write(const Device::Bindings& bindings) noexcept;
    [[nodiscard]] GraphicsDeviceClient::Bindings write(const Device::ComputeBindings& bindings) noexcept;
    [[nodiscard]] std::span<const HaylenGpuGraphicsDeviceImageWrite> write(std::span<const Device::ImageWrite> values);
    [[nodiscard]] std::span<const HaylenGpuGraphicsDeviceTileBinding> write(std::span<const Device::TileBinding> values);
    [[nodiscard]] std::span<const HaylenGpuNativeInteropUse> write(std::span<const Device::NativeUse> values);

  private:
    [[nodiscard]] static HaylenBytes writeItem(std::span<const std::byte> pixels) noexcept;
    [[nodiscard]] static HaylenGpuGraphicsDeviceAttribute writeItem(const Device::Attribute& attribute) noexcept;
    [[nodiscard]] static HaylenGpuGraphicsDeviceBlockBinding writeItem(const Device::BlockBinding& binding) noexcept;
    [[nodiscard]] static HaylenGpuGraphicsDeviceStorageBinding writeItem(const Device::StorageBinding& binding) noexcept;
    [[nodiscard]] static HaylenGpuGraphicsDeviceStorageImageBinding writeItem(const Device::StorageImageBinding& binding) noexcept;
    [[nodiscard]] static HaylenGpuGraphicsDeviceTextureBinding writeItem(const Device::TextureBinding& binding) noexcept;
    [[nodiscard]] static HaylenGpuGraphicsDeviceSamplerBinding writeItem(const Device::SamplerBinding& binding) noexcept;
    [[nodiscard]] static HaylenGpuGraphicsDeviceTexturePair writeItem(const Device::TexturePair& pair) noexcept;
    [[nodiscard]] static HaylenGpuGraphicsDeviceFrameBinding writeItem(const Device::FrameBinding& binding) noexcept;
    [[nodiscard]] static HaylenGpuGraphicsDeviceVertexBufferLayout writeItem(const Device::VertexBufferLayout& layout) noexcept;
    [[nodiscard]] static HaylenGpuGraphicsDeviceVertexAttribute writeItem(const Device::VertexAttribute& attribute) noexcept;
    [[nodiscard]] static HaylenGpuGraphicsDeviceColorTarget writeItem(const Device::ColorTarget& target) noexcept;
    [[nodiscard]] static HaylenGpuGraphicsDeviceColorAttachment writeItem(const Device::ColorAttachment& attachment) noexcept;
    [[nodiscard]] static HaylenGpuGraphicsDeviceImageWrite writeItem(const Device::ImageWrite& write) noexcept;
    [[nodiscard]] static HaylenGpuGraphicsDeviceTileBinding writeItem(const Device::TileBinding& binding) noexcept;
    [[nodiscard]] static HaylenGpuNativeInteropUse writeItem(const Device::NativeUse& use) noexcept;
    [[nodiscard]] static std::uint32_t writeItem(PixelFormat format) noexcept;

    [[nodiscard]] static GraphicsDeviceClient::StageCode writeStage(const Device::StageCode& code) noexcept;
    [[nodiscard]] static GraphicsDeviceClient::Blend writeBlend(const Device::Blend& blend) noexcept;
    [[nodiscard]] static GraphicsDeviceClient::StencilFace writeFace(const Device::StencilFace& face) noexcept;
    [[nodiscard]] static GraphicsDeviceClient::DepthStencil writeDepthStencil(const Device::DepthStencil& state) noexcept;
    [[nodiscard]] static GraphicsDeviceClient::DepthStencilAttachment writeAttachment(const Device::DepthStencilAttachment& attachment) noexcept;

    // Writes every item of a list into the list of the writer that keeps them.
    template <typename Item, typename Written> [[nodiscard]] static std::span<const Written> writeAll(std::span<const Item> items, std::vector<Written>& list);

    // Splits the ranges of uniform buffers into their buffers and their offsets.
    void writeRanges(const std::array<Device::BufferRange, Device::kMaxBlocks>& ranges) noexcept;

    std::vector<HaylenBytes> levels;
    std::vector<HaylenGpuGraphicsDeviceAttribute> inputs;
    std::vector<HaylenGpuGraphicsDeviceBlockBinding> blocks;
    std::vector<HaylenGpuGraphicsDeviceStorageBinding> storageBindings;
    std::vector<HaylenGpuGraphicsDeviceStorageImageBinding> storageImageBindings;
    std::vector<HaylenGpuGraphicsDeviceTextureBinding> textureBindings;
    std::vector<HaylenGpuGraphicsDeviceSamplerBinding> samplerBindings;
    std::vector<HaylenGpuGraphicsDeviceTexturePair> pairs;
    std::vector<HaylenGpuGraphicsDeviceFrameBinding> frames;
    std::vector<HaylenGpuGraphicsDeviceVertexBufferLayout> layouts;
    std::vector<HaylenGpuGraphicsDeviceVertexAttribute> attributes;
    std::vector<HaylenGpuGraphicsDeviceColorTarget> targets;
    std::vector<HaylenGpuGraphicsDeviceColorAttachment> attachments;
    std::vector<HaylenGpuGraphicsDeviceImageWrite> writes;
    std::vector<HaylenGpuGraphicsDeviceTileBinding> tiles;
    std::vector<HaylenGpuNativeInteropUse> uses;
    std::vector<std::uint32_t> formats;
    std::array<HaylenHandle, Device::kMaxVertexBuffers> vertexBuffers{};
    std::array<HaylenHandle, Device::kMaxBlocks> uniformBuffers{};
    std::array<std::uint64_t, Device::kMaxBlocks> uniformOffsets{};
    std::array<HaylenHandle, Device::kMaxStorageBuffers> storageBuffers{};
    std::array<HaylenHandle, Device::kMaxTextures> textures{};
    std::array<HaylenHandle, Device::kMaxSamplers> samplers{};
    std::array<HaylenHandle, Device::kMaxStorageImages> storageImages{};
    std::array<std::int32_t, Device::kMaxStorageImages> storageLevels{};
};

} // namespace haylen::gpu
