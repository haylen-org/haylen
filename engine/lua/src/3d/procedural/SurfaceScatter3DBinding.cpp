#include "3d/procedural/SurfaceScatter3DBinding.hpp"

#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "3d/graphics/MeshData3DBinding.hpp"
#include "3d/procedural/Procedural3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/math/Noise3D.hpp"
#include "math/MathBinding.hpp"
#include "math/Noise3DBinding.hpp"

namespace haylen::lua::procedural3d {

using haylen::core::FloatBuffer;
using haylen::graphics3d::MeshData3D;
using haylen::math::Vec3;
using haylen::procedural3d::SurfaceScatter3D;

// The first level of detail of a mesh, or the grid of heights that `erode` and a terrain take and return.
void SurfaceScatter3DBinding::readSurface(lua_State* L, const lua::Options& fields, Work& work) {
    const bool hasMesh = fields.push("mesh");
    if (hasMesh) {
        const MeshData3D& mesh = lua::Userdata::check<MeshData3D>(L, -1);
        mesh.validate();
        work.positions = mesh.positions;
        work.normals = mesh.normals;
        for (const MeshData3D::Submesh& submesh : mesh.getSubmeshes()) {
            for (std::uint32_t corner = 0; corner < submesh.indexCount; ++corner) {
                work.indices.push_back(mesh.getCorner(submesh.firstIndex + corner));
            }
        }
        lua_pop(L, 1);
    }

    const bool hasGround = fields.push("ground");
    if (hasMesh == hasGround) {
        throw std::invalid_argument("A scatter stands on a \"mesh\" or on a \"ground\", one of the two.");
    }

    work.isGround = hasGround;
    if (hasGround) {
        lua::Table::requireType(L, "ground", LUA_TTABLE);
        const lua::Options ground(L, lua_gettop(L), {kGroundFields});
        ground.read("width", work.width);
        ground.read("depth", work.depth);
        ground.read("spacing", work.spacing);
        ground.read("origin", work.origin);
        if (ground.push("heights")) {
            lua::core::FloatBufferBinding::readNumbers(L, lua_gettop(L), "heights", work.heights);
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
}

void SurfaceScatter3DBinding::readLayers(lua_State* L, const lua::Options& fields, Work& work) {
    // clang-format off
    Procedural3DBinding::readTables(L, fields, "layers", [L, &work](int index) {
        // A layer without a limit reaches every height.
        static constexpr float kEndless = std::numeric_limits<float>::infinity();
        const lua::Options layer(L, index, {kLayerFields});
        SurfaceScatter3D::Layer& entry = work.options.layers.emplace_back(-kEndless, kEndless);
        layer.read("minimum", entry.minimum);
        layer.read("maximum", entry.maximum);
        layer.read("weights", entry.weights);
    });
    // clang-format on
}

void SurfaceScatter3DBinding::readExclusions(lua_State* L, const lua::Options& fields, Work& work) {
    if (!fields.push("exclude")) {
        return;
    }

    lua::Table::requireType(L, "exclude", LUA_TTABLE);
    const lua_Integer count = luaL_len(L, -1);
    for (lua_Integer zone = 1; zone <= count; ++zone) {
        lua_rawgeti(L, -1, zone);
        if (lua::Stack::is<haylen::math::Box3D>(L, -1)) {
            work.options.exclusions.emplace_back(lua::Stack::read<haylen::math::Box3D>(L, -1));
        } else {
            work.options.exclusions.emplace_back(lua::Stack::read<haylen::math::Sphere3D>(L, -1));
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
}

std::function<float(Vec3)> SurfaceScatter3DBinding::readMap(lua_State* L, const lua::Options& fields, const char* field, bool isAsync, bool isShare) {
    if (!fields.push(field)) {
        return {};
    }

    const int index = lua_gettop(L);
    const int type = lua_type(L, index);
    if (type != LUA_TFUNCTION && type != LUA_TTABLE) {
        throw std::invalid_argument(std::format("The \"{}\" option takes a function or a noise table.", field));
    }
    if (type == LUA_TFUNCTION && isAsync) {
        throw std::invalid_argument(std::format("Asynchronous scattering takes a noise table for \"{}\" instead of a function.", field));
    }

    if (type == LUA_TFUNCTION) {
        // clang-format off
        return [L, index](Vec3 point) {
            lua_pushvalue(L, index);
            lua::Stack::push(L, point);
            lua::Runtime::protectedCall(L, 1, 1);
            const auto value = lua::Converter<float>::fromNumber(lua::ValueCheck::readNumber(L, -1));
            lua_pop(L, 1);
            return value;
        };
        // clang-format on
    }

    const lua::Options noise(L, index, {kNoiseFields, lua::math::Noise3DBinding::kFractalFields});
    lua_Integer seed = 0;
    float frequency = 0.05F;
    haylen::math::Noise3D::FractalOptions fractal;
    noise.read("seed", seed);
    noise.read("frequency", frequency);
    lua::math::Noise3DBinding::readFractal(noise, fractal);
    lua_pop(L, 1);
    // clang-format off
    return [source = haylen::math::Noise3D(static_cast<std::uint64_t>(seed)), frequency, fractal, isShare](Vec3 point) {
        const float value = source.fractal(point * frequency, fractal);
        return isShare ? (value + 1.0F) * 0.5F : value;
    };
    // clang-format on
}

SurfaceScatter3DBinding::Work SurfaceScatter3DBinding::readWork(lua_State* L, bool isAsync) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Table::FieldNames tieOptions = isAsync ? lua::Table::FieldNames(lua::Promise::kTieOptions) : lua::Table::FieldNames();
    const lua::Options fields(L, 1, {kFields, tieOptions});
    Work work;
    readSurface(L, fields, work);
    SurfaceScatter3D::Options& options = work.options;
    fields.read("method", options.method);
    fields.read("density", options.density);
    fields.read("spacing", options.spacing);
    fields.read("maximumSpacing", options.maximumSpacing);
    fields.read("attempts", options.attempts);
    fields.read("weights", options.weights);
    fields.read("maxSlope", options.maxSlope);
    fields.read("minScale", options.minScale);
    fields.read("maxScale", options.maxScale);
    fields.read("alignToNormal", options.alignToNormal);
    fields.read("offset", options.offset);
    fields.read("regionSize", work.regionSize);
    if (fields.push("mask")) {
        lua::core::FloatBufferBinding::readNumbers(L, lua_gettop(L), "mask", work.mask);
        lua_pop(L, 1);
    }
    readLayers(L, fields, work);
    readExclusions(L, fields, work);

    // The functions stay on the stack above everything else, where the maps find them while the binding runs.
    options.densityMap = readMap(L, fields, "densityMap", isAsync, true);
    options.biome = readMap(L, fields, "biome", isAsync, false);
    return work;
}

std::vector<SurfaceScatter3DBinding::Batch> SurfaceScatter3DBinding::place(const Work& work, haylen::math::Random& random) {
    const auto surface = work.isGround ? SurfaceScatter3D::Surface::fromHeights(work.heights, work.width, work.depth, work.spacing, work.origin) : SurfaceScatter3D::Surface::fromTriangles(work.positions, work.normals, work.indices);
    SurfaceScatter3D::Options options = work.options;
    options.mask = work.mask;
    const std::vector<SurfaceScatter3D::Instance> instances = SurfaceScatter3D::generate(surface, options, random);
    std::vector<Batch> batches;
    for (const SurfaceScatter3D::Batch& batch : SurfaceScatter3D::group(instances, work.regionSize, haylen::graphics3d::Copies3D::kMaxCount)) {
        batches.push_back({.type = static_cast<lua_Integer>(batch.type) + 1, .copies = Procedural3DBinding::toBuffer(batch.transforms)});
    }

    return batches;
}

void SurfaceScatter3DBinding::pushBatches(lua_State* L, const std::vector<Batch>& batches) {
    lua_createtable(L, static_cast<int>(batches.size()), 0);
    lua_Integer count = 0;
    for (const Batch& batch : batches) {
        lua_createtable(L, 0, 2);
        lua_pushinteger(L, batch.type);
        lua_setfield(L, -2, "type");
        lua::Userdata::emplace<FloatBuffer>(L, batch.copies);
        lua_setfield(L, -2, "copies");
        lua_rawseti(L, -2, ++count);
    }
}

int SurfaceScatter3DBinding::scatter(lua_State* L) {
    const Work work = readWork(L, false);
    haylen::math::Random local(0);
    pushBatches(L, place(work, lua::math::MathBinding::readGenerator(L, 1, local)));
    return 1;
}

int SurfaceScatter3DBinding::scatterAsync(lua_State* L) {
    Work work = readWork(L, true);
    haylen::math::Random local(0);
    haylen::math::Random random = lua::math::MathBinding::readGenerator(L, 1, local);
    return lua::AsyncJob::run(L, 1, "procedural3d.scatterAsync", [work = std::move(work), random]() mutable { return place(work, random); }, &pushBatches);
}

void SurfaceScatter3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"scatter", &lua::Binding::native<&scatter>},
        {"scatterAsync", &lua::Binding::native<&scatterAsync>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::procedural3d
