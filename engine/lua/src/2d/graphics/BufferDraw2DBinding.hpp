#pragma once

#include <array>
#include <cstddef>
#include <string_view>

struct lua_State;

namespace haylen::lua::graphics2d {

// The functions of `haylen.graphics2d` that draw the sprites, meshes and lights that the GPU writes into buffers, such as by a compute program of `haylen.graphics`, and pack the records those buffers hold.
class BufferDraw2DBinding final {
  public:
    // Draws with `drawSpriteBuffer(texture, {instances, arguments, offset, standingY}, order)`.
    static int drawSpriteBuffer(lua_State* L);

    // Draws with `drawMeshBuffer(texture, {vertices, indices, arguments, offset, standingY}, order)`, where the texture may be `nil` for plain colors.
    static int drawMeshBuffer(lua_State* L);

    // Draws with `drawLightBuffer({light, lights, arguments, offset})`, where `light` is a `Light2D` or a table with the properties of one.
    static int drawLightBuffer(lua_State* L);

    // Return the bytes of one record as a string, with `packSprite(texture, sprite)`, `packMeshVertex(vertex)` and `packLight(light)`.
    static int packSprite(lua_State* L);
    static int packMeshVertex(lua_State* L);
    static int packLight(lua_State* L);

    // Returns the length in the coordinates of the next draw of one pixel of the destination.
    static int pixelSize(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 4> kSpriteFields{"instances", "arguments", "offset", "standingY"};
    static constexpr std::array<std::string_view, 5> kMeshFields{"vertices", "indices", "arguments", "offset", "standingY"};
    static constexpr std::array<std::string_view, 4> kLightFields{"light", "lights", "arguments", "offset"};

    // Reads the offset of the draw record, which raises for a negative one.
    [[nodiscard]] static std::size_t readOffset(lua_State* L, int index, std::string_view function);
};

} // namespace haylen::lua::graphics2d
