#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/3d/procedural/TexturePattern3D.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<haylen::procedural3d::TexturePattern3D> {
    static constexpr const char* kName = "haylen.TexturePattern3D";
    using Storage = std::shared_ptr<haylen::procedural3d::TexturePattern3D>;
};

} // namespace haylen::lua

namespace haylen::lua::procedural3d {

// Installs the `TexturePattern3D` class of `haylen.procedural3d` and the functions that paint one. A pattern never changes after it is made, so the jobs that color it read it while the app uses it.
class TexturePattern3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets the functions on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    // The share of the width of a texture that its relief reaches without an option.
    static constexpr float kRelief = 0.05F;

    struct Relief {
        float height = kRelief;
        int slice = 0;
    };

    static constexpr std::array<std::string_view, 7> kPatternFields{"width", "height", "depth", "layers", "normalize", "seed", "random"};
    static constexpr std::array<std::string_view, 8> kLayerFields{"kind", "frequency", "octaves", "gain", "jitter", "warp", "amount", "blend"};
    static constexpr std::array<std::string_view, 5> kValuesFields{"width", "height", "depth", "values", "repeating"};
    static constexpr std::array<std::string_view, 1> kSliceFields{"slice"};
    static constexpr std::array<std::string_view, 1> kReliefFields{"relief"};

    [[nodiscard]] static haylen::procedural3d::TexturePattern3D::Options readPattern(lua_State* L, std::span<const std::string_view> extra);
    static void readFrequency(lua_State* L, const lua::Options& fields, bool isVolume, std::array<int, 3>& frequency);
    [[nodiscard]] static int readSlice(const std::optional<lua::Options>& fields);
    [[nodiscard]] static haylen::graphics::Gradient readColors(lua_State* L, int index);
    [[nodiscard]] static Relief readRelief(lua_State* L, std::span<const std::string_view> extra);

    static int newTexturePattern(lua_State* L);
    static int texturePattern(lua_State* L);
    static int texturePatternAsync(lua_State* L);

    static int image(lua_State* L);
    static int imageAsync(lua_State* L);
    static int pixels(lua_State* L);
    static int pixelsAsync(lua_State* L);
    static int normalMap(lua_State* L);
    static int normalMapAsync(lua_State* L);
    static int values(lua_State* L);
    static int width(lua_State* L);
    static int height(lua_State* L);
    static int depth(lua_State* L);
    static int repeating(lua_State* L);
};

} // namespace haylen::lua::procedural3d
