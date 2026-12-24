// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `ac43a708dca3960ec707a1de4e9feb97172dc771900c462b5a98cd0f7bb085f9`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The formats of the images of the GPU device. The depth formats belong to the depth of render targets, and a device without `depth24Stencil8` gives `depth32FloatStencil8` its place. The formats of the BC, ETC2, EAC and ASTC families hold compressed blocks of pixels, which a device samples as they are and which no pass draws into. `GraphicsDevice.getFormatSupport` tells what a device does with a format.
enum class PixelFormat : std::uint32_t {
    R8,
    Rg8,
    Rgba8,
    Rgba8Srgb,
    Bgra8,
    Rgb10A2,
    Rg11B10Float,
    R16Float,
    Rg16Float,
    Rgba16Float,
    R32Float,
    Rg32Float,
    Rgba32Float,
    Depth16,
    Depth32Float,
    Depth24Stencil8,
    Depth32FloatStencil8,
    Bc1,
    Bc1Srgb,
    Bc2,
    Bc2Srgb,
    Bc3,
    Bc3Srgb,
    Bc4,
    Bc4Snorm,
    Bc5,
    Bc5Snorm,
    Bc6hUfloat,
    Bc6hFloat,
    Bc7,
    Bc7Srgb,
    Etc2Rgb8,
    Etc2Rgb8Srgb,
    Etc2Rgb8A1,
    Etc2Rgb8A1Srgb,
    Etc2Rgba8,
    Etc2Rgba8Srgb,
    EacR11,
    EacR11Snorm,
    EacRg11,
    EacRg11Snorm,
    Astc4x4,
    Astc4x4Srgb,
    Astc4x4Hdr,
    Astc5x4,
    Astc5x4Srgb,
    Astc5x4Hdr,
    Astc5x5,
    Astc5x5Srgb,
    Astc5x5Hdr,
    Astc6x5,
    Astc6x5Srgb,
    Astc6x5Hdr,
    Astc6x6,
    Astc6x6Srgb,
    Astc6x6Hdr,
    Astc8x5,
    Astc8x5Srgb,
    Astc8x5Hdr,
    Astc8x6,
    Astc8x6Srgb,
    Astc8x6Hdr,
    Astc8x8,
    Astc8x8Srgb,
    Astc8x8Hdr,
    Astc10x5,
    Astc10x5Srgb,
    Astc10x5Hdr,
    Astc10x6,
    Astc10x6Srgb,
    Astc10x6Hdr,
    Astc10x8,
    Astc10x8Srgb,
    Astc10x8Hdr,
    Astc10x10,
    Astc10x10Srgb,
    Astc10x10Hdr,
    Astc12x10,
    Astc12x10Srgb,
    Astc12x10Hdr,
    Astc12x12,
    Astc12x12Srgb,
    Astc12x12Hdr,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::PixelFormat> : EnumTable<haylen::gpu::PixelFormat> {
    static constexpr std::array<Entry, 83> kNames{{{"r8", Value::R8}, {"rg8", Value::Rg8}, {"rgba8", Value::Rgba8}, {"rgba8Srgb", Value::Rgba8Srgb}, {"bgra8", Value::Bgra8}, {"rgb10A2", Value::Rgb10A2}, {"rg11B10Float", Value::Rg11B10Float}, {"r16Float", Value::R16Float}, {"rg16Float", Value::Rg16Float}, {"rgba16Float", Value::Rgba16Float}, {"r32Float", Value::R32Float}, {"rg32Float", Value::Rg32Float}, {"rgba32Float", Value::Rgba32Float}, {"depth16", Value::Depth16}, {"depth32Float", Value::Depth32Float}, {"depth24Stencil8", Value::Depth24Stencil8}, {"depth32FloatStencil8", Value::Depth32FloatStencil8}, {"bc1", Value::Bc1}, {"bc1Srgb", Value::Bc1Srgb}, {"bc2", Value::Bc2}, {"bc2Srgb", Value::Bc2Srgb}, {"bc3", Value::Bc3}, {"bc3Srgb", Value::Bc3Srgb}, {"bc4", Value::Bc4}, {"bc4Snorm", Value::Bc4Snorm}, {"bc5", Value::Bc5}, {"bc5Snorm", Value::Bc5Snorm}, {"bc6hUfloat", Value::Bc6hUfloat}, {"bc6hFloat", Value::Bc6hFloat}, {"bc7", Value::Bc7}, {"bc7Srgb", Value::Bc7Srgb}, {"etc2Rgb8", Value::Etc2Rgb8}, {"etc2Rgb8Srgb", Value::Etc2Rgb8Srgb}, {"etc2Rgb8A1", Value::Etc2Rgb8A1}, {"etc2Rgb8A1Srgb", Value::Etc2Rgb8A1Srgb}, {"etc2Rgba8", Value::Etc2Rgba8}, {"etc2Rgba8Srgb", Value::Etc2Rgba8Srgb}, {"eacR11", Value::EacR11}, {"eacR11Snorm", Value::EacR11Snorm}, {"eacRg11", Value::EacRg11}, {"eacRg11Snorm", Value::EacRg11Snorm}, {"astc4x4", Value::Astc4x4}, {"astc4x4Srgb", Value::Astc4x4Srgb}, {"astc4x4Hdr", Value::Astc4x4Hdr}, {"astc5x4", Value::Astc5x4}, {"astc5x4Srgb", Value::Astc5x4Srgb}, {"astc5x4Hdr", Value::Astc5x4Hdr}, {"astc5x5", Value::Astc5x5}, {"astc5x5Srgb", Value::Astc5x5Srgb}, {"astc5x5Hdr", Value::Astc5x5Hdr}, {"astc6x5", Value::Astc6x5}, {"astc6x5Srgb", Value::Astc6x5Srgb}, {"astc6x5Hdr", Value::Astc6x5Hdr}, {"astc6x6", Value::Astc6x6}, {"astc6x6Srgb", Value::Astc6x6Srgb}, {"astc6x6Hdr", Value::Astc6x6Hdr}, {"astc8x5", Value::Astc8x5}, {"astc8x5Srgb", Value::Astc8x5Srgb}, {"astc8x5Hdr", Value::Astc8x5Hdr}, {"astc8x6", Value::Astc8x6}, {"astc8x6Srgb", Value::Astc8x6Srgb}, {"astc8x6Hdr", Value::Astc8x6Hdr}, {"astc8x8", Value::Astc8x8}, {"astc8x8Srgb", Value::Astc8x8Srgb}, {"astc8x8Hdr", Value::Astc8x8Hdr}, {"astc10x5", Value::Astc10x5}, {"astc10x5Srgb", Value::Astc10x5Srgb}, {"astc10x5Hdr", Value::Astc10x5Hdr}, {"astc10x6", Value::Astc10x6}, {"astc10x6Srgb", Value::Astc10x6Srgb}, {"astc10x6Hdr", Value::Astc10x6Hdr}, {"astc10x8", Value::Astc10x8}, {"astc10x8Srgb", Value::Astc10x8Srgb}, {"astc10x8Hdr", Value::Astc10x8Hdr}, {"astc10x10", Value::Astc10x10}, {"astc10x10Srgb", Value::Astc10x10Srgb}, {"astc10x10Hdr", Value::Astc10x10Hdr}, {"astc12x10", Value::Astc12x10}, {"astc12x10Srgb", Value::Astc12x10Srgb}, {"astc12x10Hdr", Value::Astc12x10Hdr}, {"astc12x12", Value::Astc12x12}, {"astc12x12Srgb", Value::Astc12x12Srgb}, {"astc12x12Hdr", Value::Astc12x12Hdr}}};
};

} // namespace haylen::core
