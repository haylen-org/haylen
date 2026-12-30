#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/PartColors2D.hpp"
#include "haylen/2d/graphics/SpriteData2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/2d/graphics/SpriteLayout2D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"

struct lua_State;

namespace haylen::graphics2d {
class SpriteBatch2D;
}

namespace haylen::graphics2d {
class StaticSpriteBatch2D;
}

namespace haylen::lua::graphics2d {
// Installs the `SpriteBatch2D` and `StaticSpriteBatch2D` classes of `haylen.graphics2d`. Sprites of a batch are numbered from one.
class SpriteBatch2DBinding final {
  public:
    // The key of a sprite table that lists the fields a float buffer holds, as `drawBatch` reads it.
    static constexpr std::array<std::string_view, 1> kLayoutFields{"fields"};

    // The key of a sprite table with the part colors that recolor the sprite in a draw with a part mask.
    static constexpr std::array<std::string_view, 1> kPartColorFields{"partColors"};

    // The keys of a sprite table with the texture of its batch that it draws from, counted from 1, and the numbers it hands the material of the draw.
    static constexpr std::array<std::string_view, 2> kDataFields{"texture", "data"};

    // Room for every texture that one batch draws from.
    using Textures = std::array<haylen::graphics::Texture, haylen::graphics2d::SpriteData2D::kMaxTextures>;

    static void install(lua_State* L);

    // Reads the textures of a batch at index, a texture or a list of textures, into `textures`, and returns the ones it read.
    [[nodiscard]] static std::span<const haylen::graphics::Texture> readTextures(lua_State* L, int index, Textures& textures);

    // Reads the `texture` and `data` of a sprite table into its data over a base, or nothing when the table has neither.
    [[nodiscard]] static std::optional<haylen::graphics2d::SpriteData2D> readSpriteData(lua_State* L, int index, std::size_t textureCount, haylen::graphics2d::SpriteData2D base = {});

    // Reads a list of field names at index, such as `{'x', 'y', 'rotation'}`, into a layout over the template sprite and its data, without allocating once the list has been read before.
    [[nodiscard]] static haylen::graphics2d::SpriteLayout2D readLayout(lua_State* L, int index, const haylen::graphics2d::SpriteInstance2D& sprite = {}, const haylen::graphics2d::SpriteData2D& data = {});

    // Reads the sprites that `batch:remove` takes, the number of one or a list of numbers in any order, into ascending indices, which hold until the next read.
    [[nodiscard]] static std::span<const std::uint32_t> readRemoved(lua_State* L, int index, std::size_t count);

    // Pushes a sprite as the table `batch:get` returns.
    static void pushSpriteInstance(lua_State* L, const haylen::graphics2d::SpriteInstance2D& sprite, const haylen::graphics2d::PartColors2D& colors, const haylen::graphics2d::SpriteData2D& data);

  private:
    // Kept from read to read on the frame thread, so a list of fields read every frame allocates nothing once it has grown.
    inline static std::vector<haylen::graphics2d::SpriteLayout2D::Field> layoutFields;

    // Kept as the fields are, for the lists of sprites to remove.
    inline static std::vector<std::uint32_t> removedSprites;

    // Returns the part colors of a sprite table that has them.
    [[nodiscard]] static std::optional<haylen::graphics2d::PartColors2D> readPartColors(lua_State* L, int table);
    [[nodiscard]] static std::size_t checkIndex(lua_State* L, int index, const haylen::graphics2d::SpriteBatch2D& batch);
    static void addRemoved(lua_State* L, int index, std::int64_t sprite, std::size_t count);
    [[nodiscard]] static std::size_t checkFirst(lua_State* L, int index);

    static int add(lua_State* L);
    static int set(lua_State* L);
    static int get(lua_State* L);
    static int reserve(lua_State* L);
    static int resize(lua_State* L);
    static int writeFields(lua_State* L);
    static int readFields(lua_State* L);
    static int remove(lua_State* L);
    static int clear(lua_State* L);
    static int size(lua_State* L);
    static int draw(lua_State* L);
    static int bake(lua_State* L);

    [[nodiscard]] static std::size_t staticSize(const haylen::graphics2d::StaticSpriteBatch2D& batch);
    [[nodiscard]] static haylen::math::Rect2D staticBounds(const haylen::graphics2d::StaticSpriteBatch2D& batch);
    [[nodiscard]] static haylen::graphics::Texture staticTexture(const haylen::graphics2d::StaticSpriteBatch2D& batch);
};

} // namespace haylen::lua::graphics2d
