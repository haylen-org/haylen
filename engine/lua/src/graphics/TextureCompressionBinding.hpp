#pragma once

#include <array>
#include <string_view>

#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureCompression.hpp"

struct lua_State;

namespace haylen::lua::graphics {

// Binds the compression of textures on the GPU of `haylen.graphics`: `compressTextureAsync` and `compressionSupport`.
class TextureCompressionBinding final {
  public:
    static int compressTexture(lua_State* L);
    static int compressionSupport(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kOptionFields{"format", "alpha", "target"};

    // Reads the options at the index, whose sampling starts from the one of the source.
    [[nodiscard]] static haylen::graphics::TextureCompression readOptions(lua_State* L, int index, const haylen::graphics::Texture& source);
};

} // namespace haylen::lua::graphics
