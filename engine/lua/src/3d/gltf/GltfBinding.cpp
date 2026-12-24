#include "3d/gltf/GltfBinding.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <exception>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/FloatBufferBinding.hpp"
#include "graphics/ImageBinding.hpp"
#include "haylen/3d/gltf/AccessorReader.hpp"
#include "haylen/3d/gltf/AnimationPointer.hpp"
#include "haylen/3d/gltf/ExtensionDocument.hpp"
#include "haylen/3d/gltf/ExtensionSet.hpp"
#include "haylen/3d/gltf/Extensions.hpp"
#include "haylen/3d/gltf/GltfPlugin.hpp"
#include "haylen/3d/gltf/Writer.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "runtime/Owners.hpp"
#include "varn/dataview/DataView.h"
#include "varn/dataview/DataViewModule.h"

namespace haylen::lua::gltf {

using haylen::gltf::Document;

int GltfBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"addExtension", &lua::Binding::native<&addExtension>},
        {"read", &lua::Binding::native<&read>},
        {"readAsync", &lua::Binding::native<&readAsync>},
        {"decode", &lua::Binding::native<&decode>},
        {"decodeAsync", &lua::Binding::native<&decodeAsync>},
        {"encode", &lua::Binding::native<&encode>},
        {"encodeAsync", &lua::Binding::native<&encodeAsync>},
        {"write", &lua::Binding::native<&write>},
        {"writeAsync", &lua::Binding::native<&writeAsync>},
        {"parsePointer", &lua::Binding::native<&parsePointer>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void GltfBinding::push(lua_State* L, std::shared_ptr<Document> document) {
    lua::Userdata::emplace<Document>(L, std::move(document));
}

int GltfBinding::read(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    assets::Manager& assets = engine.getAssets();
    const std::string path = assets.locate(lua::Stack::read<std::string_view>(L, 1));
    assets.requireLocal(path);
    const haylen::gltf::Limits limits = readLimits(L, 2, {});
    const std::shared_ptr<const haylen::gltf::ExtensionSet> extensions = getExtensions(engine).getSet();
    haylen::gltf::Reader reader = haylen::gltf::Reader::open(engine.getPackage(), path, limits, extensions);
    for (const std::string& file : reader.getExternalFiles()) {
        assets.requireLocal(file);
    }

    reader.loadResources();
    push(L, std::make_shared<Document>(reader.finish(haylen::gltf::Reader::Empty::Awaited)));
    applyReaders(L, -1, *extensions, limits);
    return 1;
}

// The owner and the cancellation of the options end the lifetime that every step of the read runs with, so a read that they give up brings, opens and loads nothing more. The document names the files beside it as it opens, so all of them come down together.
int GltfBinding::readAsync(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const std::string path = engine.getAssets().locate(lua::Stack::read<std::string_view>(L, 1));
    const haylen::gltf::Limits limits = readLimits(L, 2, lua::Promise::kTieOptions);
    lua_State* main = lua::Runtime::getMainThread(L);
    const lua::Promise promise(engine);
    const auto steps = std::make_shared<haylen::core::LifetimeSource>();
    const haylen::core::Lifetime lifetime = steps->getLifetime();
    // clang-format off
    const auto readDocument = [limits, extensions = getExtensions(engine).getSet()](assets::Manager::Request& request) {
        auto reader = std::make_shared<haylen::gltf::Reader>(haylen::gltf::Reader::open(*request.package, request.path, request.reader, limits, extensions));
        request.expect(reader->getExternalFiles());
        reader->loadResources();
        return reader;
    };
    const auto settle = [&engine, main, promise, lifetime, limits](const haylen::core::Result<SharedReader, assets::LoadError>& reader) {
        if (reader.isOk()) {
            finishAsync(engine, main, promise, lifetime, reader.getValue(), limits);
        } else {
            promise.reject(reader.getFailure().getFailure());
        }
    };
    // clang-format on
    engine.getAssets().readAsync<haylen::gltf::Reader>(path, readDocument, settle, lifetime);
    promise.tie(L, 2, "gltf.readAsync", [steps] { steps->end(); });
    promise.push(L);
    return 1;
}

int GltfBinding::decode(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    const std::string_view bytes = lua::TypeConverter::readBytes(L, 2);
    const haylen::gltf::Limits limits = readLimits(L, 3, {});
    const std::shared_ptr<const haylen::gltf::ExtensionSet> extensions = getExtensions(lua::Runtime::getEngine(L)).getSet();
    const std::span<const std::uint8_t> data(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
    haylen::gltf::Reader reader = haylen::gltf::Reader::open(data, name, limits, extensions);
    push(L, std::make_shared<Document>(reader.finish(haylen::gltf::Reader::Empty::Awaited)));
    applyReaders(L, -1, *extensions, limits);
    return 1;
}

int GltfBinding::parsePointer(lua_State* L) {
    const std::optional<haylen::gltf::AnimationPointer> pointer = haylen::gltf::AnimationPointer::parse(lua::Stack::read<std::string_view>(L, 1));
    if (!pointer) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 4);
    set(L, "object", pointer->object);
    set(L, "index", pointer->index);
    set(L, "property", pointer->property);
    if (pointer->texture != haylen::gltf::AnimationPointer::Texture::None) {
        set(L, "texture", pointer->texture);
    }

    if (pointer->object == haylen::gltf::AnimationPointer::Object::AudioNode) {
        set(L, "graph", pointer->graph);
    }

    return 1;
}

// The bytes are copied once, so the task pool reads them while Lua runs on, and the owner and the cancellation of the options give the read up.
int GltfBinding::decodeAsync(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    const std::string_view view = lua::TypeConverter::readBytes(L, 2);
    auto bytes = std::make_shared<const std::vector<std::uint8_t>>(view.begin(), view.end());
    const haylen::gltf::Limits limits = readLimits(L, 3, lua::Promise::kTieOptions);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua_State* main = lua::Runtime::getMainThread(L);
    const lua::Promise promise(engine);
    const auto steps = std::make_shared<haylen::core::LifetimeSource>();
    std::shared_ptr<const haylen::gltf::ExtensionSet> extensions = getExtensions(engine).getSet();
    // clang-format off
    engine.getJobs().run([bytes = std::move(bytes), name = std::move(name), limits, extensions = std::move(extensions)] {
        haylen::gltf::Reader reader = haylen::gltf::Reader::open(*bytes, name, limits, extensions);
        return std::make_shared<Document>(reader.finish(haylen::gltf::Reader::Empty::Awaited));
    }, [&engine, main, promise, limits](haylen::core::Result<std::shared_ptr<Document>> result) {
        if (!result.isOk()) {
            promise.reject(std::move(result).getFailure());
            return;
        }

        resolveDocument(engine, main, promise, std::move(result).getValue(), limits);
    }, {.owner = steps->getLifetime()});
    // clang-format on
    promise.tie(L, 3, "gltf.decodeAsync", [steps] { steps->end(); });
    promise.push(L);
    return 1;
}

int GltfBinding::encode(lua_State* L) {
    const std::vector<std::uint8_t> bytes = haylen::gltf::Writer::write(lua::Userdata::check<Document>(L, 1));
    lua_pushlstring(L, reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return 1;
}

// The task pool shares the document with the app, which never changes it.
int GltfBinding::encodeAsync(lua_State* L) {
    const std::shared_ptr<const Document> document = shareDocument(L);
    lua::Promise::checkOptions(L, 2);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getJobs().run([document] { return haylen::gltf::Writer::write(*document); }, [promise](haylen::core::Result<std::vector<std::uint8_t>> result) {
        if (!result.isOk()) {
            promise.reject(std::move(result).getFailure());
            return;
        }

        const auto bytes = std::make_shared<const std::vector<std::uint8_t>>(std::move(result).getValue());
        promise.resolveWith([bytes](lua_State* state) { lua_pushlstring(state, reinterpret_cast<const char*>(bytes->data()), bytes->size()); });
    }, {.owner = cancellation->getLifetime()});
    // clang-format on
    promise.tie(L, 2, "gltf.encodeAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

int GltfBinding::write(lua_State* L) {
    const Document& document = lua::Userdata::check<Document>(L, 1);
    const std::string path = lua::Stack::read<std::string>(L, 2);
    lua::Runtime::getEngine(L).getStorage().write(path, haylen::gltf::Writer::write(document));
    return 0;
}

int GltfBinding::writeAsync(lua_State* L) {
    const std::shared_ptr<const Document> document = shareDocument(L);
    std::string path = lua::Stack::read<std::string>(L, 2);
    lua::Promise::checkOptions(L, 3);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    const haylen::core::Lifetime lifetime = cancellation->getLifetime();
    // clang-format off
    const auto finish = [promise](haylen::core::Result<void> result) { promise.settle(std::move(result)); };
    engine.getJobs().run([document] {
        return haylen::gltf::Writer::write(*document);
    }, [&files = engine.getStorage(), path = std::move(path), promise, finish, lifetime](haylen::core::Result<std::vector<std::uint8_t>> result) {
        if (!result.isOk()) {
            promise.reject(std::move(result).getFailure());
            return;
        }

        static_cast<void>(files.writeAsync(path, std::move(result).getValue(), finish, lifetime));
    }, {.owner = lifetime});
    // clang-format on
    promise.tie(L, 3, "gltf.writeAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

haylen::gltf::Limits GltfBinding::readLimits(lua_State* L, int index, Table::FieldNames extra) {
    haylen::gltf::Limits limits;
    const std::optional<lua::Options> fields = lua::Options::find(L, index, {kLimitFields, extra});
    if (!fields) {
        return limits;
    }

    fields->read("maxJsonBytes", limits.maxJsonBytes);
    fields->read("maxJsonDepth", limits.maxJsonDepth);
    fields->read("maxNodeDepth", limits.maxNodeDepth);
    fields->read("maxJointSets", limits.maxJointSets);
    fields->read("maxBufferBytes", limits.maxBufferBytes);
    fields->read("maxValueBytes", limits.maxValueBytes);
    fields->read("maxDataUriBytes", limits.maxDataUriBytes);
    fields->read("maxImageBytes", limits.maxImageBytes);
    fields->read("maxAudioBytes", limits.maxAudioBytes);
    fields->read("maxLightProfileBytes", limits.maxLightProfileBytes);
    fields->read("maxShaderBytes", limits.maxShaderBytes);
    fields->read("maxFileBytes", limits.maxFileBytes);
    fields->read("maxObjects", limits.maxObjects);
    return limits;
}

void GltfBinding::finishAsync(haylen::core::Engine& engine, lua_State* main, const lua::Promise& promise, const haylen::core::Lifetime& lifetime, const SharedReader& reader, const haylen::gltf::Limits& limits) {
    // clang-format off
    engine.getJobs().run([reader] {
        return std::make_shared<Document>(reader->finish(haylen::gltf::Reader::Empty::Awaited));
    }, [&engine, main, promise, limits](haylen::core::Result<std::shared_ptr<Document>> result) {
        if (!result.isOk()) {
            promise.reject(std::move(result).getFailure());
            return;
        }

        resolveDocument(engine, main, promise, std::move(result).getValue(), limits);
    }, {.owner = lifetime});
    // clang-format on
}

// The readers run once on the frame thread before the promise resolves, so every coroutine that awaits it receives the one document they read, and a reader that fails rejects the promise with its error.
void GltfBinding::resolveDocument(haylen::core::Engine& engine, lua_State* main, const lua::Promise& promise, std::shared_ptr<Document> document, const haylen::gltf::Limits& limits) {
    const std::shared_ptr<const haylen::gltf::ExtensionSet> extensions = getExtensions(engine).getSet();
    auto held = std::make_shared<lua::Reference>();
    try {
        // clang-format off
        lua::Runtime::protectedRun(main, [&document, &extensions, &limits, &held](lua_State* L) {
            push(L, std::move(document));
            applyReaders(L, -1, *extensions, limits);
            *held = lua::Reference(L, -1);
            lua_pop(L, 1);
        });
        // clang-format on
    } catch (const std::exception& exception) {
        promise.reject(haylen::core::Failure::from(exception));
        return;
    }

    promise.resolveWith([held](lua_State* L) { held->push(L); });
}

int GltfBinding::addExtension(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    const int owner = pushOwner(L, 2);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime{};
    haylen::core::Connection connection = getExtensions(lua::Runtime::getEngine(L)).add(name, lifetime, nullptr, hasReader(L, 2));
    setReader(L, name, 2, owner, connection);
    lua::Owners::pushConnection(L, owner, std::move(connection));
    return 1;
}

int GltfBinding::pushOwner(lua_State* L, int index) {
    const std::optional<lua::Options> fields = lua::Options::find(L, index, {kExtensionFields});
    if (fields) {
        const int read = lua_getfield(L, index, "read");
        lua_pop(L, 1);
        if (read != LUA_TNIL && read != LUA_TFUNCTION) {
            throw std::runtime_error("The option \"read\" of \"gltf.addExtension\" takes a function.");
        }
    }

    return lua::Owners::pushOwner(L, fields);
}

bool GltfBinding::hasReader(lua_State* L, int options) {
    if (!lua_istable(L, options)) {
        return false;
    }

    const bool reads = lua_getfield(L, options, "read") == LUA_TFUNCTION;
    lua_pop(L, 1);
    return reads;
}

// A reader stays with the name while the extension is blocked, the readers run only for the names that are added and not blocked, and an extension added again without a reader drops the reader that it had before.
void GltfBinding::setReader(lua_State* L, const std::string& name, int options, int owner, const haylen::core::Connection& extension) {
    ExtensionReader reader{.function = nullptr, .extension = extension, .previous = nullptr};
    if (lua_istable(L, options)) {
        reader.function = lua::Owners::readFunction(L, options, "read", owner);
    }

    luaL_getsubtable(L, LUA_REGISTRYINDEX, kReaders);
    const int readers = lua_gettop(L);
    if (lua_getfield(L, readers, name.c_str()) == LUA_TUSERDATA) {
        const ExtensionReader& held = lua::Userdata::check<ExtensionReader>(L, -1);
        if (held.extension.isConnected()) {
            reader.previous = std::make_shared<const ExtensionReader>(ExtensionReader{.function = held.function, .extension = held.extension, .previous = nullptr});
        } else if (held.previous != nullptr && held.previous->extension.isConnected()) {
            // The held reader came with a load that failed, and the one before it still runs.
            reader.previous = held.previous;
        }
    }

    lua::Userdata::emplace<ExtensionReader>(L, std::move(reader));
    lua_setfield(L, readers, name.c_str());
    lua_settop(L, readers - 1);
}

// The bytes that the readers unpacked are checked once all of them ran, since one accessor may take the bytes that another one names, such as the indices of the vertices of a mesh.
void GltfBinding::applyReaders(lua_State* L, int index, const haylen::gltf::ExtensionSet& extensions, const haylen::gltf::Limits& limits) {
    const int document = lua_absindex(L, index);
    luaL_getsubtable(L, LUA_REGISTRYINDEX, kReaders);
    const int table = lua_gettop(L);

    // The readers follow the order of the extensions that the document uses, as pairs of a name and a function.
    lua_newtable(L);
    const int readers = lua_gettop(L);
    int count = 0;
    for (const std::string& name : lua::Userdata::check<Document>(L, document).extensionsUsed) {
        if (extensions.find(name) == nullptr || lua_getfield(L, table, name.c_str()) != LUA_TUSERDATA) {
            lua_settop(L, readers);
            continue;
        }

        const ExtensionReader* reader = &lua::Userdata::check<ExtensionReader>(L, -1);
        if (!reader->extension.isConnected() && reader->previous != nullptr) {
            reader = reader->previous.get();
        }

        if (reader->function != nullptr && reader->function->push(L)) {
            lua::Stack::push(L, name);
            lua_rawseti(L, readers, 2 * count + 1);
            lua_rawseti(L, readers, 2 * count + 2);
            ++count;
        }

        lua_settop(L, readers);
    }

    if (count == 0) {
        lua_settop(L, document);
        return;
    }

    ExtensionReading& reading = lua::Userdata::emplace<ExtensionReading>(L, ExtensionReading{.limits = limits, .filled = {}, .target = std::nullopt});
    reading.target.emplace(lua::Userdata::check<Document>(L, document), reading.limits);
    lua::Userdata::setField(L, document, kReading, lua_gettop(L));
    pushGraph(L, document);
    const int graph = lua_gettop(L);
    readHolders(L, document, graph, document, readers, count);
    for (const char* list : kLists) {
        lua_getfield(L, graph, list);
        const lua_Integer size = static_cast<lua_Integer>(lua_rawlen(L, -1));
        for (lua_Integer position = 1; position <= size; ++position) {
            lua_rawgeti(L, -1, position);
            readObject(L, document, lua_gettop(L), readers, count);
            lua_pop(L, 1);
        }

        lua_pop(L, 1);
    }

    if (!reading.filled.empty()) {
        reading.target->check(reading.filled);
    }

    lua_pushnil(L);
    lua::Userdata::setField(L, document, kReading, lua_gettop(L));
    lua_settop(L, document);
}

void GltfBinding::readObject(lua_State* L, int document, int object, int readers, int count) {
    readHolders(L, document, object, object, readers, count);
    for (const char* field : kNestedObjects) {
        if (lua_getfield(L, object, field) == LUA_TTABLE) {
            const int nested = lua_gettop(L);
            readHolders(L, document, nested, nested, readers, count);
        }

        lua_pop(L, 1);
    }

    for (const char* field : kNestedLists) {
        if (lua_getfield(L, object, field) == LUA_TTABLE) {
            const lua_Integer size = static_cast<lua_Integer>(lua_rawlen(L, -1));
            for (lua_Integer position = 1; position <= size; ++position) {
                lua_rawgeti(L, -1, position);
                const int nested = lua_gettop(L);
                readHolders(L, document, nested, nested, readers, count);
                lua_pop(L, 1);
            }
        }

        lua_pop(L, 1);
    }
}

// Calls `read(data, object, document)` for each extension of the object that has a reader, and the value it returns takes the place of the data unless it is nil.
void GltfBinding::readHolders(lua_State* L, int document, int table, int object, int readers, int count) {
    for (const char* key : kExtensionHolders) {
        if (lua_getfield(L, table, key) != LUA_TTABLE) {
            lua_pop(L, 1);
            continue;
        }

        const int holder = lua_gettop(L);
        for (int reader = 0; reader < count; ++reader) {
            lua_rawgeti(L, readers, 2 * reader + 1);
            const int name = lua_gettop(L);
            if (lua_getfield(L, holder, lua_tostring(L, name)) == LUA_TNIL) {
                lua_settop(L, holder);
                continue;
            }

            lua_rawgeti(L, readers, 2 * reader + 2);
            lua_insert(L, -2);
            lua_pushvalue(L, object);
            lua_pushvalue(L, document);
            lua_call(L, 3, 1);
            if (lua_isnil(L, -1)) {
                lua_settop(L, holder);
                continue;
            }

            lua_setfield(L, holder, lua_tostring(L, name));
            lua_settop(L, holder);
        }

        lua_pop(L, 1);
    }
}

haylen::gltf::Extensions& GltfBinding::getExtensions(haylen::core::Engine& engine) {
    return engine.getService<haylen::gltf::GltfPlugin>().getExtensions();
}

ExtensionReading& GltfBinding::checkReading(lua_State* L) {
    lua::Userdata::pushField(L, 1, kReading);
    auto* reading = lua::Userdata::test<ExtensionReading>(L, -1);
    lua_pop(L, 1);
    if (reading == nullptr) {
        throw std::runtime_error("A document takes bytes only while the function \"read\" of an extension that \"gltf.addExtension\" added reads it.");
    }

    return *reading;
}

std::shared_ptr<const Document> GltfBinding::shareDocument(lua_State* L) {
    const std::shared_ptr<Document>& document = lua::Userdata::checkShared<Document>(L, 1);
    lua::Userdata::pushField(L, 1, kReading);
    const bool reads = !lua_isnil(L, -1);
    lua_pop(L, 1);
    if (reads) {
        return std::make_shared<const Document>(*document);
    }

    return document;
}

int GltfBinding::readBufferView(lua_State* L) {
    Document& document = lua::Userdata::check<Document>(L, 1);
    const std::size_t bufferView = checkObject(L, 2, "bufferViews", document.bufferViews.size());
    const std::span<const std::uint8_t> bytes = haylen::gltf::ExtensionDocument(document, {}).getBytes(bufferView);
    varn::dataview::DataView view = varn::dataview::DataView::allocate(bytes.size());
    std::memcpy(view.data(), bytes.data(), bytes.size());
    varn::dataview::DataViewModule::push(L, std::move(view));
    return 1;
}

int GltfBinding::addBufferView(lua_State* L) {
    Document& document = lua::Userdata::check<Document>(L, 1);
    ExtensionReading& reading = checkReading(L);
    const std::string_view bytes = lua::TypeConverter::readBytes(L, 2);
    std::uint32_t byteStride = 0;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kBufferViewFields})) {
        fields->read("byteStride", byteStride);
    }

    const std::size_t bufferView = reading.target->addBufferView({bytes.begin(), bytes.end()}, byteStride);
    const std::size_t buffer = document.bufferViews[bufferView].buffer;
    pushGraph(L, 1);
    const int graph = lua_gettop(L);
    addObject(L, graph, "buffers", buffer);
    fillBuffer(L, document.buffers[buffer]);
    addObject(L, graph, "bufferViews", bufferView);
    fillBufferView(L, graph, document.bufferViews[bufferView]);
    return 1;
}

int GltfBinding::setAccessorView(lua_State* L) {
    Document& document = lua::Userdata::check<Document>(L, 1);
    ExtensionReading& reading = checkReading(L);
    const std::size_t accessor = checkObject(L, 2, "accessors", document.accessors.size());
    const std::size_t bufferView = checkObject(L, 3, "bufferViews", document.bufferViews.size());
    const std::uint64_t byteOffset = lua_isnoneornil(L, 4) ? 0 : lua::Stack::read<std::uint64_t>(L, 4);
    reading.target->setAccessorView(accessor, bufferView, byteOffset);
    reading.filled.push_back(accessor);

    pushGraph(L, 1);
    const int graph = lua_gettop(L);
    pushReference(L, graph, "accessors", accessor);
    setReference(L, graph, "bufferView", "bufferViews", bufferView);
    set(L, "byteOffset", byteOffset);
    return 0;
}

void GltfBinding::addObject(lua_State* L, int graph, const char* list, std::size_t index) {
    lua_getfield(L, graph, list);
    lua_createtable(L, 0, 8);
    set(L, "index", index);
    lua_pushvalue(L, -1);
    lua_rawseti(L, -3, static_cast<lua_Integer>(index + 1));
    lua_remove(L, -2);
}

int GltfBinding::graphField(lua_State* L) {
    pushGraph(L, 1);
    lua_pushvalue(L, 2);
    lua_rawget(L, -2);
    return 1;
}

void GltfBinding::pushGraph(lua_State* L, int index) {
    const int document = lua_absindex(L, index);
    lua::Userdata::pushField(L, document, "graph");
    if (!lua_isnil(L, -1)) {
        return;
    }

    lua_pop(L, 1);
    buildGraph(L, lua::Userdata::check<Document>(L, document));
    lua::Userdata::setField(L, document, "graph", lua_gettop(L));
}

std::size_t GltfBinding::checkObject(lua_State* L, int index, const char* list, std::size_t count) {
    const std::string refusal = "The argument " + std::to_string(index) + " is not a table of the list \"" + list + "\" of this document.";
    if (!lua_istable(L, index)) {
        throw std::invalid_argument(refusal);
    }

    lua_getfield(L, index, "index");
    const lua_Integer position = lua_isinteger(L, -1) != 0 ? lua_tointeger(L, -1) : -1;
    lua_pop(L, 1);
    if (position < 0 || static_cast<std::size_t>(position) >= count) {
        throw std::invalid_argument(refusal);
    }

    // The table must be the one of this document, so a table of another document never reads this one.
    pushGraph(L, 1);
    lua_getfield(L, -1, list);
    lua_rawgeti(L, -1, position + 1);
    const bool same = lua_rawequal(L, -1, index) != 0;
    lua_pop(L, 3);
    if (!same) {
        throw std::invalid_argument(refusal);
    }

    return static_cast<std::size_t>(position);
}

int GltfBinding::readAccessor(lua_State* L) {
    const Document& document = lua::Userdata::check<Document>(L, 1);
    const std::size_t accessor = checkObject(L, 2, "accessors", document.accessors.size());
    const std::vector<float> values = haylen::gltf::AccessorReader::readFloats(document, accessor);
    if (values.size() > haylen::core::FloatBuffer::kMaxSize) {
        throw std::invalid_argument("The accessor holds more values than a float buffer takes, so read it from C++.");
    }

    auto buffer = std::make_shared<haylen::core::FloatBuffer>(values.size());
    buffer->set(0, values);
    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, std::move(buffer));
    return 1;
}

int GltfBinding::readDoubles(lua_State* L) {
    const Document& document = lua::Userdata::check<Document>(L, 1);
    const std::size_t accessor = checkObject(L, 2, "accessors", document.accessors.size());
    lua::Stack::push(L, haylen::gltf::AccessorReader::readDoubles(document, accessor));
    return 1;
}

int GltfBinding::readUnsigned(lua_State* L) {
    const Document& document = lua::Userdata::check<Document>(L, 1);
    const std::size_t accessor = checkObject(L, 2, "accessors", document.accessors.size());
    lua::Stack::push(L, haylen::gltf::AccessorReader::readUnsigned(document, accessor));
    return 1;
}

int GltfBinding::decodeImage(lua_State* L) {
    const Document& document = lua::Userdata::check<Document>(L, 1);
    const std::size_t image = checkObject(L, 2, "images", document.images.size());
    const auto& decoders = lua::Runtime::getEngine(L).getService<haylen::graphics::ImageDecoders>();
    lua::graphics::ImageBinding::push(L, document.decodeImage(image, lua::graphics::ImageBinding::readMaxSide(L, 3), decoders));
    return 1;
}

int GltfBinding::readLightProfile(lua_State* L) {
    const Document& document = lua::Userdata::check<Document>(L, 1);
    const std::size_t profile = checkObject(L, 2, "lightProfiles", document.lightProfiles.size());
    const std::span<const std::uint8_t> bytes = document.getLightProfileBytes(profile);
    lua_pushlstring(L, reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return 1;
}

int GltfBinding::readVideo(lua_State* L) {
    const Document& document = lua::Userdata::check<Document>(L, 1);
    const std::size_t video = checkObject(L, 2, "videos", document.videos.size());
    const std::span<const std::uint8_t> bytes = document.getVideoBytes(video);
    lua_pushlstring(L, reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return 1;
}

int GltfBinding::readAudioClip(lua_State* L) {
    const Document& document = lua::Userdata::check<Document>(L, 1);
    const std::size_t clip = checkObject(L, 2, "audioClips", document.audioClips.size());
    const std::span<const std::uint8_t> bytes = document.getAudioBytes(clip);
    lua_pushlstring(L, reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return 1;
}

int GltfBinding::decodeImageAsync(lua_State* L) {
    const std::shared_ptr<const Document> document = shareDocument(L);
    const std::size_t image = checkObject(L, 2, "images", document->images.size());
    const int maxSide = lua::graphics::ImageBinding::readMaxSide(L, 3, lua::Promise::kTieOptions);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    // clang-format off
    engine.getJobs().run([document, image, maxSide, &decoders = engine.getService<haylen::graphics::ImageDecoders>()] {
        return document->decodeImage(image, maxSide, decoders);
    }, [promise](haylen::core::Result<haylen::graphics::Image> result) {
        if (!result.isOk()) {
            promise.reject(std::move(result).getFailure());
            return;
        }

        auto decoded = std::make_shared<haylen::graphics::Image>(std::move(result).getValue());
        promise.resolveWith([decoded](lua_State* state) { lua::Userdata::emplace<haylen::graphics::Image>(state, decoded); });
    });
    // clang-format on
    promise.tie(L, 3, "document:decodeImageAsync");
    promise.push(L);
    return 1;
}

void GltfBinding::pushReference(lua_State* L, int graph, const char* list, std::optional<std::size_t> index) {
    if (!index) {
        lua_pushnil(L);
        return;
    }

    lua_getfield(L, graph, list);
    lua_rawgeti(L, -1, static_cast<lua_Integer>(*index + 1));
    lua_remove(L, -2);
}

void GltfBinding::setReference(lua_State* L, int graph, const char* key, const char* list, std::optional<std::size_t> index) {
    pushReference(L, graph, list, index);
    lua_setfield(L, -2, key);
}

void GltfBinding::pushIndices(lua_State* L, int graph, const char* list, std::span<const std::size_t> indices) {
    lua_createtable(L, static_cast<int>(indices.size()), 0);
    for (std::size_t index = 0; index < indices.size(); ++index) {
        pushReference(L, graph, list, indices[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void GltfBinding::setIndices(lua_State* L, int graph, const char* key, const char* list, std::span<const std::size_t> indices) {
    pushIndices(L, graph, list, indices);
    lua_setfield(L, -2, key);
}

void GltfBinding::setAttributes(lua_State* L, int graph, const char* key, const std::vector<haylen::gltf::Mesh::Attribute>& attributes) {
    lua_createtable(L, 0, static_cast<int>(attributes.size()));
    for (const haylen::gltf::Mesh::Attribute& attribute : attributes) {
        setReference(L, graph, attribute.name.c_str(), "accessors", attribute.accessor);
    }

    lua_setfield(L, -2, key);
}

void GltfBinding::setTextureInfo(lua_State* L, int graph, const char* key, const std::optional<haylen::gltf::Material::TextureInfo>& texture) {
    if (!texture) {
        return;
    }

    lua_createtable(L, 0, 5);
    setReference(L, graph, "texture", "textures", texture->index);
    set(L, "texCoord", texture->texCoord);
    if (texture->transform) {
        lua_createtable(L, 0, 4);
        set(L, "offset", texture->transform->offset);
        set(L, "rotation", texture->transform->rotation);
        set(L, "scale", texture->transform->scale);
        if (texture->transform->texCoord) {
            set(L, "texCoord", *texture->transform->texCoord);
        }

        lua_setfield(L, -2, "transform");
    }

    setJson(L, "extras", texture->extras);
    setJson(L, "extensions", texture->extensions);
    lua_setfield(L, -2, key);
}

void GltfBinding::setJson(lua_State* L, const char* key, const haylen::core::Json& value) {
    if (value.is_null()) {
        return;
    }

    lua::JsonConverter::push(L, value);
    lua_setfield(L, -2, key);
}

void GltfBinding::beginObject(lua_State* L, int graph, const char* list, std::size_t index, const std::string& name) {
    pushReference(L, graph, list, index);
    if (!name.empty()) {
        set(L, "name", name);
    }
}

void GltfBinding::endObject(lua_State* L, const haylen::core::Json& extras, const haylen::core::Json& extensions) {
    setJson(L, "extras", extras);
    setJson(L, "extensions", extensions);
    lua_pop(L, 1);
}

void GltfBinding::fillAccessor(lua_State* L, int graph, const haylen::gltf::Accessor& accessor) {
    setReference(L, graph, "bufferView", "bufferViews", accessor.bufferView);
    set(L, "byteOffset", accessor.byteOffset);
    set(L, "componentType", accessor.componentType);
    set(L, "normalized", accessor.normalized);
    set(L, "count", accessor.count);
    set(L, "type", accessor.type);
    if (!accessor.min.empty()) {
        set(L, "min", accessor.min);
    }

    if (!accessor.max.empty()) {
        set(L, "max", accessor.max);
    }

    if (!accessor.sparse) {
        return;
    }

    const haylen::gltf::Accessor::Sparse& sparse = *accessor.sparse;
    lua_createtable(L, 0, 8);
    set(L, "count", sparse.count);
    setReference(L, graph, "indicesBufferView", "bufferViews", sparse.indicesBufferView);
    set(L, "indicesByteOffset", sparse.indicesByteOffset);
    set(L, "indicesComponentType", sparse.indicesComponentType);
    setReference(L, graph, "valuesBufferView", "bufferViews", sparse.valuesBufferView);
    set(L, "valuesByteOffset", sparse.valuesByteOffset);
    setJson(L, "extras", sparse.extras);
    setJson(L, "extensions", sparse.extensions);
    lua_setfield(L, -2, "sparse");
}

void GltfBinding::fillAnimation(lua_State* L, int graph, const Document& document, std::size_t index) {
    const haylen::gltf::Animation& animation = document.animations[index];
    set(L, "duration", document.getDuration(index));
    lua_createtable(L, static_cast<int>(animation.samplers.size()), 0);
    const int samplers = lua_gettop(L);
    for (std::size_t sampler = 0; sampler < animation.samplers.size(); ++sampler) {
        const haylen::gltf::Animation::Sampler& entry = animation.samplers[sampler];
        lua_createtable(L, 0, 6);
        set(L, "index", sampler);
        setReference(L, graph, "input", "accessors", entry.input);
        setReference(L, graph, "output", "accessors", entry.output);
        set(L, "interpolation", entry.interpolation);
        setJson(L, "extras", entry.extras);
        setJson(L, "extensions", entry.extensions);
        lua_rawseti(L, samplers, static_cast<lua_Integer>(sampler + 1));
    }

    lua_createtable(L, static_cast<int>(animation.channels.size()), 0);
    for (std::size_t channel = 0; channel < animation.channels.size(); ++channel) {
        const haylen::gltf::Animation::Channel& entry = animation.channels[channel];
        lua_createtable(L, 0, 8);
        lua_rawgeti(L, samplers, static_cast<lua_Integer>(entry.sampler + 1));
        lua_setfield(L, -2, "sampler");
        setReference(L, graph, "node", "nodes", entry.node);
        set(L, "path", entry.path);
        if (entry.path == haylen::gltf::Animation::Path::Pointer) {
            set(L, "pointer", entry.pointer);
        }

        setJson(L, "extras", entry.extras);
        setJson(L, "extensions", entry.extensions);
        setJson(L, "targetExtras", entry.targetExtras);
        setJson(L, "targetExtensions", entry.targetExtensions);
        lua_rawseti(L, -2, static_cast<lua_Integer>(channel + 1));
    }

    lua_setfield(L, samplers - 1, "channels");
    lua_setfield(L, -2, "samplers");
}

void GltfBinding::fillBuffer(lua_State* L, const haylen::gltf::Buffer& buffer) {
    set(L, "storage", buffer.storage);
    if (!buffer.uri.empty()) {
        set(L, "uri", buffer.uri);
        set(L, "path", buffer.path);
    }

    set(L, "byteLength", buffer.byteLength);
}

void GltfBinding::fillBufferView(lua_State* L, int graph, const haylen::gltf::BufferView& view) {
    setReference(L, graph, "buffer", "buffers", view.buffer);
    set(L, "byteOffset", view.byteOffset);
    set(L, "byteLength", view.byteLength);
    set(L, "byteStride", view.byteStride);
    set(L, "target", view.target);
    if (!view.compression) {
        return;
    }

    const haylen::gltf::BufferView::Compression& compression = *view.compression;
    lua_createtable(L, 0, 8);
    set(L, "extension", compression.extension);
    setReference(L, graph, "buffer", "buffers", compression.buffer);
    set(L, "byteOffset", compression.byteOffset);
    set(L, "byteLength", compression.byteLength);
    set(L, "byteStride", compression.byteStride);
    set(L, "count", compression.count);
    set(L, "mode", compression.mode);
    set(L, "filter", compression.filter);
    lua_setfield(L, -2, "compression");
}

void GltfBinding::fillDraco(lua_State* L, int graph, const haylen::gltf::Mesh::Primitive::Draco& draco) {
    lua_createtable(L, 0, 2);
    setReference(L, graph, "bufferView", "bufferViews", draco.bufferView);
    lua_createtable(L, 0, static_cast<int>(draco.attributes.size()));
    for (const haylen::gltf::Mesh::Primitive::Draco::Attribute& attribute : draco.attributes) {
        lua_pushinteger(L, static_cast<lua_Integer>(attribute.id));
        lua_setfield(L, -2, attribute.name.c_str());
    }

    lua_setfield(L, -2, "attributes");
    lua_setfield(L, -2, "draco");
}

void GltfBinding::fillGaussianSplatting(lua_State* L, int graph, const haylen::gltf::Mesh::Primitive::GaussianSplatting& splatting) {
    lua_createtable(L, 0, 3);
    set(L, "colorSpace", splatting.colorSpace);
    set(L, "degree", splatting.degree);
    setReference(L, graph, "spzBufferView", "bufferViews", splatting.spzBufferView);
    lua_setfield(L, -2, "gaussianSplatting");
}

void GltfBinding::fillPointOctree(lua_State* L, int graph, const haylen::gltf::Mesh::Primitive::PointOctree& octree) {
    lua_createtable(L, 0, 3);
    setReference(L, graph, "bufferView", "bufferViews", octree.bufferView);
    set(L, "corner", octree.corner);
    set(L, "size", octree.size);
    lua_setfield(L, -2, "octree");
}

// Each mapping names its variants by their names, which `variants` of the document lists.
void GltfBinding::fillVariantMaterials(lua_State* L, int graph, const Document& document, const std::vector<haylen::gltf::Mesh::Primitive::VariantMaterial>& mappings) {
    lua_createtable(L, static_cast<int>(mappings.size()), 0);
    for (std::size_t index = 0; index < mappings.size(); ++index) {
        const haylen::gltf::Mesh::Primitive::VariantMaterial& mapping = mappings[index];
        lua_createtable(L, 0, 3);
        setReference(L, graph, "material", "materials", mapping.material);
        std::vector<std::string> names;
        names.reserve(mapping.variants.size());
        for (const std::size_t variant : mapping.variants) {
            names.push_back(document.variants[variant]);
        }

        set(L, "variants", names);
        if (!mapping.name.empty()) {
            set(L, "name", mapping.name);
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "variantMaterials");
}

void GltfBinding::fillCamera(lua_State* L, const haylen::gltf::Camera& camera) {
    set(L, "type", camera.type);
    lua_createtable(L, 0, 4);
    if (camera.type == haylen::gltf::Camera::Type::Perspective) {
        set(L, "aspectRatio", camera.perspective.aspectRatio);
        set(L, "yfov", camera.perspective.yfov);
        set(L, "zfar", camera.perspective.zfar);
        set(L, "znear", camera.perspective.znear);
        lua_setfield(L, -2, "perspective");
        return;
    }

    set(L, "xmag", camera.orthographic.xmag);
    set(L, "ymag", camera.orthographic.ymag);
    set(L, "zfar", camera.orthographic.zfar);
    set(L, "znear", camera.orthographic.znear);
    lua_setfield(L, -2, "orthographic");
}

void GltfBinding::fillLight(lua_State* L, const haylen::gltf::Light& light) {
    set(L, "type", light.type);
    set(L, "color", light.color);
    set(L, "intensity", light.intensity);
    set(L, "range", light.range);
    if (light.type != haylen::gltf::Light::Type::Spot) {
        return;
    }

    lua_createtable(L, 0, 2);
    set(L, "innerConeAngle", light.spot.innerConeAngle);
    set(L, "outerConeAngle", light.spot.outerConeAngle);
    lua_setfield(L, -2, "spot");
}

void GltfBinding::fillImageLight(lua_State* L, int graph, const haylen::gltf::ImageLight& light) {
    set(L, "rotation", light.rotation);
    set(L, "intensity", light.intensity);
    lua_createtable(L, static_cast<int>(light.irradianceCoefficients.size()), 0);
    for (std::size_t index = 0; index < light.irradianceCoefficients.size(); ++index) {
        lua::Stack::push(L, light.irradianceCoefficients[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "irradianceCoefficients");
    set(L, "specularImageSize", light.specularImageSize);
    lua_createtable(L, static_cast<int>(light.specularImages.size()), 0);
    for (std::size_t level = 0; level < light.specularImages.size(); ++level) {
        pushIndices(L, graph, "images", light.specularImages[level]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(level + 1));
    }

    lua_setfield(L, -2, "specularImages");
}

void GltfBinding::fillImage(lua_State* L, int graph, const haylen::gltf::Image& image) {
    set(L, "storage", image.storage);
    setReference(L, graph, "bufferView", "bufferViews", image.bufferView);
    if (!image.uri.empty()) {
        set(L, "uri", image.uri);
        set(L, "path", image.path);
    }

    if (!image.mimeType.empty()) {
        set(L, "mimeType", image.mimeType);
    }
}

void GltfBinding::fillLightProfile(lua_State* L, int graph, const haylen::gltf::LightProfile& profile) {
    set(L, "storage", profile.storage);
    setReference(L, graph, "bufferView", "bufferViews", profile.bufferView);
    if (!profile.uri.empty()) {
        set(L, "uri", profile.uri);
        set(L, "path", profile.path);
    }
}

void GltfBinding::fillAudioClip(lua_State* L, int graph, const haylen::gltf::AudioClip& clip) {
    set(L, "storage", clip.storage);
    setReference(L, graph, "bufferView", "bufferViews", clip.bufferView);
    if (!clip.uri.empty()) {
        set(L, "uri", clip.uri);
        set(L, "path", clip.path);
    }

    if (!clip.mimeType.empty()) {
        set(L, "mimeType", clip.mimeType);
    }
}

void GltfBinding::fillAudioSource(lua_State* L, int graph, const haylen::gltf::AudioSource& source) {
    setReference(L, graph, "clip", "audioClips", source.clip);
    set(L, "gain", source.gain);
    set(L, "loop", source.loop);
    set(L, "autoPlay", source.autoPlay);
    set(L, "state", source.getState());
    set(L, "loopStart", source.playback.loopStart);
    set(L, "loopEnd", source.playback.loopEnd);
    set(L, "offset", source.playback.offset);
    set(L, "when", source.playback.when);
    set(L, "duration", source.playback.duration);
    set(L, "playbackRate", source.playback.playbackRate);
    set(L, "priority", source.playback.priority);
    set(L, "channelInterpretation", source.playback.channelInterpretation);
}

// The longest distance of an emitter whose file gives none stays out of its table.
void GltfBinding::fillAudioEmitter(lua_State* L, int graph, const haylen::gltf::AudioEmitter& emitter) {
    set(L, "gain", emitter.gain);
    setIndices(L, graph, "sources", "audioSources", emitter.sources);
    if (!emitter.positional) {
        return;
    }

    const haylen::audio::Emitter::Cone& cone = emitter.positional->cone;
    const haylen::audio::Emitter::Falloff& falloff = emitter.positional->falloff;
    lua_createtable(L, 0, 7);
    set(L, "coneInnerAngle", cone.innerAngle);
    set(L, "coneOuterAngle", cone.outerAngle);
    set(L, "coneOuterGain", cone.outerGain);
    set(L, "distanceModel", falloff.model);
    set(L, "refDistance", falloff.minDistance);
    set(L, "rolloffFactor", falloff.rolloff);
    if (std::isfinite(falloff.maxDistance)) {
        set(L, "maxDistance", falloff.maxDistance);
    }

    lua_setfield(L, -2, "positional");
}

void GltfBinding::fillAudioGraph(lua_State* L, int graph, const haylen::gltf::AudioGraph& audio) {
    const haylen::audio::SoundGraph& sounds = audio.graph;
    if (!audio.problem.empty()) {
        set(L, "problem", audio.problem);
    }

    lua_createtable(L, static_cast<int>(sounds.nodes.size()), 0);
    const int nodes = lua_gettop(L);
    for (std::size_t index = 0; index < sounds.nodes.size(); ++index) {
        pushAudioNode(L, index, sounds.nodes[index]);
        lua_rawseti(L, nodes, static_cast<lua_Integer>(index + 1));
    }

    lua_createtable(L, static_cast<int>(sounds.connections.size()), 0);
    for (std::size_t index = 0; index < sounds.connections.size(); ++index) {
        const haylen::audio::SoundGraph::Connection& connection = sounds.connections[index];
        lua_createtable(L, 0, 4);
        setAudioNode(L, nodes, "from", connection.from.node);
        set(L, "output", connection.from.index);
        setAudioNode(L, nodes, "to", connection.to.node);
        set(L, "input", connection.to.index);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, nodes - 1, "connections");
    lua_createtable(L, static_cast<int>(sounds.inputs.size()), 0);
    for (std::size_t index = 0; index < sounds.inputs.size(); ++index) {
        const haylen::audio::SoundGraph::Input& input = sounds.inputs[index];
        lua_createtable(L, 0, 3);
        setReference(L, graph, "source", "audioSources", input.source);
        setAudioNode(L, nodes, "to", input.to.node);
        set(L, "input", input.to.index);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, nodes - 1, "inputs");
    lua_createtable(L, static_cast<int>(sounds.outputs.size()), 0);
    for (std::size_t index = 0; index < sounds.outputs.size(); ++index) {
        const haylen::audio::SoundGraph::Output& output = sounds.outputs[index];
        lua_createtable(L, 0, 3);
        setAudioNode(L, nodes, "from", output.from.node);
        set(L, "output", output.from.index);
        setReference(L, graph, "emitter", "audioEmitters", output.emitter);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, nodes - 1, "outputs");
    lua_setfield(L, nodes - 1, "nodes");
}

void GltfBinding::setAudioNode(lua_State* L, int nodes, const char* key, std::size_t node) {
    lua_rawgeti(L, nodes, static_cast<lua_Integer>(node + 1));
    lua_setfield(L, -2, key);
}

void GltfBinding::pushAudioNode(lua_State* L, std::size_t index, const haylen::audio::SoundGraph::Node& node) {
    using Kind = haylen::audio::SoundGraph::Kind;
    lua_createtable(L, 0, 8);
    set(L, "index", index);
    set(L, "kind", node.kind);
    set(L, "bypass", node.bypass);
    if (!node.label.empty()) {
        set(L, "label", node.label);
    }

    switch (node.kind) {
    case Kind::Oscillator:
        set(L, "waveform", node.waveform);
        set(L, "frequency", node.frequency);
        set(L, "detune", node.detune);
        set(L, "pulseWidth", node.pulseWidth);
        return;
    case Kind::Gain:
        set(L, "gain", node.gain);
        set(L, "interpolation", node.interpolation);
        set(L, "duration", node.duration);
        return;
    case Kind::Delay:
        set(L, "delayTime", node.delayTime);
        set(L, "maxDelayTime", node.maxDelayTime);
        return;
    case Kind::Waveshaper:
        set(L, "amount", node.amount);
        set(L, "oversample", node.oversample);
        if (!node.curve.empty()) {
            set(L, "curve", node.curve);
        }

        return;
    case Kind::LowShelf:
    case Kind::HighShelf:
    case Kind::Peak:
        set(L, "frequency", node.frequency);
        set(L, "qualityFactor", node.qualityFactor);
        set(L, "gain", node.gain);
        return;
    case Kind::Lowpass:
    case Kind::Highpass:
    case Kind::Bandpass:
    case Kind::Notch:
    case Kind::Allpass:
        set(L, "frequency", node.frequency);
        set(L, "qualityFactor", node.qualityFactor);
        return;
    case Kind::ChannelMixer:
        set(L, "outputChannels", node.outputChannels);
        set(L, "channelInterpretation", node.channelInterpretation);
        return;
    case Kind::ChannelSplitter:
    case Kind::ChannelMerger:
        set(L, "channelInterpretation", node.channelInterpretation);
        return;
    case Kind::AudioMixer:
        return;
    }
}

void GltfBinding::fillVideo(lua_State* L, int graph, const haylen::gltf::Video& video) {
    set(L, "storage", video.storage);
    setReference(L, graph, "bufferView", "bufferViews", video.bufferView);
    if (!video.uri.empty()) {
        set(L, "uri", video.uri);
        set(L, "path", video.path);
    }

    if (!video.mimeType.empty()) {
        set(L, "mimeType", video.mimeType);
    }
}

void GltfBinding::fillMaterial(lua_State* L, int graph, const haylen::gltf::Material& material) {
    set(L, "baseColorFactor", material.baseColorFactor);
    setTextureInfo(L, graph, "baseColorTexture", material.baseColorTexture);
    set(L, "metallicFactor", material.metallicFactor);
    set(L, "roughnessFactor", material.roughnessFactor);
    setTextureInfo(L, graph, "metallicRoughnessTexture", material.metallicRoughnessTexture);
    setTextureInfo(L, graph, "normalTexture", material.normalTexture);
    set(L, "normalScale", material.normalScale);
    setTextureInfo(L, graph, "occlusionTexture", material.occlusionTexture);
    set(L, "occlusionStrength", material.occlusionStrength);
    setTextureInfo(L, graph, "emissiveTexture", material.emissiveTexture);
    set(L, "emissiveFactor", material.emissiveFactor);
    set(L, "alphaMode", material.alphaMode);
    set(L, "alphaCutoff", material.alphaCutoff);
    set(L, "doubleSided", material.doubleSided);
    setIndices(L, graph, "lods", "materials", material.lods);
    setJson(L, "pbrExtras", material.pbrExtras);
    setJson(L, "pbrExtensions", material.pbrExtensions);
    fillMaterialLayers(L, graph, material);
}

// Each layer is a table of the values and textures of its extension, set only for a material that has the extension.
void GltfBinding::fillMaterialLayers(lua_State* L, int graph, const haylen::gltf::Material& material) {
    if (material.clearcoat) {
        lua_createtable(L, 0, 6);
        set(L, "factor", material.clearcoat->factor);
        setTextureInfo(L, graph, "texture", material.clearcoat->texture);
        set(L, "roughnessFactor", material.clearcoat->roughnessFactor);
        setTextureInfo(L, graph, "roughnessTexture", material.clearcoat->roughnessTexture);
        setTextureInfo(L, graph, "normalTexture", material.clearcoat->normalTexture);
        set(L, "normalScale", material.clearcoat->normalScale);
        lua_setfield(L, -2, "clearcoat");
    }

    if (material.specular) {
        lua_createtable(L, 0, 4);
        set(L, "factor", material.specular->factor);
        setTextureInfo(L, graph, "texture", material.specular->texture);
        set(L, "colorFactor", material.specular->colorFactor);
        setTextureInfo(L, graph, "colorTexture", material.specular->colorTexture);
        lua_setfield(L, -2, "specular");
    }

    if (material.sheen) {
        lua_createtable(L, 0, 4);
        set(L, "colorFactor", material.sheen->colorFactor);
        setTextureInfo(L, graph, "colorTexture", material.sheen->colorTexture);
        set(L, "roughnessFactor", material.sheen->roughnessFactor);
        setTextureInfo(L, graph, "roughnessTexture", material.sheen->roughnessTexture);
        lua_setfield(L, -2, "sheen");
    }

    if (material.iridescence) {
        lua_createtable(L, 0, 6);
        set(L, "factor", material.iridescence->factor);
        setTextureInfo(L, graph, "texture", material.iridescence->texture);
        set(L, "ior", material.iridescence->ior);
        set(L, "thicknessMinimum", material.iridescence->thicknessMinimum);
        set(L, "thicknessMaximum", material.iridescence->thicknessMaximum);
        setTextureInfo(L, graph, "thicknessTexture", material.iridescence->thicknessTexture);
        lua_setfield(L, -2, "iridescence");
    }

    if (material.anisotropy) {
        lua_createtable(L, 0, 3);
        set(L, "strength", material.anisotropy->strength);
        set(L, "rotation", material.anisotropy->rotation);
        setTextureInfo(L, graph, "texture", material.anisotropy->texture);
        lua_setfield(L, -2, "anisotropy");
    }

    if (material.diffuseTransmission) {
        lua_createtable(L, 0, 4);
        set(L, "factor", material.diffuseTransmission->factor);
        setTextureInfo(L, graph, "texture", material.diffuseTransmission->texture);
        set(L, "colorFactor", material.diffuseTransmission->colorFactor);
        setTextureInfo(L, graph, "colorTexture", material.diffuseTransmission->colorTexture);
        lua_setfield(L, -2, "diffuseTransmission");
    }

    if (material.scatter) {
        lua_createtable(L, 0, 5);
        set(L, "strengthFactor", material.scatter->strengthFactor);
        setTextureInfo(L, graph, "strengthTexture", material.scatter->strengthTexture);
        set(L, "multiscatterColorFactor", material.scatter->multiscatterColorFactor);
        setTextureInfo(L, graph, "multiscatterColorTexture", material.scatter->multiscatterColorTexture);
        set(L, "anisotropy", material.scatter->anisotropy);
        lua_setfield(L, -2, "scatter");
    }

    if (material.retroreflection) {
        lua_createtable(L, 0, 2);
        set(L, "factor", material.retroreflection->factor);
        setTextureInfo(L, graph, "texture", material.retroreflection->texture);
        lua_setfield(L, -2, "retroreflection");
    }

    if (material.dispersion) {
        set(L, "dispersion", *material.dispersion);
    }

    if (material.emissiveStrength) {
        set(L, "emissiveStrength", *material.emissiveStrength);
    }

    if (material.ior) {
        set(L, "ior", *material.ior);
    }

    if (material.transmission) {
        lua_createtable(L, 0, 2);
        set(L, "factor", material.transmission->factor);
        setTextureInfo(L, graph, "texture", material.transmission->texture);
        lua_setfield(L, -2, "transmission");
    }

    if (material.volume) {
        lua_createtable(L, 0, 4);
        set(L, "thicknessFactor", material.volume->thicknessFactor);
        setTextureInfo(L, graph, "thicknessTexture", material.volume->thicknessTexture);
        set(L, "attenuationDistance", material.volume->attenuationDistance);
        set(L, "attenuationColor", material.volume->attenuationColor);
        lua_setfield(L, -2, "volume");
    }

    if (material.impostor) {
        lua_createtable(L, 0, 5);
        set(L, "views", material.impostor->views);
        set(L, "hemisphere", material.impostor->hemisphere);
        set(L, "center", material.impostor->center);
        set(L, "radius", material.impostor->radius);
        setTextureInfo(L, graph, "normalDepthTexture", material.impostor->normalDepthTexture);
        lua_setfield(L, -2, "impostor");
    }

    if (material.lightMap) {
        lua_createtable(L, 0, 5);
        setTextureInfo(L, graph, "texture", material.lightMap->texture);
        set(L, "range", material.lightMap->range);
        setTextureInfo(L, graph, "directionTexture", material.lightMap->directionTexture);
        setTextureInfo(L, graph, "shadowMaskTexture", material.lightMap->shadowMaskTexture);
        set(L, "bicubic", material.lightMap->bicubic);
        lua_setfield(L, -2, "lightMap");
    }

    if (material.shader) {
        const std::vector<haylen::gltf::Material::Shader::Texture>& textures = material.shader->textures;
        lua_createtable(L, 0, 3);
        set(L, "uri", material.shader->uri);
        set(L, "path", material.shader->path);
        lua_createtable(L, static_cast<int>(textures.size()), 0);
        for (std::size_t index = 0; index < textures.size(); ++index) {
            lua_createtable(L, 0, 3);
            set(L, "name", textures[index].name);
            set(L, "color", textures[index].isColor);
            setTextureInfo(L, graph, "texture", textures[index].info);
            lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
        }

        lua_setfield(L, -2, "textures");
        lua_setfield(L, -2, "shader");
    }

    set(L, "unlit", material.unlit);
}

void GltfBinding::fillMesh(lua_State* L, int graph, const Document& document, const haylen::gltf::Mesh& mesh) {
    lua_createtable(L, static_cast<int>(mesh.primitives.size()), 0);
    for (std::size_t index = 0; index < mesh.primitives.size(); ++index) {
        pushPrimitive(L, graph, document, mesh.primitives[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "primitives");
    set(L, "weights", mesh.weights);
    if (!mesh.manifold) {
        return;
    }

    lua_createtable(L, 0, 3);
    pushPrimitive(L, graph, document, mesh.manifold->primitive);
    lua_setfield(L, -2, "primitive");
    setReference(L, graph, "mergeIndices", "accessors", mesh.manifold->mergeIndices);
    setReference(L, graph, "mergeValues", "accessors", mesh.manifold->mergeValues);
    lua_setfield(L, -2, "manifold");
}

void GltfBinding::pushPrimitive(lua_State* L, int graph, const Document& document, const haylen::gltf::Mesh::Primitive& primitive) {
    lua_createtable(L, 0, 7);
    setAttributes(L, graph, "attributes", primitive.attributes);
    setReference(L, graph, "indices", "accessors", primitive.indices);
    setReference(L, graph, "material", "materials", primitive.material);
    set(L, "mode", primitive.mode);
    lua_createtable(L, static_cast<int>(primitive.targets.size()), 0);
    for (std::size_t target = 0; target < primitive.targets.size(); ++target) {
        lua_createtable(L, 0, 1);
        setAttributes(L, graph, "attributes", primitive.targets[target]);
        lua_getfield(L, -1, "attributes");
        lua_remove(L, -2);
        lua_rawseti(L, -2, static_cast<lua_Integer>(target + 1));
    }

    lua_setfield(L, -2, "targets");
    if (primitive.draco) {
        fillDraco(L, graph, *primitive.draco);
    }

    if (primitive.gaussianSplatting) {
        fillGaussianSplatting(L, graph, *primitive.gaussianSplatting);
    }

    if (primitive.octree) {
        fillPointOctree(L, graph, *primitive.octree);
    }

    if (!primitive.variantMaterials.empty()) {
        fillVariantMaterials(L, graph, document, primitive.variantMaterials);
    }

    setJson(L, "extras", primitive.extras);
    setJson(L, "extensions", primitive.extensions);
}

void GltfBinding::fillNode(lua_State* L, int graph, const haylen::gltf::Node& node) {
    setIndices(L, graph, "children", "nodes", node.children);
    setReference(L, graph, "parent", "nodes", node.parent);
    setReference(L, graph, "camera", "cameras", node.camera);
    setReference(L, graph, "light", "lights", node.light);
    if (node.profileLight) {
        lua_createtable(L, 0, 3);
        setReference(L, graph, "profile", "lightProfiles", node.profileLight->profile);
        set(L, "multiplier", node.profileLight->multiplier);
        set(L, "color", node.profileLight->color);
        lua_setfield(L, -2, "profileLight");
    }

    setReference(L, graph, "mesh", "meshes", node.mesh);
    setReference(L, graph, "skin", "skins", node.skin);
    setReference(L, graph, "audioEmitter", "audioEmitters", node.audioEmitter);
    set(L, "matrix", node.matrix);
    set(L, "translation", node.translation);
    set(L, "rotation", node.rotation);
    set(L, "scale", node.scale);
    set(L, "localMatrix", node.getLocalMatrix());
    set(L, "weights", node.weights);
    setAttributes(L, graph, "instanceAttributes", node.instanceAttributes);
    set(L, "lightMapPlace", node.lightMapPlace);
    set(L, "shadowMask", node.shadowMask);
    if (node.lightProbes) {
        lua_createtable(L, 0, 5);
        set(L, "size", node.lightProbes->size);
        set(L, "blendDistance", node.lightProbes->blendDistance);
        set(L, "counts", haylen::math::Vec3{static_cast<float>(node.lightProbes->counts[0]), static_cast<float>(node.lightProbes->counts[1]), static_cast<float>(node.lightProbes->counts[2])});
        setReference(L, graph, "harmonics", "accessors", node.lightProbes->harmonics);
        setReference(L, graph, "weights", "accessors", node.lightProbes->weights);
        lua_setfield(L, -2, "lightProbes");
    }

    if (node.reflectionProbe) {
        lua_createtable(L, 0, 6);
        set(L, "size", node.reflectionProbe->size);
        set(L, "blendDistance", node.reflectionProbe->blendDistance);
        set(L, "captureOffset", node.reflectionProbe->captureOffset);
        set(L, "resolution", node.reflectionProbe->resolution);
        setIndices(L, graph, "faces", "images", node.reflectionProbe->faces);
        set(L, "intensity", node.reflectionProbe->intensity);
        lua_setfield(L, -2, "reflectionProbe");
    }

    setIndices(L, graph, "lods", "nodes", node.lods);
    set(L, "lodCoverages", node.lodCoverages);
    set(L, "visible", node.visible);
    set(L, "selectable", node.selectable);
    set(L, "hoverable", node.hoverable);
}

void GltfBinding::fillSampler(lua_State* L, const haylen::gltf::Sampler& sampler) {
    set(L, "magFilter", sampler.magFilter);
    set(L, "minFilter", sampler.minFilter);
    set(L, "wrapS", sampler.wrapS);
    set(L, "wrapT", sampler.wrapT);
}

void GltfBinding::fillSkin(lua_State* L, int graph, const haylen::gltf::Skin& skin) {
    setReference(L, graph, "inverseBindMatrices", "accessors", skin.inverseBindMatrices);
    setReference(L, graph, "skeleton", "nodes", skin.skeleton);
    setIndices(L, graph, "joints", "nodes", skin.joints);
}

void GltfBinding::fillTexture(lua_State* L, int graph, const haylen::gltf::Texture& texture) {
    setReference(L, graph, "sampler", "samplers", texture.sampler);
    setReference(L, graph, "source", "images", texture.source);
    setReference(L, graph, "image", "images", texture.getImage());
    if (!texture.video) {
        return;
    }

    lua_createtable(L, 0, 4);
    setReference(L, graph, "source", "videos", texture.video->source);
    set(L, "playhead", texture.video->playhead);
    set(L, "autoplay", texture.video->autoplay);
    set(L, "loop", texture.video->loop);
    lua_setfield(L, -2, "video");
}

void GltfBinding::fillDocument(lua_State* L, int graph, const Document& document) {
    set(L, "file", document.file);
    lua_createtable(L, 0, 6);
    set(L, "version", document.asset.version);
    if (!document.asset.minVersion.empty()) {
        set(L, "minVersion", document.asset.minVersion);
    }

    if (!document.asset.generator.empty()) {
        set(L, "generator", document.asset.generator);
    }

    if (!document.asset.copyright.empty()) {
        set(L, "copyright", document.asset.copyright);
    }

    setJson(L, "extras", document.asset.extras);
    setJson(L, "extensions", document.asset.extensions);
    lua_setfield(L, -2, "asset");
    setReference(L, graph, "scene", "scenes", document.scene);
    set(L, "variants", document.variants);
    lua_createtable(L, static_cast<int>(document.xmpPackets.size()), 0);
    for (std::size_t index = 0; index < document.xmpPackets.size(); ++index) {
        lua::JsonConverter::push(L, document.xmpPackets[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "xmpPackets");
    set(L, "extensionsUsed", document.extensionsUsed);
    set(L, "extensionsRequired", document.extensionsRequired);
    setJson(L, "extras", document.extras);
    setJson(L, "extensions", document.extensions);
}

void GltfBinding::buildGraph(lua_State* L, const Document& document) {
    lua_createtable(L, 0, static_cast<int>(kLists.size() + kFields.size()));
    const int graph = lua_gettop(L);
    const std::array<std::size_t, kLists.size()> sizes{document.accessors.size(), document.animations.size(), document.audioClips.size(), document.audioEmitters.size(), document.audioGraphs.size(), document.audioSources.size(), document.buffers.size(), document.bufferViews.size(), document.cameras.size(), document.images.size(), document.imageLights.size(), document.lightProfiles.size(), document.lights.size(), document.materials.size(), document.meshes.size(), document.nodes.size(), document.samplers.size(), document.scenes.size(), document.skins.size(), document.textures.size(), document.videos.size()};

    // Every object gets its table first, so the objects can name each other in any order.
    for (std::size_t list = 0; list < kLists.size(); ++list) {
        lua_createtable(L, static_cast<int>(sizes[list]), 0);
        for (std::size_t index = 0; index < sizes[list]; ++index) {
            lua_createtable(L, 0, 8);
            set(L, "index", index);
            lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
        }

        lua_setfield(L, graph, kLists[list]);
    }

    for (std::size_t index = 0; index < document.accessors.size(); ++index) {
        const haylen::gltf::Accessor& accessor = document.accessors[index];
        beginObject(L, graph, "accessors", index, accessor.name);
        fillAccessor(L, graph, accessor);
        endObject(L, accessor.extras, accessor.extensions);
    }

    for (std::size_t index = 0; index < document.animations.size(); ++index) {
        const haylen::gltf::Animation& animation = document.animations[index];
        beginObject(L, graph, "animations", index, animation.name);
        fillAnimation(L, graph, document, index);
        endObject(L, animation.extras, animation.extensions);
    }

    for (std::size_t index = 0; index < document.audioClips.size(); ++index) {
        const haylen::gltf::AudioClip& clip = document.audioClips[index];
        beginObject(L, graph, "audioClips", index, clip.name);
        fillAudioClip(L, graph, clip);
        endObject(L, clip.extras, clip.extensions);
    }

    for (std::size_t index = 0; index < document.audioEmitters.size(); ++index) {
        const haylen::gltf::AudioEmitter& emitter = document.audioEmitters[index];
        beginObject(L, graph, "audioEmitters", index, emitter.name);
        fillAudioEmitter(L, graph, emitter);
        endObject(L, emitter.extras, emitter.extensions);
    }

    for (std::size_t index = 0; index < document.audioGraphs.size(); ++index) {
        const haylen::gltf::AudioGraph& audio = document.audioGraphs[index];
        beginObject(L, graph, "audioGraphs", index, audio.graph.name);
        fillAudioGraph(L, graph, audio);
        endObject(L, {}, {});
    }

    for (std::size_t index = 0; index < document.audioSources.size(); ++index) {
        const haylen::gltf::AudioSource& source = document.audioSources[index];
        beginObject(L, graph, "audioSources", index, source.name);
        fillAudioSource(L, graph, source);
        endObject(L, source.extras, source.extensions);
    }

    for (std::size_t index = 0; index < document.buffers.size(); ++index) {
        const haylen::gltf::Buffer& buffer = document.buffers[index];
        beginObject(L, graph, "buffers", index, buffer.name);
        fillBuffer(L, buffer);
        endObject(L, buffer.extras, buffer.extensions);
    }

    for (std::size_t index = 0; index < document.bufferViews.size(); ++index) {
        const haylen::gltf::BufferView& view = document.bufferViews[index];
        beginObject(L, graph, "bufferViews", index, view.name);
        fillBufferView(L, graph, view);
        endObject(L, view.extras, view.extensions);
    }

    for (std::size_t index = 0; index < document.cameras.size(); ++index) {
        const haylen::gltf::Camera& camera = document.cameras[index];
        beginObject(L, graph, "cameras", index, camera.name);
        fillCamera(L, camera);
        endObject(L, camera.extras, camera.extensions);
    }

    for (std::size_t index = 0; index < document.images.size(); ++index) {
        const haylen::gltf::Image& image = document.images[index];
        beginObject(L, graph, "images", index, image.name);
        fillImage(L, graph, image);
        endObject(L, image.extras, image.extensions);
    }

    for (std::size_t index = 0; index < document.imageLights.size(); ++index) {
        const haylen::gltf::ImageLight& light = document.imageLights[index];
        beginObject(L, graph, "imageLights", index, light.name);
        fillImageLight(L, graph, light);
        endObject(L, light.extras, light.extensions);
    }

    for (std::size_t index = 0; index < document.lightProfiles.size(); ++index) {
        const haylen::gltf::LightProfile& profile = document.lightProfiles[index];
        beginObject(L, graph, "lightProfiles", index, profile.name);
        fillLightProfile(L, graph, profile);
        endObject(L, profile.extras, profile.extensions);
    }

    for (std::size_t index = 0; index < document.lights.size(); ++index) {
        const haylen::gltf::Light& light = document.lights[index];
        beginObject(L, graph, "lights", index, light.name);
        fillLight(L, light);
        endObject(L, light.extras, light.extensions);
    }

    for (std::size_t index = 0; index < document.materials.size(); ++index) {
        const haylen::gltf::Material& material = document.materials[index];
        beginObject(L, graph, "materials", index, material.name);
        fillMaterial(L, graph, material);
        endObject(L, material.extras, material.extensions);
    }

    for (std::size_t index = 0; index < document.meshes.size(); ++index) {
        const haylen::gltf::Mesh& mesh = document.meshes[index];
        beginObject(L, graph, "meshes", index, mesh.name);
        fillMesh(L, graph, document, mesh);
        endObject(L, mesh.extras, mesh.extensions);
    }

    for (std::size_t index = 0; index < document.nodes.size(); ++index) {
        const haylen::gltf::Node& node = document.nodes[index];
        beginObject(L, graph, "nodes", index, node.name);
        fillNode(L, graph, node);
        endObject(L, node.extras, node.extensions);
    }

    for (std::size_t index = 0; index < document.samplers.size(); ++index) {
        const haylen::gltf::Sampler& sampler = document.samplers[index];
        beginObject(L, graph, "samplers", index, sampler.name);
        fillSampler(L, sampler);
        endObject(L, sampler.extras, sampler.extensions);
    }

    for (std::size_t index = 0; index < document.scenes.size(); ++index) {
        const haylen::gltf::Scene& scene = document.scenes[index];
        beginObject(L, graph, "scenes", index, scene.name);
        setIndices(L, graph, "nodes", "nodes", scene.nodes);
        setReference(L, graph, "imageLight", "imageLights", scene.imageLight);
        setIndices(L, graph, "audioEmitters", "audioEmitters", scene.audioEmitters);
        endObject(L, scene.extras, scene.extensions);
    }

    for (std::size_t index = 0; index < document.skins.size(); ++index) {
        const haylen::gltf::Skin& skin = document.skins[index];
        beginObject(L, graph, "skins", index, skin.name);
        fillSkin(L, graph, skin);
        endObject(L, skin.extras, skin.extensions);
    }

    for (std::size_t index = 0; index < document.textures.size(); ++index) {
        const haylen::gltf::Texture& texture = document.textures[index];
        beginObject(L, graph, "textures", index, texture.name);
        fillTexture(L, graph, texture);
        endObject(L, texture.extras, texture.extensions);
    }

    for (std::size_t index = 0; index < document.videos.size(); ++index) {
        const haylen::gltf::Video& video = document.videos[index];
        beginObject(L, graph, "videos", index, video.name);
        fillVideo(L, graph, video);
        endObject(L, video.extras, video.extensions);
    }

    fillDocument(L, graph, document);
}

void GltfBinding::install(lua_State* L) {
    lua::ClassBuilder<ExtensionReader>(L).install();
    lua::ClassBuilder<ExtensionReading>(L).install();
    lua::ClassBuilder<Document> builder(L);
    builder.function("readAccessor", &lua::Binding::native<&readAccessor>);
    builder.function("readDoubles", &lua::Binding::native<&readDoubles>);
    builder.function("readUnsigned", &lua::Binding::native<&readUnsigned>);
    builder.function("readBufferView", &lua::Binding::native<&readBufferView>);
    builder.function("addBufferView", &lua::Binding::native<&addBufferView>);
    builder.function("setAccessorView", &lua::Binding::native<&setAccessorView>);
    builder.function("decodeImage", &lua::Binding::native<&decodeImage>);
    builder.function("decodeImageAsync", &lua::Binding::native<&decodeImageAsync>);
    builder.function("readLightProfile", &lua::Binding::native<&readLightProfile>);
    builder.function("readAudioClip", &lua::Binding::native<&readAudioClip>);
    builder.function("readVideo", &lua::Binding::native<&readVideo>);
    for (const char* field : kFields) {
        builder.property(field, &lua::Binding::native<&graphField>);
    }

    for (const char* list : kLists) {
        builder.property(list, &lua::Binding::native<&graphField>);
    }

    builder.install();
    lua::Binding::preload(L, "haylen.gltf", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::gltf
