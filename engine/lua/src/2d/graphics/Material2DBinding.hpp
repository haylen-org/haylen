#pragma once

struct lua_State;

namespace haylen::graphics2d {
class Material2D;
}

namespace haylen::lua::graphics2d {
// Installs the `Material2D` class of `haylen.graphics2d`, whose uniforms and textures Lua sets by name.
class Material2DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a material with `newMaterial(shader, {name = value, ...})`.
    static int newMaterial(lua_State* L);

  private:
    // Sets a uniform or texture from the Lua value at index: a `Transform2D` or any value that `ShaderValueBinding` reads.
    static void setValue(lua_State* L, haylen::graphics2d::Material2D& material, int nameIndex, int valueIndex);

    static int set(lua_State* L);
    static int get(lua_State* L);
    static int shader(lua_State* L);
};

} // namespace haylen::lua::graphics2d
