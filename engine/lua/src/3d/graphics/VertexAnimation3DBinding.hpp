#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/graphics/VertexAnimation3D.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::VertexAnimation3D> {
    static constexpr const char* kName = "haylen.VertexAnimation3D";
    using Storage = haylen::graphics3d::VertexAnimation3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `VertexAnimation3D` class of `haylen.graphics3d`, the clips of a mesh that the vertex stage plays for each instance, which the assets of the type `vertexAnimation3d` and `graphics3d.newVertexAnimation` make.
class VertexAnimation3DBinding final {
  public:
    static void install(lua_State* L);

    // Makes the mesh and the texture of the frames of a `VertexAnimationData3D` with `newVertexAnimation(data, name)`, where the optional name names them in the tools of the GPU.
    static int create(lua_State* L);

    // Pushes an animation that an asset holds.
    static void push(lua_State* L, const haylen::graphics3d::VertexAnimation3D& animation);

  private:
    static constexpr std::array<std::string_view, 4> kPlaybackFields{"clip", "speed", "time", "worldTime"};

    [[nodiscard]] static const haylen::graphics::Shader& getSurface(lua_State* L);

    static int getMesh(lua_State* L);
    static int getTexture(lua_State* L);
    static int getClips(lua_State* L);
    static int getMaterials(lua_State* L);

    // Returns the `Vec4` that an instance takes as its custom data to play a clip with `animation:customData({clip, speed, time, worldTime})`.
    static int customData(lua_State* L);

    // Returns a material that plays the animation and looks like a material with `animation:newMaterial(source)`, or plain without one, and those of every slot from the materials of a model with `animation:newMaterials(materials)`.
    static int newMaterial(lua_State* L);
    static int newMaterials(lua_State* L);

    // Writes the clips and the frames into a material of a surface shader of the app with `animation:writeTo(material)`.
    static int writeTo(lua_State* L);
};

} // namespace haylen::lua::graphics3d
