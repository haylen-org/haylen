#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include <optional>
#include <span>
#include <vector>

#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/RenderGraph.hpp"
#include "haylen/math/Color.hpp"

struct lua_State;

namespace haylen::lua::graphics {

// Installs `haylen.graphics` with the `Buffer`, `Texture`, `RenderTarget`, `Image`, `Font`, `FontFamily`, `Shader`, `ComputeProgram`, `TextureSimulation` and `VectorImage` classes.
class GraphicsBinding final {
  public:
    static void install(lua_State* L);

  private:
    // The memory of the streamed textures crosses in megabytes, up to one terabyte.
    static constexpr std::size_t kMaxStreamingBudget = std::size_t{1} << 40U;

    static constexpr std::array<std::string_view, 8> kTextureContentFields{"fill", "pixels", "dynamic", "kind", "layers", "depth", "keepContent", "announcesLoss"};
    static constexpr std::array<std::string_view, 3> kImageTextureFields{"dynamic", "keepContent", "announcesLoss"};
    static constexpr std::array<std::string_view, 7> kTextureDataFields{"format", "levels", "kind", "layers", "depth", "keepContent", "announcesLoss"};
    static constexpr std::array<std::string_view, 2> kKeptTextureFields{"keepContent", "announcesLoss"};
    static constexpr std::array<std::string_view, 2> kUpdateFields{"region", "layer"};
    static constexpr std::array<std::string_view, 5> kViewFields{"kind", "mipLevel", "mipLevels", "layer", "layers"};
    static constexpr std::array<std::string_view, 6> kBufferFields{"data", "usage", "update", "label", "keepContent", "announcesLoss"};
    static constexpr std::array<std::string_view, 3> kCopyFields{"sourceOffset", "offset", "size"};
    static constexpr std::array<std::string_view, 2> kReadFields{"offset", "size"};
    static constexpr std::array<std::string_view, 7> kTargetFields{"colorFormats", "depthFormat", "sampleCount", "depthTexture", "depthResolve", "memoryless", "announcesLoss"};
    static constexpr std::array<std::string_view, 2> kCaptureFields{"clear", "everyFrame"};
    static constexpr std::array<std::string_view, 1> kStreamingFields{"budget"};
    static constexpr std::array<std::string_view, 5> kStorageTextureFields{"format", "kind", "layers", "depth", "announcesLoss"};

    static int newBuffer(lua_State* L);
    static int beginCapture(lua_State* L);
    static int endCapture(lua_State* L);
    static int capturing(lua_State* L);
    [[nodiscard]] static haylen::graphics::Buffer::Usage readUsage(lua_State* L, int index);
    static int bufferSize(lua_State* L);
    static int bufferUsage(lua_State* L);
    static int bufferUpdate(lua_State* L);
    static int bufferLabel(lua_State* L);
    static int writeBuffer(lua_State* L);
    static int copyBuffer(lua_State* L);
    static int readBufferAsync(lua_State* L);

    static int newRenderTarget(lua_State* L);

    // Reads the attachments that the options of a render target at the index name besides the sampling of its textures.
    [[nodiscard]] static haylen::graphics::RenderTarget::Options readTargetOptions(lua_State* L, int index);
    static int newTexture(lua_State* L);

    // Reads the sampling of a texture that the app makes and whether the engine keeps a copy of its pixels, from the options at the index, which also accept the other fields of the call.
    [[nodiscard]] static haylen::graphics::Texture::Options readMadeOptions(lua_State* L, int index, std::span<const std::string_view> accepted);
    static int newStorageTexture(lua_State* L);
    static void pushDataTexture(lua_State* L, int width, int height);

    // Reads the kind, the layers and the depth of a texture of the size from the options at index 3, with the six faces of a cube and of one cube by default.
    [[nodiscard]] static haylen::graphics::Device::TextureData readShape(lua_State* L, std::span<const std::string_view> accepted, int width, int height);

    // Pushes a texture of a kind other than flat from its RGBA pixels or its fill color.
    static void pushLayeredTexture(lua_State* L, const haylen::graphics::Device::TextureData& shape, std::optional<std::string_view> pixels, haylen::math::Color fill, bool dynamic);
    static int viewTexture(lua_State* L);
    static int requestLevels(lua_State* L);
    [[nodiscard]] static bool hasField(lua_State* L, int index, const char* name);

    // Pushes the texture of the image file whose bytes lie at index 1, with the options at index 2.
    static void pushImageTexture(lua_State* L);
    static int updateTexture(lua_State* L);
    static void pushRestored(lua_State* L, const haylen::graphics::Device::GraphicsRestored& event);
    template <typename T> static void pushList(lua_State* L, const char* name, const std::vector<T>& objects);
    static int maxTextureSize(lua_State* L);
    static int trim(lua_State* L);
    static int setStreaming(lua_State* L);
    static int streaming(lua_State* L);
    static void setField(lua_State* L, const char* name, int value);
    static void setField(lua_State* L, const char* name, bool value);
    static void setCounts(lua_State* L, const char* name, std::uint8_t counts);
    static int capabilities(lua_State* L);
    static int formatSupport(lua_State* L);
    static int depthRange(lua_State* L);
    static int renderGraph(lua_State* L);
    static void pushGraphImage(lua_State* L, const haylen::graphics::RenderGraph::Description::ImageInfo& image);
    static int whiteTexture(lua_State* L);
    static int apiName(lua_State* L);

    static int textureWidth(lua_State* L);
    static int textureHeight(lua_State* L);
    static int textureFilter(lua_State* L);
    static int textureMinFilter(lua_State* L);
    static int textureMipFilter(lua_State* L);
    static int textureWrapU(lua_State* L);
    static int textureWrapV(lua_State* L);
    static int textureWrapW(lua_State* L);
    static int textureAnisotropy(lua_State* L);
    static int textureLodBias(lua_State* L);
    static int textureMinLod(lua_State* L);
    static int textureMaxLod(lua_State* L);
    static int textureBorderColor(lua_State* L);
    static int textureColorSpace(lua_State* L);
    static int textureMipmaps(lua_State* L);
    static int textureFormat(lua_State* L);
    static int textureKind(lua_State* L);
    static int textureLayers(lua_State* L);
    static int textureDepth(lua_State* L);
    static int textureMipLevels(lua_State* L);
    static int textureStreamed(lua_State* L);
    static int textureLoadedLevel(lua_State* L);
    static int textureStorage(lua_State* L);
    static int textureOpaque(lua_State* L);

    static int targetTexture(lua_State* L);
    static int targetWidth(lua_State* L);
    static int targetHeight(lua_State* L);
    static int targetTextures(lua_State* L);
    static int targetDepthTexture(lua_State* L);
    static int targetColorFormats(lua_State* L);
    static int targetDepthFormat(lua_State* L);
    static int targetSampleCount(lua_State* L);
    static int targetMemoryless(lua_State* L);

    static int shaderName(lua_State* L);
    static int shaderUniforms(lua_State* L);
    static int shaderTextures(lua_State* L);
    static int shaderStorageBuffers(lua_State* L);
    static int shaderReadUniforms(lua_State* L);
    static int shaderProperties(lua_State* L);

    static int newVectorImage(lua_State* L);
    static int vectorWidth(lua_State* L);
    static int vectorHeight(lua_State* L);
    static int rasterizeVector(lua_State* L);
    static int rasterizeVectorImage(lua_State* L);
    static int vectorAreas(lua_State* L);

    static int open(lua_State* L);
};

} // namespace haylen::lua::graphics
