#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/DeviceCapabilities.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"

namespace haylen::core {
class SerialQueue;
}

namespace haylen::gpu {

// Reads the structs of `haylen.gpu.GraphicsDevice` into what `gpu::Device` takes and answers. A plugin of any language writes them, so a number that an enum does not name, a list with more slots than a device has and a size past the memory of the machine throw `core::ContractError`. The lists of what it reads lie in the reader until it reads the next struct of the same kind, and their room stays.
class DescriptionReader final {
  public:
    // The capabilities without the support of the pixel formats, which a device tells one by one.
    [[nodiscard]] static Device::Capabilities read(const DeviceCapabilities& capabilities);
    [[nodiscard]] static Device::FormatSupport read(const GraphicsDeviceClient::FormatSupport& support) noexcept;
    [[nodiscard]] static Surface::Size read(const GraphicsDeviceClient::Size& size) noexcept;
    [[nodiscard]] static Device::NativeImage read(const NativeInteropClient::Image& image) noexcept;
    [[nodiscard]] static Device::NativeBuffer read(const NativeInteropClient::Buffer& buffer) noexcept;
    [[nodiscard]] static Device::NativeScope read(const NativeInteropClient::Scope& scope) noexcept;
    [[nodiscard]] static Device::BufferDesc read(const GraphicsDeviceClient::BufferOptions& options);
    [[nodiscard]] static Device::ViewDesc read(const GraphicsDeviceClient::ViewOptions& options);
    [[nodiscard]] static Device::SamplerDesc read(const GraphicsDeviceClient::SamplerOptions& options);
    [[nodiscard]] static Device::ExternalImage read(const GraphicsDeviceClient::ExternalImage& image);
    [[nodiscard]] static Device::IndirectDraws read(const GraphicsDeviceClient::IndirectDraws& draws);
    [[nodiscard]] static Device::ComputePipelineDesc read(const GraphicsDeviceClient::ComputePipelineOptions& options, core::SerialQueue* queue) noexcept;
    [[nodiscard]] static Device::Bindings readBindings(const GraphicsDeviceClient::Bindings& bindings);
    [[nodiscard]] static Device::ComputeBindings readComputeBindings(const GraphicsDeviceClient::Bindings& bindings);

    // A count or an offset in bytes of the contract as a size of the machine.
    [[nodiscard]] static std::size_t readSize(std::uint64_t value);

    [[nodiscard]] Device::ImageDesc read(const GraphicsDeviceClient::ImageOptions& options);
    [[nodiscard]] Device::ProgramDesc read(const GraphicsDeviceClient::ProgramOptions& options);
    [[nodiscard]] Device::PipelineDesc read(const GraphicsDeviceClient::PipelineOptions& options, core::SerialQueue* queue);
    [[nodiscard]] Device::PassDesc read(const GraphicsDeviceClient::PassOptions& options);
    [[nodiscard]] Device::BundleDesc read(const GraphicsDeviceClient::BundleOptions& options);
    [[nodiscard]] std::span<const Device::ImageWrite> read(std::span<const HaylenGpuGraphicsDeviceImageWrite> values);
    [[nodiscard]] std::span<const Device::TileBinding> read(std::span<const HaylenGpuGraphicsDeviceTileBinding> values);
    [[nodiscard]] std::span<const Device::NativeUse> read(std::span<const HaylenGpuNativeInteropUse> values);

  private:
    [[nodiscard]] static std::span<const std::byte> readItem(HaylenBytes pixels) noexcept;
    [[nodiscard]] static Device::Attribute readItem(const HaylenGpuGraphicsDeviceAttribute& item) noexcept;
    [[nodiscard]] static Device::BlockBinding readItem(const HaylenGpuGraphicsDeviceBlockBinding& item) noexcept;
    [[nodiscard]] static Device::StorageBinding readItem(const HaylenGpuGraphicsDeviceStorageBinding& item);
    [[nodiscard]] static Device::StorageImageBinding readItem(const HaylenGpuGraphicsDeviceStorageImageBinding& item);
    [[nodiscard]] static Device::TextureBinding readItem(const HaylenGpuGraphicsDeviceTextureBinding& item);
    [[nodiscard]] static Device::SamplerBinding readItem(const HaylenGpuGraphicsDeviceSamplerBinding& item);
    [[nodiscard]] static Device::TexturePair readItem(const HaylenGpuGraphicsDeviceTexturePair& item);
    [[nodiscard]] static Device::FrameBinding readItem(const HaylenGpuGraphicsDeviceFrameBinding& item);
    [[nodiscard]] static Device::VertexBufferLayout readItem(const HaylenGpuGraphicsDeviceVertexBufferLayout& item) noexcept;
    [[nodiscard]] static Device::VertexAttribute readItem(const HaylenGpuGraphicsDeviceVertexAttribute& item);
    [[nodiscard]] static Device::ColorTarget readItem(const HaylenGpuGraphicsDeviceColorTarget& item);
    [[nodiscard]] static Device::ColorAttachment readItem(const HaylenGpuGraphicsDeviceColorAttachment& item);
    [[nodiscard]] static Device::ImageWrite readItem(const HaylenGpuGraphicsDeviceImageWrite& item) noexcept;
    [[nodiscard]] static Device::TileBinding readItem(const HaylenGpuGraphicsDeviceTileBinding& item) noexcept;
    [[nodiscard]] static Device::NativeUse readItem(const HaylenGpuNativeInteropUse& item) noexcept;
    [[nodiscard]] static PixelFormat readItem(std::uint32_t format);

    [[nodiscard]] static Device::StageCode readStage(const GraphicsDeviceClient::StageCode& code) noexcept;
    [[nodiscard]] static Device::Blend readBlend(const GraphicsDeviceClient::Blend& blend);
    [[nodiscard]] static Device::StencilFace readFace(const GraphicsDeviceClient::StencilFace& face);
    [[nodiscard]] static Device::DepthStencil readDepthStencil(const GraphicsDeviceClient::DepthStencil& state);
    [[nodiscard]] static Device::DepthStencilAttachment readAttachment(const GraphicsDeviceClient::DepthStencilAttachment& attachment);

    // The lowest byte of a mask of the stencil or of its reference.
    [[nodiscard]] static std::uint8_t readByte(std::uint32_t value) noexcept;

    // Reads every item of a list into the list of the reader that keeps them.
    template <typename Item, typename Read> [[nodiscard]] static std::span<const Read> readAll(std::span<const Item> items, std::vector<Read>& list);

    // Reads the values of the bind slots of one kind, which leave the slots past them empty.
    template <typename Slot, std::size_t Count, typename Value> static void readSlots(std::span<const Value> values, std::array<Slot, Count>& slots, std::string_view what);

    [[nodiscard]] static std::array<Device::BufferRange, Device::kMaxBlocks> readRanges(const GraphicsDeviceClient::Bindings& bindings);

    std::vector<std::span<const std::byte>> levels;
    std::vector<Device::Attribute> inputs;
    std::vector<Device::BlockBinding> blocks;
    std::vector<Device::StorageBinding> storageBindings;
    std::vector<Device::StorageImageBinding> storageImageBindings;
    std::vector<Device::TextureBinding> textureBindings;
    std::vector<Device::SamplerBinding> samplerBindings;
    std::vector<Device::TexturePair> pairs;
    std::vector<Device::FrameBinding> frames;
    std::vector<Device::VertexBufferLayout> layouts;
    std::vector<Device::VertexAttribute> attributes;
    std::vector<Device::ColorTarget> targets;
    std::vector<Device::ColorAttachment> attachments;
    std::vector<Device::ImageWrite> writes;
    std::vector<Device::TileBinding> tiles;
    std::vector<Device::NativeUse> uses;
    std::vector<PixelFormat> formats;
};

} // namespace haylen::gpu
