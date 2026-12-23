#include "3d/graphics/VertexAnimationData3DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/graphics/MeshData3DBinding.hpp"
#include "3d/graphics/MeshTools3DBinding.hpp"
#include "haylen/3d/gltf/Reader.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::MeshData3D;
using haylen::graphics3d::VertexAnimationBaker3D;
using haylen::graphics3d::VertexAnimationData3D;

void VertexAnimationData3DBinding::install(lua_State* L) {
    lua::ClassBuilder<VertexAnimationData3D>(L).property("mesh", &lua::Binding::native<&getMesh>).property("clips", &lua::Binding::native<&getClips>).property("materials", &lua::Binding::native<&getMaterials>).property("box", &lua::Binding::native<&getBox>).property("byteSize", &lua::Binding::native<&getByteSize>).function("encode", &lua::Binding::native<&encode>).function("sample", &lua::Binding::native<&sample>).install();
}

template <typename Work> int VertexAnimationData3DBinding::pushAsync(lua_State* L, int options, std::string_view function, Work work) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);

    // clang-format off
    engine.getJobs().run(std::move(work), [promise](haylen::core::JobSystem::Result<VertexAnimationData3D> result) {
        promise.settle(std::move(result), &VertexAnimationData3DBinding::pushData);
    });
    // clang-format on
    promise.tie(L, options, function);
    promise.push(L);
    return 1;
}

void VertexAnimationData3DBinding::pushData(lua_State* L, const VertexAnimationData3D& data) {
    lua::Userdata::emplace<VertexAnimationData3D>(L, data);
}

int VertexAnimationData3DBinding::create(lua_State* L) {
    Source source = readSource(L, 1, {});
    pushData(L, VertexAnimationData3D::fromFrames(source.mesh, source.sequences, std::move(source.materials)));
    return 1;
}

int VertexAnimationData3DBinding::createAsync(lua_State* L) {
    return pushAsync(L, 1, "graphics3d.newVertexAnimationDataAsync", [source = readSource(L, 1, lua::Promise::kTieOptions)] { return VertexAnimationData3D::fromFrames(source.mesh, source.sequences, source.materials); });
}

// The bytes are copied before the call returns, so the string or the view may change once it does.
int VertexAnimationData3DBinding::bakeAsync(lua_State* L) {
    const std::string_view given = lua::TypeConverter::readBytes(L, 1);
    std::vector<std::uint8_t> bytes(given.begin(), given.end());
    std::string name = "model.glb";
    VertexAnimationBaker3D::Options options = readBake(L, 2, name);

    // clang-format off
    return pushAsync(L, 2, "graphics3d.bakeVertexAnimationAsync", [bytes = std::move(bytes), name = std::move(name), options = std::move(options)] {
        return VertexAnimationBaker3D::bake(haylen::graphics3d::ModelData3D::fromGltfWithoutImages(haylen::gltf::Reader::read(bytes, name)), options);
    });
    // clang-format on
}

VertexAnimationBaker3D::Options VertexAnimationData3DBinding::readBake(lua_State* L, int index, std::string& name) {
    VertexAnimationBaker3D::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, index, {kBakeFields, lua::Promise::kTieOptions});
    if (!fields) {
        return options;
    }

    fields->read("name", name);
    fields->read("node", options.node);
    fields->read("clips", options.clips);
    fields->read("heldClips", options.heldClips);
    fields->read("framesPerSecond", options.framesPerSecond);
    fields->read("tangents", options.tangents);
    if (fields->push("lods")) {
        options.lods = MeshTools3DBinding::readLods(L, lua_gettop(L), {});
        lua_pop(L, 1);
    }

    return options;
}

int VertexAnimationData3DBinding::decode(lua_State* L) {
    const std::string_view bytes = lua::TypeConverter::readBytes(L, 1);
    const std::string_view name = lua_isnoneornil(L, 2) ? std::string_view("animation.vertexanimation") : lua::Stack::read<std::string_view>(L, 2);
    pushData(L, VertexAnimationData3D::decode(std::span(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()), name));
    return 1;
}

VertexAnimationData3DBinding::Source VertexAnimationData3DBinding::readSource(lua_State* L, int index, std::span<const std::string_view> extra) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kFields, extra});
    Source source;
    if (!fields.push("mesh")) {
        throw std::invalid_argument("A vertex animation needs its \"mesh\", a \"MeshData3D\" with the vertices that its frames move.");
    }
    source.mesh = lua::Userdata::check<MeshData3D>(L, -1);
    lua_pop(L, 1);

    if (!fields.push("clips")) {
        throw std::invalid_argument("A vertex animation needs its \"clips\", a list of tables with a \"name\" and \"frames\".");
    }
    source.sequences = readSequences(L, lua_gettop(L));
    lua_pop(L, 1);

    if (fields.push("materials")) {
        source.materials = readPlaces(L, lua_gettop(L));
        lua_pop(L, 1);
    }

    return source;
}

std::vector<VertexAnimationData3D::Sequence> VertexAnimationData3DBinding::readSequences(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, index));
    std::vector<VertexAnimationData3D::Sequence> sequences;
    sequences.reserve(static_cast<std::size_t>(count));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, index, item);
        sequences.push_back(readSequence(L, lua_gettop(L)));
        lua_pop(L, 1);
    }

    return sequences;
}

VertexAnimationData3D::Sequence VertexAnimationData3DBinding::readSequence(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kClipFields});
    VertexAnimationData3D::Sequence sequence;
    fields.read("name", sequence.name);
    fields.read("framesPerSecond", sequence.framesPerSecond);
    fields.read("loop", sequence.loop);
    if (!fields.push("frames")) {
        return sequence;
    }

    const int frames = lua_gettop(L);
    luaL_checktype(L, frames, LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, frames));
    sequence.frames.reserve(static_cast<std::size_t>(count));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, frames, item);
        sequence.frames.push_back(VertexAnimationData3D::Frame::fromMesh(lua::Userdata::check<MeshData3D>(L, -1)));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    return sequence;
}

std::vector<std::optional<std::size_t>> VertexAnimationData3DBinding::readPlaces(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, index));
    std::vector<std::optional<std::size_t>> places;
    places.reserve(static_cast<std::size_t>(count));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, index, item);
        const bool none = lua_isboolean(L, -1) && lua_toboolean(L, -1) == 0;
        const lua_Integer place = lua_isinteger(L, -1) ? lua_tointeger(L, -1) : 0;
        if (!none && place < 1) {
            throw std::invalid_argument(std::format("The item {} of the \"materials\" of a vertex animation is neither the place of a material, counted from 1, nor false for a slot without one.", item));
        }

        places.push_back(none ? std::nullopt : std::optional(static_cast<std::size_t>(place - 1)));
        lua_pop(L, 1);
    }

    return places;
}

void VertexAnimationData3DBinding::pushClips(lua_State* L, std::span<const VertexAnimationData3D::Clip> clips) {
    lua_createtable(L, static_cast<int>(clips.size()), 0);
    for (std::size_t index = 0; index < clips.size(); ++index) {
        const VertexAnimationData3D::Clip& clip = clips[index];
        lua_createtable(L, 0, 5);
        lua::Stack::push(L, clip.name);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, clip.getDuration());
        lua_setfield(L, -2, "duration");
        lua::Stack::push(L, clip.framesPerSecond);
        lua_setfield(L, -2, "framesPerSecond");
        lua::Stack::push(L, clip.frameCount);
        lua_setfield(L, -2, "frameCount");
        lua::Stack::push(L, clip.loop);
        lua_setfield(L, -2, "loop");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void VertexAnimationData3DBinding::pushMaterials(lua_State* L, std::span<const std::optional<std::size_t>> materials) {
    lua_createtable(L, static_cast<int>(materials.size()), 0);
    for (std::size_t slot = 0; slot < materials.size(); ++slot) {
        if (materials[slot]) {
            lua::Stack::push(L, *materials[slot] + 1);
        } else {
            lua_pushboolean(L, 0);
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(slot + 1));
    }
}

std::size_t VertexAnimationData3DBinding::findClip(std::span<const VertexAnimationData3D::Clip> clips, std::string_view name) {
    const auto found = std::ranges::find(clips, name, &VertexAnimationData3D::Clip::name);
    if (found == clips.end()) {
        throw std::invalid_argument(std::format("The vertex animation has no clip named \"{}\".", name));
    }

    return static_cast<std::size_t>(found - clips.begin());
}

int VertexAnimationData3DBinding::getMesh(lua_State* L) {
    lua::Userdata::emplace<MeshData3D>(L, lua::Userdata::check<VertexAnimationData3D>(L, 1).getMesh());
    return 1;
}

int VertexAnimationData3DBinding::getClips(lua_State* L) {
    pushClips(L, lua::Userdata::check<VertexAnimationData3D>(L, 1).getClips());
    return 1;
}

int VertexAnimationData3DBinding::getMaterials(lua_State* L) {
    pushMaterials(L, lua::Userdata::check<VertexAnimationData3D>(L, 1).getMaterials());
    return 1;
}

int VertexAnimationData3DBinding::getBox(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<VertexAnimationData3D>(L, 1).getBox());
    return 1;
}

// The bytes of the frames, which their texture takes on the GPU besides the buffers of the mesh.
int VertexAnimationData3DBinding::getByteSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<VertexAnimationData3D>(L, 1).getTexels().size());
    return 1;
}

int VertexAnimationData3DBinding::encode(lua_State* L) {
    const std::vector<std::uint8_t> bytes = lua::Userdata::check<VertexAnimationData3D>(L, 1).encode();
    lua::Stack::push(L, std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
    return 1;
}

int VertexAnimationData3DBinding::sample(lua_State* L) {
    const VertexAnimationData3D& data = lua::Userdata::check<VertexAnimationData3D>(L, 1);
    const std::size_t clip = findClip(data.getClips(), lua::Stack::read<std::string_view>(L, 2));
    const auto seconds = lua::Stack::read<float>(L, 3);
    const auto place = lua::Stack::read<std::size_t>(L, 4);
    if (place < 1 || place > data.getMesh().getVertexCount()) {
        throw std::out_of_range(std::format("The vertex animation has {} vertices, counted from 1, and none at the place {}.", data.getMesh().getVertexCount(), place));
    }

    const VertexAnimationData3D::Vertex vertex = data.sample(clip, seconds, place - 1);
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, vertex.position);
    lua_setfield(L, -2, "position");
    if (!data.getMesh().normals.empty()) {
        lua::Stack::push(L, vertex.normal);
        lua_setfield(L, -2, "normal");
    }
    if (!data.getMesh().tangents.empty()) {
        lua::Stack::push(L, vertex.tangent);
        lua_setfield(L, -2, "tangent");
    }

    return 1;
}

} // namespace haylen::lua::graphics3d
