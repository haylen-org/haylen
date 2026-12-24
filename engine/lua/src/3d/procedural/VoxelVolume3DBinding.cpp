#include "3d/procedural/VoxelVolume3DBinding.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/procedural/Procedural3DBinding.hpp"
#include "3d/spatial/Cell3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "math/Noise3DBinding.hpp"

namespace haylen::lua::procedural3d {

using haylen::procedural3d::Geometry3D;
using haylen::procedural3d::VoxelMesher3D;
using haylen::procedural3d::VoxelVolume3D;
using haylen::spatial3d::Cell3D;
using lua::spatial3d::Cell3DBinding;

Geometry3D VoxelVolume3DBinding::Look::build(const VoxelVolume3D::Section& section) const {
    return VoxelMesher3D::build(section, {.kinds = kinds, .occlusion = occlusion, .isMerged = isMerged});
}

// Materials count from 1 in Lua, as the list of the materials of an instance does.
VoxelMesher3D::Kind VoxelVolume3DBinding::readKind(lua_State* L, int index) {
    const lua::Options fields(L, index, {kKindFields});
    std::uint32_t material = 1;
    fields.read("material", material);
    std::uint32_t top = material;
    std::uint32_t side = material;
    std::uint32_t bottom = material;
    fields.read("top", top);
    fields.read("side", side);
    fields.read("bottom", bottom);
    if (top < 1 || side < 1 || bottom < 1) {
        throw std::invalid_argument("The materials of a kind of block count from 1.");
    }

    VoxelMesher3D::Kind kind{.top = top - 1, .side = side - 1, .bottom = bottom - 1};
    fields.read("color", kind.color);
    fields.read("transparent", kind.isTransparent);
    return kind;
}

VoxelVolume3DBinding::Look VoxelVolume3DBinding::readLook(lua_State* L, int index, std::span<const std::string_view> extra) {
    Look look;
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kMeshFields, extra});
    fields.read("occlusion", look.occlusion);
    fields.read("merge", look.isMerged);
    Procedural3DBinding::readTables(L, fields, "kinds", [L, &look](int kind) { look.kinds.push_back(readKind(L, kind)); });
    return look;
}

int VoxelVolume3DBinding::newVoxelVolume(lua_State* L) {
    VoxelVolume3D::Options options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kVolumeFields})) {
        fields->read("voxelSize", options.voxelSize);
        fields->read("chunkSize", options.chunkSize);
        fields->read("origin", options.origin);
    }

    lua::Userdata::emplace<VoxelVolume3D>(L, std::make_shared<VoxelVolume3D>(options));
    return 1;
}

// Builds the mesh of a chunk with `voxelMesh(volume, chunk, {kinds, occlusion, merge})`.
int VoxelVolume3DBinding::voxelMesh(lua_State* L) {
    const VoxelVolume3D& volume = lua::Userdata::check<VoxelVolume3D>(L, 1);
    const Cell3D chunk = Cell3DBinding::read(L, 2);
    Procedural3DBinding::pushMesh(L, Procedural3DBinding::makeMesh(readLook(L, 3, {}).build(volume.copySection(chunk))));
    return 1;
}

int VoxelVolume3DBinding::voxelMeshAsync(lua_State* L) {
    const VoxelVolume3D& volume = lua::Userdata::check<VoxelVolume3D>(L, 1);
    const Cell3D chunk = Cell3DBinding::read(L, 2);
    Look look = readLook(L, 3, lua::Promise::kTieOptions);
    return lua::AsyncJob::run(L, 3, "procedural3d.voxelMeshAsync", [section = volume.copySection(chunk), look = std::move(look)] { return Procedural3DBinding::makeMesh(look.build(section)); }, &Procedural3DBinding::pushMesh);
}

int VoxelVolume3DBinding::blockAt(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<VoxelVolume3D>(L, 1).getBlock(Cell3DBinding::read(L, 2)));
    return 1;
}

int VoxelVolume3DBinding::setBlock(lua_State* L) {
    lua::Userdata::check<VoxelVolume3D>(L, 1).setBlock(Cell3DBinding::read(L, 2), lua::Stack::read<VoxelVolume3D::Block>(L, 3));
    return 0;
}

int VoxelVolume3DBinding::fill(lua_State* L) {
    lua::Userdata::check<VoxelVolume3D>(L, 1).fill(Cell3DBinding::read(L, 2), Cell3DBinding::read(L, 3), lua::Stack::read<VoxelVolume3D::Block>(L, 4));
    return 0;
}

VoxelVolume3D::Ground VoxelVolume3DBinding::GroundTable::getValues() const {
    VoxelVolume3D::Ground values = ground;
    values.heights = heights;
    values.layers = layers;
    return values;
}

VoxelVolume3DBinding::GroundTable VoxelVolume3DBinding::readGround(lua_State* L, int index, std::span<const std::string_view> extra) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kGroundFields, extra});
    GroundTable table;
    fields.read("x", table.ground.x);
    fields.read("z", table.ground.z);
    fields.read("width", table.ground.width);
    fields.read("depth", table.ground.depth);
    fields.read("bottom", table.ground.bottom);
    if (fields.push("heights")) {
        lua::core::FloatBufferBinding::readNumbers(L, lua_gettop(L), "heights", table.heights);
        lua_pop(L, 1);
    }

    // clang-format off
    Procedural3DBinding::readTables(L, fields, "layers", [L, &table](int item) {
        const lua::Options layer(L, item, {kLayerFields});
        layer.read("block", table.layers.emplace_back().block);
        layer.read("thickness", table.layers.back().thickness);
    });
    // clang-format on
    return table;
}

VoxelVolume3D::Veins VoxelVolume3DBinding::readVeins(lua_State* L, int index, std::span<const std::string_view> extra) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kVeinFields, lua::math::Noise3DBinding::kFractalFields, extra});
    haylen::math::Vec3 low;
    haylen::math::Vec3 high;
    lua_Integer seed = 0;
    VoxelVolume3D::Veins veins;
    fields.read("low", low);
    fields.read("high", high);
    fields.read("block", veins.block);
    fields.read("replaces", veins.replaces);
    fields.read("level", veins.level);
    fields.read("seed", seed);
    fields.read("frequency", veins.frequency);
    lua::math::Noise3DBinding::readFractal(fields, veins.fractal);
    veins.low = Cell3DBinding::of(low);
    veins.high = Cell3DBinding::of(high);
    veins.seed = static_cast<std::uint64_t>(seed);
    return veins;
}

// Fills a copy of the chunks in a job and takes what changed on the frame thread, unless the call was given up, so the app builds and digs in the volume meanwhile.
template <typename Fill> int VoxelVolume3DBinding::fillAsync(lua_State* L, std::string_view function, VoxelVolume3D copy, Fill fill) {
    lua::Cancellation::check(L, 2);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();

    // clang-format off
    engine.getJobs().run([copy = std::move(copy), fill = std::move(fill)]() mutable {
        VoxelVolume3D filled = copy;
        fill(filled);
        return std::pair(std::move(copy), std::move(filled));
    }, [promise, volume = lua::Userdata::checkShared<VoxelVolume3D>(L, 1)](haylen::core::Result<std::pair<VoxelVolume3D, VoxelVolume3D>> result) {
        if (!result.isOk()) {
            promise.reject(std::move(result).getFailure());
            return;
        }

        auto [before, filled] = std::move(result).getValue();
        volume->merge(before, std::move(filled));
        promise.resolveWith([](lua_State* state) { lua_pushnil(state); });
    }, {.owner = cancellation->getLifetime()});
    // clang-format on
    promise.tie(L, 2, function, [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

int VoxelVolume3DBinding::fillGround(lua_State* L) {
    lua::Userdata::check<VoxelVolume3D>(L, 1).fillGround(readGround(L, 2, {}).getValues());
    return 0;
}

int VoxelVolume3DBinding::fillGroundAsync(lua_State* L) {
    GroundTable table = readGround(L, 2, lua::Promise::kTieOptions);
    VoxelVolume3D copy = lua::Userdata::check<VoxelVolume3D>(L, 1).copyFor(table.getValues());
    return fillAsync(L, "volume:fillGroundAsync", std::move(copy), [table = std::move(table)](VoxelVolume3D& volume) { volume.fillGround(table.getValues()); });
}

int VoxelVolume3DBinding::fillVeins(lua_State* L) {
    lua::Userdata::check<VoxelVolume3D>(L, 1).fillVeins(readVeins(L, 2, {}));
    return 0;
}

int VoxelVolume3DBinding::fillVeinsAsync(lua_State* L) {
    const VoxelVolume3D::Veins veins = readVeins(L, 2, lua::Promise::kTieOptions);
    return fillAsync(L, "volume:fillVeinsAsync", lua::Userdata::check<VoxelVolume3D>(L, 1).copyFor(veins), [veins](VoxelVolume3D& volume) { volume.fillVeins(veins); });
}

int VoxelVolume3DBinding::chunks(lua_State* L) {
    Procedural3DBinding::pushCells(L, lua::Userdata::check<VoxelVolume3D>(L, 1).getChunks());
    return 1;
}

int VoxelVolume3DBinding::takeChanges(lua_State* L) {
    Procedural3DBinding::pushCells(L, lua::Userdata::check<VoxelVolume3D>(L, 1).takeChanges());
    return 1;
}

// Returns the blocks of a chunk as bytes, the low byte of each block first on every platform, or `nil` for a chunk of air.
int VoxelVolume3DBinding::chunkBlocks(lua_State* L) {
    const std::span<const VoxelVolume3D::Block> blocks = lua::Userdata::check<VoxelVolume3D>(L, 1).getChunkBlocks(Cell3DBinding::read(L, 2));
    if (blocks.empty()) {
        lua_pushnil(L);
        return 1;
    }

    std::string bytes;
    bytes.reserve(blocks.size() * 2);
    for (const VoxelVolume3D::Block block : blocks) {
        bytes.push_back(static_cast<char>(block & 0xFFU));
        bytes.push_back(static_cast<char>(block >> 8U));
    }
    lua_pushlstring(L, bytes.data(), bytes.size());
    return 1;
}

int VoxelVolume3DBinding::setChunkBlocks(lua_State* L) {
    VoxelVolume3D& volume = lua::Userdata::check<VoxelVolume3D>(L, 1);
    const Cell3D chunk = Cell3DBinding::read(L, 2);
    const std::string_view bytes = lua::TypeConverter::readBytes(L, 3);
    if (bytes.size() % 2 != 0) {
        throw std::invalid_argument("The blocks of a chunk of a voxel volume take 2 bytes each.");
    }

    std::vector<VoxelVolume3D::Block> blocks;
    blocks.reserve(bytes.size() / 2);
    for (std::size_t place = 0; place < bytes.size(); place += 2) {
        const auto low = static_cast<unsigned>(static_cast<std::uint8_t>(bytes[place]));
        const auto high = static_cast<unsigned>(static_cast<std::uint8_t>(bytes[place + 1]));
        blocks.push_back(static_cast<VoxelVolume3D::Block>(low | (high << 8U)));
    }
    volume.setChunkBlocks(chunk, blocks);
    return 0;
}

int VoxelVolume3DBinding::chunkOf(lua_State* L) {
    Cell3DBinding::push(L, lua::Userdata::check<VoxelVolume3D>(L, 1).getChunkOf(Cell3DBinding::read(L, 2)));
    return 1;
}

int VoxelVolume3DBinding::chunkBounds(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<VoxelVolume3D>(L, 1).getChunkBounds(Cell3DBinding::read(L, 2)));
    return 1;
}

int VoxelVolume3DBinding::cellAt(lua_State* L) {
    Cell3DBinding::push(L, lua::Userdata::check<VoxelVolume3D>(L, 1).getCellAt(lua::Stack::read<haylen::math::Vec3>(L, 2)));
    return 1;
}

int VoxelVolume3DBinding::centerOf(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<VoxelVolume3D>(L, 1).getCenter(Cell3DBinding::read(L, 2)));
    return 1;
}

// Finds the first block along a ray with `raycast(ray[, {ignore}])`, as `{cell, block, point, normal, distance, fraction}`, or returns `nil`.
int VoxelVolume3DBinding::raycast(lua_State* L) {
    const VoxelVolume3D& volume = lua::Userdata::check<VoxelVolume3D>(L, 1);
    const auto ray = lua::Stack::read<haylen::math::Ray3D>(L, 2);
    std::vector<VoxelVolume3D::Block> skipped;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kRayFields})) {
        fields->read("ignore", skipped);
    }

    const std::optional<VoxelVolume3D::Hit> hit = volume.raycast(ray, skipped);
    if (!hit) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 6);
    Cell3DBinding::push(L, hit->cell);
    lua_setfield(L, -2, "cell");
    lua_pushinteger(L, hit->block);
    lua_setfield(L, -2, "block");
    lua::Stack::push(L, hit->point);
    lua_setfield(L, -2, "point");
    lua::Stack::push(L, hit->normal);
    lua_setfield(L, -2, "normal");
    lua::Stack::push(L, hit->distance);
    lua_setfield(L, -2, "distance");
    lua::Stack::push(L, hit->fraction);
    lua_setfield(L, -2, "fraction");
    return 1;
}

int VoxelVolume3DBinding::voxelSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<VoxelVolume3D>(L, 1).getOptions().voxelSize);
    return 1;
}

int VoxelVolume3DBinding::chunkSize(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<VoxelVolume3D>(L, 1).getOptions().chunkSize);
    return 1;
}

int VoxelVolume3DBinding::origin(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<VoxelVolume3D>(L, 1).getOptions().origin);
    return 1;
}

void VoxelVolume3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newVoxelVolume", &lua::Binding::native<&newVoxelVolume>},
        {"voxelMesh", &lua::Binding::native<&voxelMesh>},
        {"voxelMeshAsync", &lua::Binding::native<&voxelMeshAsync>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void VoxelVolume3DBinding::install(lua_State* L) {
    lua::ClassBuilder<VoxelVolume3D>(L).function("blockAt", &lua::Binding::native<&blockAt>).function("setBlock", &lua::Binding::native<&setBlock>).function("fill", &lua::Binding::native<&fill>).function("fillGround", &lua::Binding::native<&fillGround>).function("fillGroundAsync", &lua::Binding::native<&fillGroundAsync>).function("fillVeins", &lua::Binding::native<&fillVeins>).function("fillVeinsAsync", &lua::Binding::native<&fillVeinsAsync>).function("chunks", &lua::Binding::native<&chunks>).function("takeChanges", &lua::Binding::native<&takeChanges>).function("chunkBlocks", &lua::Binding::native<&chunkBlocks>).function("setChunkBlocks", &lua::Binding::native<&setChunkBlocks>).function("chunkOf", &lua::Binding::native<&chunkOf>).function("chunkBounds", &lua::Binding::native<&chunkBounds>).function("cellAt", &lua::Binding::native<&cellAt>).function("centerOf", &lua::Binding::native<&centerOf>).function("raycast", &lua::Binding::native<&raycast>).property("voxelSize", &lua::Binding::native<&voxelSize>).property("chunkSize", &lua::Binding::native<&chunkSize>).property("origin", &lua::Binding::native<&origin>).install();
}

} // namespace haylen::lua::procedural3d
