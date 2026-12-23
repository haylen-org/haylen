#include "gpu/webgpu/Conversions.hpp"

namespace haylen::gpu::webgpu {

WGPUStringView Conversions::toText(std::string_view text) noexcept {
    return {.data = text.data(), .length = text.size()};
}

std::string_view Conversions::fromText(WGPUStringView text) noexcept {
    if (text.data == nullptr) {
        return {};
    }

    return text.length == WGPU_STRLEN ? std::string_view(text.data) : std::string_view(text.data, text.length);
}

WGPUBufferUsage Conversions::toBufferUsage(const Device::BufferUsage& usage) noexcept {
    WGPUBufferUsage result = WGPUBufferUsage_None;
    result |= usage.vertex ? WGPUBufferUsage_Vertex : WGPUBufferUsage_None;
    result |= usage.index ? WGPUBufferUsage_Index : WGPUBufferUsage_None;
    result |= usage.uniform ? WGPUBufferUsage_Uniform : WGPUBufferUsage_None;
    result |= usage.storage ? WGPUBufferUsage_Storage : WGPUBufferUsage_None;
    result |= usage.indirect ? WGPUBufferUsage_Indirect : WGPUBufferUsage_None;
    result |= usage.copySource ? WGPUBufferUsage_CopySrc : WGPUBufferUsage_None;
    result |= usage.copyDestination ? WGPUBufferUsage_CopyDst : WGPUBufferUsage_None;
    return result;
}

WGPUTextureFormat Conversions::toTextureFormat(Device::PixelFormat format) noexcept {
    switch (format) {
    case Device::PixelFormat::R8:
        return WGPUTextureFormat_R8Unorm;
    case Device::PixelFormat::Rg8:
        return WGPUTextureFormat_RG8Unorm;
    case Device::PixelFormat::Rgba8:
        return WGPUTextureFormat_RGBA8Unorm;
    case Device::PixelFormat::Rgba8Srgb:
        return WGPUTextureFormat_RGBA8UnormSrgb;
    case Device::PixelFormat::Bgra8:
        return WGPUTextureFormat_BGRA8Unorm;
    case Device::PixelFormat::Rgb10A2:
        return WGPUTextureFormat_RGB10A2Unorm;
    case Device::PixelFormat::R16Float:
        return WGPUTextureFormat_R16Float;
    case Device::PixelFormat::Rg16Float:
        return WGPUTextureFormat_RG16Float;
    case Device::PixelFormat::Rgba16Float:
        return WGPUTextureFormat_RGBA16Float;
    case Device::PixelFormat::R32Float:
        return WGPUTextureFormat_R32Float;
    case Device::PixelFormat::Rg32Float:
        return WGPUTextureFormat_RG32Float;
    case Device::PixelFormat::Rgba32Float:
        return WGPUTextureFormat_RGBA32Float;
    case Device::PixelFormat::Depth16:
        return WGPUTextureFormat_Depth16Unorm;
    case Device::PixelFormat::Depth32Float:
        return WGPUTextureFormat_Depth32Float;
    case Device::PixelFormat::Depth24Stencil8:
        return WGPUTextureFormat_Depth24PlusStencil8;
    case Device::PixelFormat::Depth32FloatStencil8:
        return WGPUTextureFormat_Depth32FloatStencil8;
    case Device::PixelFormat::Rg11B10Float:
        return WGPUTextureFormat_RG11B10Ufloat;
    case Device::PixelFormat::Bc1:
        return WGPUTextureFormat_BC1RGBAUnorm;
    case Device::PixelFormat::Bc1Srgb:
        return WGPUTextureFormat_BC1RGBAUnormSrgb;
    case Device::PixelFormat::Bc2:
        return WGPUTextureFormat_BC2RGBAUnorm;
    case Device::PixelFormat::Bc2Srgb:
        return WGPUTextureFormat_BC2RGBAUnormSrgb;
    case Device::PixelFormat::Bc3:
        return WGPUTextureFormat_BC3RGBAUnorm;
    case Device::PixelFormat::Bc3Srgb:
        return WGPUTextureFormat_BC3RGBAUnormSrgb;
    case Device::PixelFormat::Bc4:
        return WGPUTextureFormat_BC4RUnorm;
    case Device::PixelFormat::Bc4Snorm:
        return WGPUTextureFormat_BC4RSnorm;
    case Device::PixelFormat::Bc5:
        return WGPUTextureFormat_BC5RGUnorm;
    case Device::PixelFormat::Bc5Snorm:
        return WGPUTextureFormat_BC5RGSnorm;
    case Device::PixelFormat::Bc6hUfloat:
        return WGPUTextureFormat_BC6HRGBUfloat;
    case Device::PixelFormat::Bc6hFloat:
        return WGPUTextureFormat_BC6HRGBFloat;
    case Device::PixelFormat::Bc7:
        return WGPUTextureFormat_BC7RGBAUnorm;
    case Device::PixelFormat::Bc7Srgb:
        return WGPUTextureFormat_BC7RGBAUnormSrgb;
    case Device::PixelFormat::Etc2Rgb8:
        return WGPUTextureFormat_ETC2RGB8Unorm;
    case Device::PixelFormat::Etc2Rgb8Srgb:
        return WGPUTextureFormat_ETC2RGB8UnormSrgb;
    case Device::PixelFormat::Etc2Rgb8A1:
        return WGPUTextureFormat_ETC2RGB8A1Unorm;
    case Device::PixelFormat::Etc2Rgb8A1Srgb:
        return WGPUTextureFormat_ETC2RGB8A1UnormSrgb;
    case Device::PixelFormat::Etc2Rgba8:
        return WGPUTextureFormat_ETC2RGBA8Unorm;
    case Device::PixelFormat::Etc2Rgba8Srgb:
        return WGPUTextureFormat_ETC2RGBA8UnormSrgb;
    case Device::PixelFormat::EacR11:
        return WGPUTextureFormat_EACR11Unorm;
    case Device::PixelFormat::EacR11Snorm:
        return WGPUTextureFormat_EACR11Snorm;
    case Device::PixelFormat::EacRg11:
        return WGPUTextureFormat_EACRG11Unorm;
    case Device::PixelFormat::EacRg11Snorm:
        return WGPUTextureFormat_EACRG11Snorm;
    case Device::PixelFormat::Astc4x4:
        return WGPUTextureFormat_ASTC4x4Unorm;
    case Device::PixelFormat::Astc4x4Srgb:
        return WGPUTextureFormat_ASTC4x4UnormSrgb;
    case Device::PixelFormat::Astc5x4:
        return WGPUTextureFormat_ASTC5x4Unorm;
    case Device::PixelFormat::Astc5x4Srgb:
        return WGPUTextureFormat_ASTC5x4UnormSrgb;
    case Device::PixelFormat::Astc5x5:
        return WGPUTextureFormat_ASTC5x5Unorm;
    case Device::PixelFormat::Astc5x5Srgb:
        return WGPUTextureFormat_ASTC5x5UnormSrgb;
    case Device::PixelFormat::Astc6x5:
        return WGPUTextureFormat_ASTC6x5Unorm;
    case Device::PixelFormat::Astc6x5Srgb:
        return WGPUTextureFormat_ASTC6x5UnormSrgb;
    case Device::PixelFormat::Astc6x6:
        return WGPUTextureFormat_ASTC6x6Unorm;
    case Device::PixelFormat::Astc6x6Srgb:
        return WGPUTextureFormat_ASTC6x6UnormSrgb;
    case Device::PixelFormat::Astc8x5:
        return WGPUTextureFormat_ASTC8x5Unorm;
    case Device::PixelFormat::Astc8x5Srgb:
        return WGPUTextureFormat_ASTC8x5UnormSrgb;
    case Device::PixelFormat::Astc8x6:
        return WGPUTextureFormat_ASTC8x6Unorm;
    case Device::PixelFormat::Astc8x6Srgb:
        return WGPUTextureFormat_ASTC8x6UnormSrgb;
    case Device::PixelFormat::Astc8x8:
        return WGPUTextureFormat_ASTC8x8Unorm;
    case Device::PixelFormat::Astc8x8Srgb:
        return WGPUTextureFormat_ASTC8x8UnormSrgb;
    case Device::PixelFormat::Astc10x5:
        return WGPUTextureFormat_ASTC10x5Unorm;
    case Device::PixelFormat::Astc10x5Srgb:
        return WGPUTextureFormat_ASTC10x5UnormSrgb;
    case Device::PixelFormat::Astc10x6:
        return WGPUTextureFormat_ASTC10x6Unorm;
    case Device::PixelFormat::Astc10x6Srgb:
        return WGPUTextureFormat_ASTC10x6UnormSrgb;
    case Device::PixelFormat::Astc10x8:
        return WGPUTextureFormat_ASTC10x8Unorm;
    case Device::PixelFormat::Astc10x8Srgb:
        return WGPUTextureFormat_ASTC10x8UnormSrgb;
    case Device::PixelFormat::Astc10x10:
        return WGPUTextureFormat_ASTC10x10Unorm;
    case Device::PixelFormat::Astc10x10Srgb:
        return WGPUTextureFormat_ASTC10x10UnormSrgb;
    case Device::PixelFormat::Astc12x10:
        return WGPUTextureFormat_ASTC12x10Unorm;
    case Device::PixelFormat::Astc12x10Srgb:
        return WGPUTextureFormat_ASTC12x10UnormSrgb;
    case Device::PixelFormat::Astc12x12:
        return WGPUTextureFormat_ASTC12x12Unorm;
    case Device::PixelFormat::Astc12x12Srgb:
        return WGPUTextureFormat_ASTC12x12UnormSrgb;
    // WebGPU has no format of the HDR profile of ASTC, which its capabilities never offer.
    case Device::PixelFormat::Astc4x4Hdr:
    case Device::PixelFormat::Astc5x4Hdr:
    case Device::PixelFormat::Astc5x5Hdr:
    case Device::PixelFormat::Astc6x5Hdr:
    case Device::PixelFormat::Astc6x6Hdr:
    case Device::PixelFormat::Astc8x5Hdr:
    case Device::PixelFormat::Astc8x6Hdr:
    case Device::PixelFormat::Astc8x8Hdr:
    case Device::PixelFormat::Astc10x5Hdr:
    case Device::PixelFormat::Astc10x6Hdr:
    case Device::PixelFormat::Astc10x8Hdr:
    case Device::PixelFormat::Astc10x10Hdr:
    case Device::PixelFormat::Astc12x10Hdr:
    case Device::PixelFormat::Astc12x12Hdr:
        return WGPUTextureFormat_Undefined;
    }

    return WGPUTextureFormat_RGBA8Unorm;
}

WGPUVertexFormat Conversions::toVertexFormat(Device::VertexFormat format) noexcept {
    switch (format) {
    case Device::VertexFormat::Float:
        return WGPUVertexFormat_Float32;
    case Device::VertexFormat::Float2:
        return WGPUVertexFormat_Float32x2;
    case Device::VertexFormat::Float3:
        return WGPUVertexFormat_Float32x3;
    case Device::VertexFormat::Float4:
        return WGPUVertexFormat_Float32x4;
    case Device::VertexFormat::Half2:
        return WGPUVertexFormat_Float16x2;
    case Device::VertexFormat::Half4:
        return WGPUVertexFormat_Float16x4;
    case Device::VertexFormat::UByte4:
        return WGPUVertexFormat_Uint8x4;
    case Device::VertexFormat::UByte4Normalized:
        return WGPUVertexFormat_Unorm8x4;
    case Device::VertexFormat::Byte4Normalized:
        return WGPUVertexFormat_Snorm8x4;
    case Device::VertexFormat::Short2:
        return WGPUVertexFormat_Sint16x2;
    case Device::VertexFormat::Short2Normalized:
        return WGPUVertexFormat_Snorm16x2;
    case Device::VertexFormat::UShort2Normalized:
        return WGPUVertexFormat_Unorm16x2;
    case Device::VertexFormat::Short4Normalized:
        return WGPUVertexFormat_Snorm16x4;
    case Device::VertexFormat::UShort4:
        return WGPUVertexFormat_Uint16x4;
    case Device::VertexFormat::UShort4Normalized:
        return WGPUVertexFormat_Unorm16x4;
    case Device::VertexFormat::UInt:
        return WGPUVertexFormat_Uint32;
    case Device::VertexFormat::UInt1010102Normalized:
        return WGPUVertexFormat_Unorm10_10_10_2;
    }

    return WGPUVertexFormat_Float32;
}

WGPUPrimitiveTopology Conversions::toTopology(Device::Primitive primitive) noexcept {
    switch (primitive) {
    case Device::Primitive::Triangles:
        return WGPUPrimitiveTopology_TriangleList;
    case Device::Primitive::TriangleStrip:
        return WGPUPrimitiveTopology_TriangleStrip;
    case Device::Primitive::Lines:
        return WGPUPrimitiveTopology_LineList;
    case Device::Primitive::LineStrip:
        return WGPUPrimitiveTopology_LineStrip;
    case Device::Primitive::Points:
        return WGPUPrimitiveTopology_PointList;
    }

    return WGPUPrimitiveTopology_TriangleList;
}

WGPUIndexFormat Conversions::toIndexFormat(Device::IndexType type) noexcept {
    switch (type) {
    case Device::IndexType::None:
        return WGPUIndexFormat_Undefined;
    case Device::IndexType::Uint16:
        return WGPUIndexFormat_Uint16;
    case Device::IndexType::Uint32:
        return WGPUIndexFormat_Uint32;
    }

    return WGPUIndexFormat_Undefined;
}

WGPUBlendFactor Conversions::toBlendFactor(Device::BlendFactor factor) noexcept {
    switch (factor) {
    case Device::BlendFactor::Zero:
        return WGPUBlendFactor_Zero;
    case Device::BlendFactor::One:
        return WGPUBlendFactor_One;
    case Device::BlendFactor::SourceColor:
        return WGPUBlendFactor_Src;
    case Device::BlendFactor::OneMinusSourceColor:
        return WGPUBlendFactor_OneMinusSrc;
    case Device::BlendFactor::SourceAlpha:
        return WGPUBlendFactor_SrcAlpha;
    case Device::BlendFactor::OneMinusSourceAlpha:
        return WGPUBlendFactor_OneMinusSrcAlpha;
    case Device::BlendFactor::DestinationColor:
        return WGPUBlendFactor_Dst;
    case Device::BlendFactor::OneMinusDestinationColor:
        return WGPUBlendFactor_OneMinusDst;
    case Device::BlendFactor::DestinationAlpha:
        return WGPUBlendFactor_DstAlpha;
    case Device::BlendFactor::OneMinusDestinationAlpha:
        return WGPUBlendFactor_OneMinusDstAlpha;
    case Device::BlendFactor::SourceAlphaSaturated:
        return WGPUBlendFactor_SrcAlphaSaturated;
    case Device::BlendFactor::BlendColor:
        return WGPUBlendFactor_Constant;
    case Device::BlendFactor::OneMinusBlendColor:
        return WGPUBlendFactor_OneMinusConstant;
    }

    return WGPUBlendFactor_One;
}

WGPUBlendOperation Conversions::toBlendOperation(Device::BlendOperation operation) noexcept {
    switch (operation) {
    case Device::BlendOperation::Add:
        return WGPUBlendOperation_Add;
    case Device::BlendOperation::Subtract:
        return WGPUBlendOperation_Subtract;
    case Device::BlendOperation::ReverseSubtract:
        return WGPUBlendOperation_ReverseSubtract;
    case Device::BlendOperation::Minimum:
        return WGPUBlendOperation_Min;
    case Device::BlendOperation::Maximum:
        return WGPUBlendOperation_Max;
    }

    return WGPUBlendOperation_Add;
}

// The minimum and the maximum ignore their factors, which WebGPU requires to be one for them.
WGPUBlendComponent Conversions::toBlendComponent(Device::BlendFactor source, Device::BlendFactor destination, Device::BlendOperation operation) noexcept {
    if (operation == Device::BlendOperation::Minimum || operation == Device::BlendOperation::Maximum) {
        return {.operation = toBlendOperation(operation), .srcFactor = WGPUBlendFactor_One, .dstFactor = WGPUBlendFactor_One};
    }

    return {.operation = toBlendOperation(operation), .srcFactor = toBlendFactor(source), .dstFactor = toBlendFactor(destination)};
}

WGPUColorWriteMask Conversions::toWriteMask(Device::ColorMask mask) noexcept {
    const auto bits = static_cast<unsigned>(mask);
    WGPUColorWriteMask result = WGPUColorWriteMask_None;
    if ((bits & static_cast<unsigned>(Device::ColorMask::Red)) != 0) {
        result |= WGPUColorWriteMask_Red;
    }

    if ((bits & static_cast<unsigned>(Device::ColorMask::Green)) != 0) {
        result |= WGPUColorWriteMask_Green;
    }

    if ((bits & static_cast<unsigned>(Device::ColorMask::Blue)) != 0) {
        result |= WGPUColorWriteMask_Blue;
    }

    if ((bits & static_cast<unsigned>(Device::ColorMask::Alpha)) != 0) {
        result |= WGPUColorWriteMask_Alpha;
    }

    return result;
}

WGPUCompareFunction Conversions::toCompare(Device::CompareFunction function) noexcept {
    switch (function) {
    case Device::CompareFunction::Never:
        return WGPUCompareFunction_Never;
    case Device::CompareFunction::Less:
        return WGPUCompareFunction_Less;
    case Device::CompareFunction::Equal:
        return WGPUCompareFunction_Equal;
    case Device::CompareFunction::LessEqual:
        return WGPUCompareFunction_LessEqual;
    case Device::CompareFunction::Greater:
        return WGPUCompareFunction_Greater;
    case Device::CompareFunction::NotEqual:
        return WGPUCompareFunction_NotEqual;
    case Device::CompareFunction::GreaterEqual:
        return WGPUCompareFunction_GreaterEqual;
    case Device::CompareFunction::Always:
        return WGPUCompareFunction_Always;
    }

    return WGPUCompareFunction_Always;
}

WGPUStencilOperation Conversions::toStencilOperation(Device::StencilOperation operation) noexcept {
    switch (operation) {
    case Device::StencilOperation::Keep:
        return WGPUStencilOperation_Keep;
    case Device::StencilOperation::Zero:
        return WGPUStencilOperation_Zero;
    case Device::StencilOperation::Replace:
        return WGPUStencilOperation_Replace;
    case Device::StencilOperation::IncrementClamp:
        return WGPUStencilOperation_IncrementClamp;
    case Device::StencilOperation::DecrementClamp:
        return WGPUStencilOperation_DecrementClamp;
    case Device::StencilOperation::Invert:
        return WGPUStencilOperation_Invert;
    case Device::StencilOperation::IncrementWrap:
        return WGPUStencilOperation_IncrementWrap;
    case Device::StencilOperation::DecrementWrap:
        return WGPUStencilOperation_DecrementWrap;
    }

    return WGPUStencilOperation_Keep;
}

WGPUStencilFaceState Conversions::toStencilFace(const Device::StencilFace& face) noexcept {
    return {.compare = toCompare(face.compare), .failOp = toStencilOperation(face.fail), .depthFailOp = toStencilOperation(face.depthFail), .passOp = toStencilOperation(face.pass)};
}

WGPUCullMode Conversions::toCullMode(Device::CullMode mode) noexcept {
    switch (mode) {
    case Device::CullMode::None:
        return WGPUCullMode_None;
    case Device::CullMode::Front:
        return WGPUCullMode_Front;
    case Device::CullMode::Back:
        return WGPUCullMode_Back;
    }

    return WGPUCullMode_None;
}

WGPUFrontFace Conversions::toFrontFace(Device::FrontFace face) noexcept {
    return face == Device::FrontFace::Clockwise ? WGPUFrontFace_CW : WGPUFrontFace_CCW;
}

WGPUFilterMode Conversions::toFilter(Device::Filter filter) noexcept {
    return filter == Device::Filter::Nearest ? WGPUFilterMode_Nearest : WGPUFilterMode_Linear;
}

WGPUMipmapFilterMode Conversions::toMipmapFilter(Device::Filter filter) noexcept {
    return filter == Device::Filter::Nearest ? WGPUMipmapFilterMode_Nearest : WGPUMipmapFilterMode_Linear;
}

WGPUAddressMode Conversions::toAddressMode(Device::Wrap wrap) noexcept {
    switch (wrap) {
    case Device::Wrap::ClampToEdge:
        return WGPUAddressMode_ClampToEdge;
    case Device::Wrap::Repeat:
        return WGPUAddressMode_Repeat;
    case Device::Wrap::MirroredRepeat:
        return WGPUAddressMode_MirrorRepeat;
    // WebGPU reads no border color, which its capabilities never offer.
    case Device::Wrap::ClampToBorder:
        return WGPUAddressMode_Undefined;
    }

    return WGPUAddressMode_ClampToEdge;
}

WGPUShaderStage Conversions::toStage(Device::Stage stage) noexcept {
    switch (stage) {
    case Device::Stage::Vertex:
        return WGPUShaderStage_Vertex;
    case Device::Stage::Fragment:
        return WGPUShaderStage_Fragment;
    case Device::Stage::Compute:
        return WGPUShaderStage_Compute;
    }

    return WGPUShaderStage_None;
}

WGPUShaderStage Conversions::toStages(Device::Stages stages) noexcept {
    const WGPUShaderStage vertex = stages.vertex ? WGPUShaderStage_Vertex : WGPUShaderStage_None;
    const WGPUShaderStage fragment = stages.fragment ? WGPUShaderStage_Fragment : WGPUShaderStage_None;
    const WGPUShaderStage compute = stages.compute ? WGPUShaderStage_Compute : WGPUShaderStage_None;
    return vertex | fragment | compute;
}

WGPUTextureDimension Conversions::toDimension(Device::TextureType type) noexcept {
    return type == Device::TextureType::Volume ? WGPUTextureDimension_3D : WGPUTextureDimension_2D;
}

WGPUTextureViewDimension Conversions::toViewDimension(Device::TextureType type) noexcept {
    switch (type) {
    case Device::TextureType::Flat:
        return WGPUTextureViewDimension_2D;
    case Device::TextureType::Array:
        return WGPUTextureViewDimension_2DArray;
    case Device::TextureType::Volume:
        return WGPUTextureViewDimension_3D;
    case Device::TextureType::Cube:
        return WGPUTextureViewDimension_Cube;
    case Device::TextureType::CubeArray:
        return WGPUTextureViewDimension_CubeArray;
    }

    return WGPUTextureViewDimension_2D;
}

WGPUTextureSampleType Conversions::toSampleType(Device::SampleType type) noexcept {
    switch (type) {
    case Device::SampleType::Float:
        return WGPUTextureSampleType_Float;
    case Device::SampleType::UnfilterableFloat:
        return WGPUTextureSampleType_UnfilterableFloat;
    case Device::SampleType::Depth:
        return WGPUTextureSampleType_Depth;
    case Device::SampleType::SignedInteger:
        return WGPUTextureSampleType_Sint;
    case Device::SampleType::UnsignedInteger:
        return WGPUTextureSampleType_Uint;
    }

    return WGPUTextureSampleType_Float;
}

WGPUSamplerBindingType Conversions::toSamplerType(Device::SamplerType type) noexcept {
    switch (type) {
    case Device::SamplerType::Filtering:
        return WGPUSamplerBindingType_Filtering;
    case Device::SamplerType::NonFiltering:
        return WGPUSamplerBindingType_NonFiltering;
    case Device::SamplerType::Comparison:
        return WGPUSamplerBindingType_Comparison;
    }

    return WGPUSamplerBindingType_Filtering;
}

// WebGPU has no load action that leaves the contents undefined, and clearing is what its tile GPUs do fastest.
WGPULoadOp Conversions::toLoad(Device::Load load) noexcept {
    return load == Device::Load::Keep ? WGPULoadOp_Load : WGPULoadOp_Clear;
}

WGPUStoreOp Conversions::toStore(Device::Store store) noexcept {
    return store == Device::Store::Store ? WGPUStoreOp_Store : WGPUStoreOp_Discard;
}

WGPUColor Conversions::toColor(math::Color color) noexcept {
    return {.r = color.r, .g = color.g, .b = color.b, .a = color.a};
}

} // namespace haylen::gpu::webgpu
