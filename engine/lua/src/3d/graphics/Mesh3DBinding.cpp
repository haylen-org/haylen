#include "3d/graphics/Mesh3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>

#include "3d/animation/MorphTargets3DBinding.hpp"
#include "3d/animation/Skin3DBinding.hpp"
#include "3d/graphics/MeshPool3DBinding.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Mesh3D;
using haylen::graphics3d::MeshData3D;
using haylen::graphics3d::MeshPool3D;

// Reads the data, cleans and completes it as the options ask and makes the mesh on the GPU device of the app.
int Mesh3DBinding::create(lua_State* L) {
    if (const MeshData3D* data = lua::Userdata::test<MeshData3D>(L, 1)) {
        if (lua_isnoneornil(L, 2)) {
            lua_settop(L, 1);
            lua_newtable(L);
        }
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kOptionFields});
        return push(L, *data, readDeformation(L, 2), 2, fields);
    }

    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kAttributeFields, kSkinFields, kDataFields, kOptionFields});
    MeshData3D data = readSource(L, 1, fields);
    Deformation deformation = readDeformation(L, 1);
    prepare(data, readSteps(fields), deformation);
    return push(L, data, deformation, 1, fields);
}

int Mesh3DBinding::push(lua_State* L, const MeshData3D& data, const Deformation& deformation, int options, const lua::Options& fields) {
    std::string label;
    Mesh3D::Options settings = readSettings(fields, label);
    setDeformation(settings, deformation);
    settings.pool = readPool(L, options, settings);

    Mesh3D mesh = Mesh3D::create(lua::Runtime::getEngine(L).getGraphics(), data, settings);
    const std::optional<Mesh3D::DrawRange> drawRange = readDrawRangeOption(L, options);
    if (drawRange) {
        mesh.setDrawRange(*drawRange);
    }

    lua::Userdata::emplace<Mesh3D>(L, std::move(mesh));
    return 1;
}

Mesh3D::Options Mesh3DBinding::readSettings(const lua::Options& fields, std::string& label) {
    Mesh3D::Options settings;
    fields.read("dynamic", settings.dynamic);
    fields.read("written", settings.written);
    fields.read("motion", settings.motion);
    fields.read("bounds", settings.bounds);
    fields.read("pickable", settings.pickable);
    fields.read("keepData", settings.keepData);
    fields.read("keepContent", settings.keepContent);
    fields.read("shadowVolume", settings.shadowVolume);
    fields.read("contour", settings.contour);
    fields.read("layout", settings.layout);
    std::optional<gpu::Device::IndexType> indexType;
    fields.read("indexType", indexType);
    settings.indexType = indexType;
    fields.read("label", label);
    settings.label = label;
    return settings;
}

std::optional<Mesh3D::DrawRange> Mesh3DBinding::readDrawRangeOption(lua_State* L, int options) {
    lua_getfield(L, options, "drawRange");
    std::optional<Mesh3D::DrawRange> drawRange;
    if (!lua_isnil(L, -1)) {
        drawRange = readDrawRange(L, lua_gettop(L));
    }

    lua_pop(L, 1);
    return drawRange;
}

// The values of the call may be gone once the data is ready, so the request keeps its own copies of the data, the skin, the morph targets and the label. The steps that clean and complete the data of a table run on the task pool, and only the buffers reach the device on the frame thread.
int Mesh3DBinding::createAsync(lua_State* L) {
    auto request = std::make_shared<Request>();
    int options = 1;
    std::optional<lua::Options> fields;
    if (const MeshData3D* data = lua::Userdata::test<MeshData3D>(L, 1)) {
        if (lua_isnoneornil(L, 2)) {
            lua_settop(L, 1);
            lua_newtable(L);
        }
        luaL_checktype(L, 2, LUA_TTABLE);
        fields = lua::Options(L, 2, {kOptionFields, lua::Promise::kTieOptions});
        request->data = *data;
        options = 2;
    } else {
        luaL_checktype(L, 1, LUA_TTABLE);
        fields = lua::Options(L, 1, {kAttributeFields, kSkinFields, kDataFields, kOptionFields, lua::Promise::kTieOptions});
        request->data = readSource(L, 1, *fields);
        request->steps = readSteps(*fields);
    }

    request->settings = readSettings(*fields, request->label);
    request->deformation = readDeformation(L, options);
    if (const MeshPool3D* pool = readPool(L, options, request->settings)) {
        request->pool = *pool;
    }

    request->drawRange = readDrawRangeOption(L, options);
    lua::Cancellation::check(L, options);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    // clang-format off
    engine.getJobs().run([request, contours = !engine.getGraphics().leavesOut(haylen::graphics3d::Features3D::kContours)] {
        if (request->steps) {
            prepare(request->data, *request->steps, request->deformation);
        }

        if (contours && request->settings.contour && !request->settings.dynamic) {
            request->contourNormals = request->data.makeContourNormals();
        }

        return request;
    }, [promise, &engine](const haylen::core::Result<std::shared_ptr<Request>>& prepared) {
        if (!prepared.isOk()) {
            promise.reject(prepared.getFailure());
            return;
        }

        finish(engine, promise, *prepared.getValue());
    });
    // clang-format on
    promise.tie(L, options, "graphics3d.newMeshAsync");
    promise.push(L);
    return 1;
}

// A call given up before its data was ready makes no mesh, and a mesh that the device refuses rejects the promise with the sentence of the refusal, as `newMesh` raises it.
void Mesh3DBinding::finish(haylen::core::Engine& engine, const lua::Promise& promise, Request& request) {
    if (promise.isSettled()) {
        return;
    }

    request.settings.label = request.label;
    request.settings.contourNormals = &request.contourNormals;
    setDeformation(request.settings, request.deformation);
    request.settings.pool = request.pool ? &*request.pool : nullptr;
    try {
        Mesh3D mesh = Mesh3D::create(engine.getGraphics(), request.data, request.settings);
        if (request.drawRange) {
            mesh.setDrawRange(*request.drawRange);
        }

        // clang-format off
        promise.resolveWith([mesh](lua_State* L) {
            lua::Userdata::emplace<Mesh3D>(L, mesh);
        });
        // clang-format on
    } catch (const std::exception& failure) {
        promise.reject(haylen::core::Failure::from(failure));
    }
}

// The indices of a pool take 32 bits, so the type of the indices names the size of the bytes that a script hands over alone.
const MeshPool3D* Mesh3DBinding::readPool(lua_State* L, int options, Mesh3D::Options& settings) {
    lua_getfield(L, options, "pool");
    const MeshPool3D* pool = lua_isnil(L, -1) ? nullptr : &lua::Userdata::check<MeshPool3D>(L, -1);
    lua_pop(L, 1);
    if (pool != nullptr) {
        settings.indexType.reset();
    }

    return pool;
}

// The options table keeps the userdata alive while the mesh reads it.
template <typename T> const T* Mesh3DBinding::readOption(lua_State* L, int options, const char* field, std::string_view kind) {
    lua_getfield(L, options, field);
    const T* value = lua_isnil(L, -1) ? nullptr : lua::Userdata::test<T>(L, -1);
    if (!lua_isnil(L, -1) && value == nullptr) {
        throw std::invalid_argument(std::format("The option \"{}\" must be {} of \"haylen.animation3d\".", field, kind));
    }

    lua_pop(L, 1);
    return value;
}

MeshData3D Mesh3DBinding::readData(lua_State* L, int index, const lua::Options& fields) {
    MeshData3D data = readSource(L, index, fields);
    Deformation deformation;
    prepare(data, readSteps(fields), deformation);
    return data;
}

MeshData3D Mesh3DBinding::readSource(lua_State* L, int index, const lua::Options& fields) {
    MeshData3D data;
    readVertices(L, index, data);
    std::optional<gpu::Device::IndexType> indexType;
    fields.read("indexType", indexType);

    lua_getfield(L, index, "indices");
    if (!lua_isnil(L, -1)) {
        data.indices = readIndices(L, lua_gettop(L), indexType.value_or(gpu::Device::IndexType::Uint32));
    }

    lua_getfield(L, index, "submeshes");
    if (!lua_isnil(L, -1)) {
        data.submeshes = readSubmeshes(L, lua_gettop(L));
    }

    lua_getfield(L, index, "lods");
    if (!lua_isnil(L, -1)) {
        lua::Table::requireType(L, "lods", LUA_TTABLE);
        const int lods = lua_gettop(L);
        for (lua_Integer level = 1; level <= static_cast<lua_Integer>(lua_rawlen(L, lods)); ++level) {
            lua_rawgeti(L, lods, level);
            lua::Table::requireItemType(L, "lods", level, LUA_TTABLE);
            const lua::Options lodFields(L, -1, {kLodFields});
            MeshData3D::Lod lod;
            lodFields.read("screenSize", lod.screenSize);
            lodFields.read("error", lod.error);
            lua_getfield(L, -1, "submeshes");
            lod.submeshes = readSubmeshes(L, lua_gettop(L));
            data.lods.push_back(std::move(lod));
            lua_pop(L, 2);
        }
    }

    lua_pop(L, 3);
    return data;
}

Mesh3DBinding::Steps Mesh3DBinding::readSteps(const lua::Options& fields) {
    Steps steps;
    fields.read("removeDegenerateTriangles", steps.removeDegenerate);
    fields.read("generateNormals", steps.smoothingAngle);
    fields.read("generateTangents", steps.tangents);
    return steps;
}

Mesh3DBinding::Deformation Mesh3DBinding::readDeformation(lua_State* L, int options) {
    Deformation deformation;
    if (const auto* skin = readOption<haylen::animation3d::SkinWeights3D>(L, options, "skinWeights", "skin weights")) {
        deformation.skinWeights = *skin;
    }

    if (const auto* targets = readOption<haylen::animation3d::MorphTargets3D>(L, options, "morphTargets", "morph targets")) {
        deformation.morphTargets = *targets;
    }

    return deformation;
}

void Mesh3DBinding::setDeformation(Mesh3D::Options& settings, const Deformation& deformation) noexcept {
    settings.skinWeights = deformation.skinWeights ? &*deformation.skinWeights : nullptr;
    settings.morphTargets = deformation.morphTargets ? &*deformation.morphTargets : nullptr;
}

void Mesh3DBinding::prepare(MeshData3D& data, const Steps& steps, Deformation& deformation) {
    if (steps.removeDegenerate) {
        data.removeDegenerateTriangles();
    }

    const std::size_t count = data.getVertexCount();
    std::vector<std::uint32_t> sources;
    if (steps.smoothingAngle) {
        sources = data.generateNormals(*steps.smoothingAngle);
    }

    if (steps.tangents) {
        std::vector<std::uint32_t> split = data.generateTangents();
        if (!sources.empty()) {
            std::ranges::for_each(split, [&sources](std::uint32_t& source) { source = sources[source]; });
        }

        sources = std::move(split);
    }

    data.validate();
    data.recomputeBounds();
    if (sources.size() <= count) {
        return;
    }

    // The options hold a value for each vertex of the table, so their count is checked against the vertices from before the steps.
    std::optional<haylen::animation3d::SkinWeights3D>& skin = deformation.skinWeights;
    std::optional<haylen::animation3d::MorphTargets3D>& targets = deformation.morphTargets;
    Mesh3D::checkDeformation(count, skin ? &*skin : nullptr, targets ? &*targets : nullptr);
    if (skin) {
        skin = skin->gather(sources);
    }

    if (targets) {
        targets = targets->gather(sources);
    }
}

void Mesh3DBinding::readVertices(lua_State* L, int index, MeshData3D& data) {
    readAttributes(L, index, kAttributeFields, kSemantics, data);
    readAttributes(L, index, kSkinFields, kSkinSemantics, data);

    lua_getfield(L, index, "vertices");
    if (!lua_isnil(L, -1)) {
        readInterleaved(L, lua_gettop(L), data);
    }

    lua_pop(L, 1);
}

void Mesh3DBinding::readAttributes(lua_State* L, int index, std::span<const std::string_view> fields, std::span<const MeshData3D::Semantic> semantics, MeshData3D& data) {
    for (std::size_t attribute = 0; attribute < fields.size(); ++attribute) {
        lua_getfield(L, index, fields[attribute].data());
        if (!lua_isnil(L, -1)) {
            readAttribute(L, lua_gettop(L), semantics[attribute], data);
        }

        lua_pop(L, 1);
    }
}

// A list holds one vector or color for each vertex, and bytes hold the floats of every vertex one after another.
void Mesh3DBinding::readAttribute(lua_State* L, int value, MeshData3D::Semantic semantic, MeshData3D& data) {
    if (!lua_istable(L, value)) {
        const std::string_view bytes = lua::TypeConverter::readBytes(L, value);
        const MeshData3D::VertexStream stream{.semantic = semantic, .offset = 0};
        data.readVertices(std::as_bytes(std::span(bytes.data(), bytes.size())), MeshData3D::getValueSize(semantic), std::span(&stream, 1));
        return;
    }

    switch (semantic) {
    case MeshData3D::Semantic::Position:
        lua::Stack::readInto(L, value, data.positions);
        return;
    case MeshData3D::Semantic::Normal:
        lua::Stack::readInto(L, value, data.normals);
        return;
    case MeshData3D::Semantic::Tangent:
        lua::Stack::readInto(L, value, data.tangents);
        return;
    case MeshData3D::Semantic::Uv0:
        lua::Stack::readInto(L, value, data.uv0);
        return;
    case MeshData3D::Semantic::Uv1:
        lua::Stack::readInto(L, value, data.uv1);
        return;
    case MeshData3D::Semantic::Color:
        lua::Stack::readInto(L, value, data.colors);
        return;
    case MeshData3D::Semantic::Barycentric:
        lua::Stack::readInto(L, value, data.barycentrics);
        return;
    case MeshData3D::Semantic::Joints:
        readJoints(L, value, data);
        return;
    case MeshData3D::Semantic::Weights:
        lua::Stack::readInto(L, value, data.weights);
        return;
    }
}

// The joints of a vertex are a list of four joints of its skin, counted from 0 as glTF counts them and `MeshData3D:attribute` lists them.
void Mesh3DBinding::readJoints(lua_State* L, int value, MeshData3D& data) {
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, value));
    data.joints.resize(static_cast<std::size_t>(count));
    for (lua_Integer vertex = 1; vertex <= count; ++vertex) {
        lua_rawgeti(L, value, vertex);
        lua::Table::requireItemType(L, "joints", vertex, LUA_TTABLE);
        for (lua_Integer place = 1; place <= 4; ++place) {
            lua_rawgeti(L, -1, place);
            int whole = 0;
            const lua_Integer joint = lua_tointegerx(L, -1, &whole);
            if (whole == 0 || joint < 0 || joint > std::numeric_limits<std::uint16_t>::max()) {
                throw std::invalid_argument(std::format("The joints of vertex {} of a mesh are four whole numbers from 0 to {}, the joints of its skin counted from 0.", vertex, std::numeric_limits<std::uint16_t>::max()));
            }

            data.joints[static_cast<std::size_t>(vertex - 1)][static_cast<std::size_t>(place - 1)] = static_cast<std::uint16_t>(joint);
            lua_pop(L, 1);
        }

        lua_pop(L, 1);
    }
}

// Reads `{data = bytes, stride = bytes, attributes = {position = offset, normal = {offset = offset, format = format}, ...}}`, whose attributes name the offset in bytes of each attribute in a vertex, with its format where it is not the full one.
void Mesh3DBinding::readInterleaved(lua_State* L, int value, MeshData3D& data) {
    luaL_checktype(L, value, LUA_TTABLE);
    const lua::Options fields(L, value, {kVerticesFields});
    std::size_t stride = 0;
    fields.read("stride", stride);

    const auto& names = haylen::core::EnumNames<MeshData3D::Semantic>::kNames;
    std::array<std::string_view, names.size()> known{};
    std::ranges::transform(names, known.begin(), [](const auto& entry) { return entry.first; });

    std::vector<MeshData3D::VertexStream> streams;
    lua_getfield(L, value, "attributes");
    lua::Table::requireType(L, "attributes", LUA_TTABLE);
    const lua::Options attributes(L, lua_gettop(L), {known});
    for (const auto& [name, semantic] : names) {
        if (attributes.push(name.data())) {
            streams.push_back(readStream(L, lua_gettop(L), semantic));
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
    lua_getfield(L, value, "data");
    const std::string_view bytes = lua::TypeConverter::readBytes(L, -1);
    data.readVertices(std::as_bytes(std::span(bytes.data(), bytes.size())), stride, streams);
    lua_pop(L, 1);
}

MeshData3D::VertexStream Mesh3DBinding::readStream(lua_State* L, int value, MeshData3D::Semantic semantic) {
    MeshData3D::VertexStream stream{.semantic = semantic};
    if (lua_istable(L, value)) {
        const lua::Options fields(L, value, {kStreamFields});
        fields.read("offset", stream.offset);
        fields.read("format", stream.format);
    } else {
        stream.offset = lua::Stack::read<std::size_t>(L, value);
    }

    return stream;
}

std::vector<std::uint32_t> Mesh3DBinding::readIndices(lua_State* L, int value, gpu::Device::IndexType type) {
    MeshData3D read;
    if (!lua_istable(L, value)) {
        const std::string_view bytes = lua::TypeConverter::readBytes(L, value);
        read.readIndices(std::as_bytes(std::span(bytes.data(), bytes.size())), type);
        return read.indices;
    }

    std::vector<lua_Integer> listed;
    lua::Stack::readInto(L, value, listed);
    read.indices.reserve(listed.size());
    for (const lua_Integer index : listed) {
        if (index < 1 || index > static_cast<lua_Integer>(std::numeric_limits<std::uint32_t>::max())) {
            throw std::invalid_argument("A list of the indices of a mesh counts its vertices from 1.");
        }

        read.indices.push_back(static_cast<std::uint32_t>(index - 1));
    }

    return read.indices;
}

// A submesh of Lua counts its first index and its material slot from 1.
std::vector<MeshData3D::Submesh> Mesh3DBinding::readSubmeshes(lua_State* L, int value) {
    luaL_checktype(L, value, LUA_TTABLE);
    std::vector<MeshData3D::Submesh> submeshes;
    for (lua_Integer place = 1; place <= static_cast<lua_Integer>(lua_rawlen(L, value)); ++place) {
        lua_rawgeti(L, value, place);
        lua::Table::requireItemType(L, "submeshes", place, LUA_TTABLE);
        const lua::Options fields(L, -1, {kSubmeshFields});
        std::uint32_t first = 1;
        std::uint32_t count = 0;
        std::uint32_t material = 1;
        fields.read("firstIndex", first);
        fields.read("indexCount", count);
        fields.read("material", material);
        if (first < 1 || material < 1) {
            throw std::invalid_argument("A submesh of a mesh counts its first index and its material slot from 1.");
        }

        submeshes.push_back({.firstIndex = first - 1, .indexCount = count, .material = material - 1});
        lua_pop(L, 1);
    }

    return submeshes;
}

Mesh3D::DrawRange Mesh3DBinding::readDrawRange(lua_State* L, int value) {
    luaL_checktype(L, value, LUA_TTABLE);
    const lua::Options fields(L, value, {kDrawRangeFields});
    std::uint32_t first = 1;
    std::uint32_t count = 0;
    fields.read("firstIndex", first);
    fields.read("indexCount", count);
    if (first < 1) {
        throw std::invalid_argument("The draw range of a mesh counts its first index from 1.");
    }

    return {.firstIndex = first - 1, .indexCount = count};
}

void Mesh3DBinding::pushSubmeshes(lua_State* L, std::span<const MeshData3D::Submesh> submeshes) {
    lua_createtable(L, static_cast<int>(submeshes.size()), 0);
    for (std::size_t place = 0; place < submeshes.size(); ++place) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, submeshes[place].firstIndex + 1);
        lua_setfield(L, -2, "firstIndex");
        lua::Stack::push(L, submeshes[place].indexCount);
        lua_setfield(L, -2, "indexCount");
        lua::Stack::push(L, submeshes[place].material + 1);
        lua_setfield(L, -2, "material");
        lua_rawseti(L, -2, static_cast<lua_Integer>(place + 1));
    }
}

int Mesh3DBinding::getAttributes(lua_State* L) {
    const std::span<const Mesh3D::Attribute> attributes = lua::Userdata::check<Mesh3D>(L, 1).getAttributes();
    lua_createtable(L, static_cast<int>(attributes.size()), 0);
    for (std::size_t place = 0; place < attributes.size(); ++place) {
        lua::Stack::push(L, attributes[place].semantic);
        lua_rawseti(L, -2, static_cast<lua_Integer>(place + 1));
    }

    return 1;
}

int Mesh3DBinding::getVertexBuffers(lua_State* L) {
    const std::span<const haylen::graphics::Buffer> buffers = lua::Userdata::check<Mesh3D>(L, 1).getVertexBuffers();
    lua_createtable(L, static_cast<int>(buffers.size()), 0);
    for (std::size_t place = 0; place < buffers.size(); ++place) {
        lua::Stack::push(L, buffers[place]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(place + 1));
    }

    return 1;
}

int Mesh3DBinding::getDrawArguments(lua_State* L) {
    const haylen::graphics::Buffer& arguments = lua::Userdata::check<Mesh3D>(L, 1).getDrawArguments();
    if (arguments.isValid()) {
        lua::Stack::push(L, arguments);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

int Mesh3DBinding::getPool(lua_State* L) {
    MeshPool3D pool = lua::Userdata::check<Mesh3D>(L, 1).getPool();
    if (pool.isValid()) {
        lua::Userdata::emplace<MeshPool3D>(L, std::move(pool));
    } else {
        lua_pushnil(L);
    }

    return 1;
}

int Mesh3DBinding::getShadowVolume(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Mesh3D>(L, 1).getShadowVolume().has_value());
    return 1;
}

int Mesh3DBinding::getSubmeshes(lua_State* L) {
    pushSubmeshes(L, lua::Userdata::check<Mesh3D>(L, 1).getSubmeshes());
    return 1;
}

// Returns the storage texture that a dispatch of this frame writes the motion of the vertices into, or `nil` while no view follows it.
int Mesh3DBinding::beginMotion(lua_State* L) {
    const haylen::graphics::Texture motion = lua::Userdata::check<Mesh3D>(L, 1).beginMotion(lua::Runtime::getEngine(L).getGraphics());
    if (motion.isValid()) {
        lua::Stack::push(L, motion);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

int Mesh3DBinding::getLods(lua_State* L) {
    const std::span<const MeshData3D::Lod> lods = lua::Userdata::check<Mesh3D>(L, 1).getLods();
    lua_createtable(L, static_cast<int>(lods.size()), 0);
    for (std::size_t level = 0; level < lods.size(); ++level) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, lods[level].screenSize);
        lua_setfield(L, -2, "screenSize");
        lua::Stack::push(L, lods[level].error);
        lua_setfield(L, -2, "error");
        pushSubmeshes(L, lods[level].submeshes);
        lua_setfield(L, -2, "submeshes");
        lua_rawseti(L, -2, static_cast<lua_Integer>(level + 1));
    }

    return 1;
}

int Mesh3DBinding::getDrawRange(lua_State* L) {
    const std::optional<Mesh3D::DrawRange>& range = lua::Userdata::check<Mesh3D>(L, 1).getDrawRange();
    if (!range) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    lua::Stack::push(L, range->firstIndex + 1);
    lua_setfield(L, -2, "firstIndex");
    lua::Stack::push(L, range->indexCount);
    lua_setfield(L, -2, "indexCount");
    return 1;
}

int Mesh3DBinding::setDrawRange(lua_State* L) {
    Mesh3D& mesh = lua::Userdata::check<Mesh3D>(L, 1);
    mesh.setDrawRange(lua_isnil(L, 3) ? std::nullopt : std::optional(readDrawRange(L, 3)));
    return 0;
}

// Takes `updateVertices({positions = ..., first = 1})` with the attributes of the mesh for the vertices from `first`, counted from 1.
int Mesh3DBinding::updateVertices(lua_State* L) {
    Mesh3D& mesh = lua::Userdata::check<Mesh3D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kAttributeFields, kUpdateFields});
    MeshData3D data;
    readVertices(L, 2, data);
    std::uint32_t first = 1;
    fields.read("first", first);
    if (first < 1) {
        throw std::invalid_argument("An update of the vertices of a mesh counts its first vertex from 1.");
    }

    mesh.updateVertices(lua::Runtime::getEngine(L).getGraphics(), data, first - 1);
    return 0;
}

// Takes `updateIndices(indices, first)`, with the place of the first index counted from 1 and indices as `newMesh` takes them, in the size of the indices of the mesh.
int Mesh3DBinding::updateIndices(lua_State* L) {
    Mesh3D& mesh = lua::Userdata::check<Mesh3D>(L, 1);
    const std::vector<std::uint32_t> indices = readIndices(L, 2, mesh.getIndexType());
    const auto first = lua::Stack::read<std::optional<std::uint32_t>>(L, 3).value_or(1);
    if (first < 1) {
        throw std::invalid_argument("An update of the indices of a mesh counts its first index from 1.");
    }

    mesh.updateIndices(lua::Runtime::getEngine(L).getGraphics(), indices, first - 1);
    return 0;
}

// The script takes a copy of the data, which it may change, and the skin weights that the mesh took beside its data, or `nil`.
int Mesh3DBinding::readKeptData(lua_State* L) {
    const std::shared_ptr<const Mesh3D::KeptData> kept = lua::Userdata::check<Mesh3D>(L, 1).getKeptData();
    if (!kept) {
        throw std::logic_error("The mesh keeps no data on the CPU. Make it, or load its model, with the option \"keepData\" to read its data.");
    }

    lua::Userdata::emplace<MeshData3D>(L, std::make_shared<MeshData3D>(kept->data));
    if (kept->skinWeights) {
        lua::Userdata::emplace<haylen::animation3d::SkinWeights3D>(L, std::make_shared<haylen::animation3d::SkinWeights3D>(*kept->skinWeights));
        return 2;
    }

    return 1;
}

// Returns the meters that one repeat of the texture coordinates covers on a material slot, counted from 1, with `mesh:repeatSize(material, set)`.
int Mesh3DBinding::repeatSize(lua_State* L) {
    const Mesh3D& mesh = lua::Userdata::check<Mesh3D>(L, 1);
    const lua_Integer material = luaL_checkinteger(L, 2);
    luaL_argcheck(L, material >= 1 && material <= std::numeric_limits<std::uint32_t>::max(), 2, "must be a material slot, counted from 1");
    const lua_Integer set = luaL_optinteger(L, 3, 0);
    if (set != 0 && set != 1) {
        throw std::invalid_argument("A mesh has the sets of texture coordinates 0 and 1.");
    }

    lua::Stack::push(L, mesh.getRepeatSize(static_cast<std::uint32_t>(material - 1), static_cast<int>(set)));
    return 1;
}

// Returns a table of the nearest hit in the space of the mesh, with the submesh and the triangle counted from 1, or nil.
int Mesh3DBinding::raycast(lua_State* L) {
    const Mesh3D& mesh = lua::Userdata::check<Mesh3D>(L, 1);
    const auto ray = lua::Stack::read<haylen::math::Ray3D>(L, 2);
    const std::optional<Mesh3D::Hit> hit = mesh.raycast(ray);
    if (hit) {
        pushHit(L, *hit);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// Returns the list of every hit from the start of the ray, each a table as `raycast` returns it.
int Mesh3DBinding::raycastAll(lua_State* L) {
    const Mesh3D& mesh = lua::Userdata::check<Mesh3D>(L, 1);
    std::vector<Mesh3D::Hit> hits;
    mesh.raycastAll(lua::Stack::read<haylen::math::Ray3D>(L, 2), hits);
    lua_createtable(L, static_cast<int>(hits.size()), 0);
    for (std::size_t index = 0; index < hits.size(); ++index) {
        pushHit(L, hits[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

void Mesh3DBinding::pushHit(lua_State* L, const Mesh3D::Hit& hit) {
    lua_createtable(L, 0, 8);
    lua::Stack::push(L, hit.submesh + 1);
    lua_setfield(L, -2, "submesh");
    lua::Stack::push(L, hit.triangle + 1);
    lua_setfield(L, -2, "triangle");
    lua::Stack::push(L, hit.point);
    lua_setfield(L, -2, "point");
    lua::Stack::push(L, hit.normal);
    lua_setfield(L, -2, "normal");
    lua::Stack::push(L, hit.smoothNormal);
    lua_setfield(L, -2, "smoothNormal");
    lua::Stack::push(L, hit.uv);
    lua_setfield(L, -2, "uv");
    lua::Stack::push(L, hit.front);
    lua_setfield(L, -2, "front");
    lua::Stack::push(L, hit.distance);
    lua_setfield(L, -2, "distance");
}

int Mesh3DBinding::getJointCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Mesh3D>(L, 1).getDeformation().jointCount);
    return 1;
}

int Mesh3DBinding::getInfluenceCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Mesh3D>(L, 1).getDeformation().influenceCount);
    return 1;
}

int Mesh3DBinding::getMorphTargetCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Mesh3D>(L, 1).getDeformation().morphTargetCount);
    return 1;
}

void Mesh3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Mesh3D>(L).property("vertexCount", &lua::Binding::method<&Mesh3D::getVertexCount>).property("indexCount", &lua::Binding::method<&Mesh3D::getIndexCount>).property("indexType", &lua::Binding::method<&Mesh3D::getIndexType>).property("layout", &lua::Binding::method<&Mesh3D::getLayout>).property("dynamic", &lua::Binding::method<&Mesh3D::isDynamic>).property("written", &lua::Binding::method<&Mesh3D::isWritten>).property("vertexBuffers", &lua::Binding::native<&getVertexBuffers>).property("drawArguments", &lua::Binding::native<&getDrawArguments>).property("pickable", &lua::Binding::method<&Mesh3D::isPickable>).property("keepData", &lua::Binding::method<&Mesh3D::hasKeptData>).property("shadowVolume", &lua::Binding::native<&getShadowVolume>).property("attributes", &lua::Binding::native<&getAttributes>).property("pool", &lua::Binding::native<&getPool>).property("submeshes", &lua::Binding::native<&getSubmeshes>).property("lods", &lua::Binding::native<&getLods>).property("box", &lua::Binding::method<&Mesh3D::getBox>).property("sphere", &lua::Binding::method<&Mesh3D::getSphere>).property("jointCount", &lua::Binding::native<&getJointCount>).property("influenceCount", &lua::Binding::native<&getInfluenceCount>).property("morphTargetCount", &lua::Binding::native<&getMorphTargetCount>).property("streamed", &lua::Binding::method<&Mesh3D::isStreamed>).property("loadedLevel", &lua::Binding::method<&Mesh3D::getLoadedLevel>).property("drawRange", &lua::Binding::native<&getDrawRange>, &lua::Binding::native<&setDrawRange>).method<&Mesh3D::setBounds>("setBounds").method<&Mesh3D::requestLevel>("requestLevel").method<&Mesh3D::markWritten>("markWritten").function("beginMotion", &lua::Binding::native<&beginMotion>).method<&Mesh3D::clearMotion>("clearMotion").function("updateVertices", &lua::Binding::native<&updateVertices>).function("updateIndices", &lua::Binding::native<&updateIndices>).function("raycast", &lua::Binding::native<&raycast>).function("raycastAll", &lua::Binding::native<&raycastAll>).function("repeatSize", &lua::Binding::native<&repeatSize>).function("data", &lua::Binding::native<&readKeptData>).install();
    lua::RegisteredObjects::add<Mesh3D>(L);
}

} // namespace haylen::lua::graphics3d
