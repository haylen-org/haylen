#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/gltf/GltfExtensionReader3D.hpp"
#include "3d/gltf/GltfExtensionReading3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfLimits3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::core {
class Engine;
class Lifetime;
} // namespace haylen::core

namespace haylen::gltf {
class GltfExtensions3D;
class ExtensionSet3D;
} // namespace haylen::gltf

namespace haylen::lua {

template <> struct Type<haylen::gltf::GltfDocument3D> {
    static constexpr const char* kName = "haylen.GltfDocument3D";
    using Storage = std::shared_ptr<haylen::gltf::GltfDocument3D>;
};

template <> struct Type<lua::gltf::GltfExtensionReader3D> {
    static constexpr const char* kName = "haylen.GltfExtensionReader3D";
    using Storage = lua::gltf::GltfExtensionReader3D;
};

template <> struct Type<lua::gltf::GltfExtensionReading3D> {
    static constexpr const char* kName = "haylen.GltfExtensionReading3D";
    using Storage = lua::gltf::GltfExtensionReading3D;
};

} // namespace haylen::lua

namespace haylen::lua::gltf {

// Installs `haylen.gltf`, which reads glTF 2.0 files of the package into a read-only `Document` without making anything to draw, for tools and for apps that read what a model holds. The objects of a document cross into Lua as one graph of tables, whose references between objects are the tables themselves, such as `node.mesh.primitives[1].material`, and each table names its place in the file in `index`, counted from zero as the file and the messages count it.
class Gltf3DBinding final {
  public:
    static void install(lua_State* L);

    // Reads the index of the object of the document at index 1 that a table of its graph stands for, such as an accessor, and throws for any other value, which other modules that take objects of a document use too.
    [[nodiscard]] static std::size_t checkObject(lua_State* L, int index, const char* list, std::size_t count);

  private:
    // The lists of a document, in the order the graph builds them.
    static constexpr std::array<const char*, 21> kLists{"accessors", "animations", "audioClips", "audioEmitters", "audioGraphs", "audioSources", "buffers", "bufferViews", "cameras", "images", "imageLights", "lightProfiles", "lights", "materials", "meshes", "nodes", "samplers", "scenes", "skins", "textures", "videos"};
    static constexpr std::array<const char*, 9> kFields{"file", "asset", "scene", "variants", "xmpPackets", "extensionsUsed", "extensionsRequired", "extras", "extensions"};
    static constexpr std::array<std::string_view, 2> kExtensionFields{"owner", "read"};
    static constexpr std::array<std::string_view, 1> kBufferViewFields{"byteStride"};
    static constexpr std::array<std::string_view, 13> kLimitFields{"maxJsonBytes", "maxJsonDepth", "maxNodeDepth", "maxJointSets", "maxBufferBytes", "maxValueBytes", "maxDataUriBytes", "maxImageBytes", "maxAudioBytes", "maxLightProfileBytes", "maxShaderBytes", "maxFileBytes", "maxObjects"};

    // The readers of the extensions of the state by their names, and the fields of the graph that a reader visits: the tables of extensions of an object, the objects inside one, such as the texture of a material, and the lists of objects inside one, such as the primitives of a mesh.
    static constexpr const char* kReaders = "haylen.gltfExtensionReaders";
    static constexpr const char* kReading = "reading";
    static constexpr std::array<const char*, 3> kExtensionHolders{"extensions", "pbrExtensions", "targetExtensions"};
    static constexpr std::array<const char*, 6> kNestedObjects{"sparse", "baseColorTexture", "metallicRoughnessTexture", "normalTexture", "occlusionTexture", "emissiveTexture"};
    static constexpr std::array<const char*, 3> kNestedLists{"samplers", "channels", "primitives"};

    using SharedReader = std::shared_ptr<haylen::gltf::GltfReader3D>;

    static int open(lua_State* L);

    // Adds an extension that the code of the app reads itself with `gltf.addExtension(name[, {owner}])`, so a file that requires it reads, and returns its `Connection`.
    static int addExtension(lua_State* L);

    // Pushes the owner of the options at the index, or the default owner, and returns its index, or 0 when the extension belongs to none.
    static int pushOwner(lua_State* L, int index);
    [[nodiscard]] static bool hasReader(lua_State* L, int options);
    static void setReader(lua_State* L, const std::string& name, int options, int owner, const haylen::core::Connection& extension);

    // Runs the readers of the extensions that the document at the index uses and that are added, so each one replaces the data of its extension wherever an object of the document carries it.
    static void applyReaders(lua_State* L, int index, const haylen::gltf::ExtensionSet3D& extensions, const haylen::gltf::GltfLimits3D& limits);
    static void readObject(lua_State* L, int document, int object, int readers, int count);
    static void readHolders(lua_State* L, int document, int table, int object, int readers, int count);
    [[nodiscard]] static haylen::gltf::GltfExtensions3D& getExtensions(haylen::core::Engine& engine);

    // Reads a document with `gltf.read(path)`, which fails for a file that is not on the device yet, and with `gltf.readAsync(path[, {owner, cancel}])`, which brings the file and the files beside it onto the device first and reads on the I/O pool and the task pool.
    static int read(lua_State* L);
    static int readAsync(lua_State* L);

    // Reads a document from bytes that the app holds, a GLB file or a `.gltf` file whose resources are `data:` URIs, with `gltf.decode(name, bytes[, limits])`, and on the task pool with `gltf.decodeAsync(name, bytes[, {owner, cancel, limits}])`.
    static int decode(lua_State* L);
    static int decodeAsync(lua_State* L);

    // Returns the bytes of the GLB file of a document as a string with `gltf.encode(document)`, and as a promise of them from the task pool with `gltf.encodeAsync(document[, {owner, cancel}])`.
    static int encode(lua_State* L);
    static int encodeAsync(lua_State* L);

    // Writes the GLB file of a document into the user storage with `gltf.write(document, path)`, and with `gltf.writeAsync(document, path[, {owner, cancel}])`, which encodes it on the task pool and writes it on the I/O pool and resolves with `true`.
    static int write(lua_State* L);
    static int writeAsync(lua_State* L);

    // Tells the property that a JSON pointer of `KHR_animation_pointer` names with `gltf.parsePointer(pointer)`, as a table of its object, the index of the object, the property, the texture of a property of a texture and the audio graph of a node of one, or nil for a pointer that names no property the reader knows.
    static int parsePointer(lua_State* L);

    // Reads the limits of a read, `maxJsonBytes`, `maxJsonDepth`, `maxNodeDepth`, `maxJointSets`, `maxBufferBytes`, `maxValueBytes`, `maxDataUriBytes`, `maxImageBytes`, `maxAudioBytes`, `maxLightProfileBytes`, `maxShaderBytes`, `maxFileBytes` and `maxObjects`, from the options at the index, which may also hold the names of the extra list, such as the owner and the cancellation of a read in the background.
    [[nodiscard]] static haylen::gltf::GltfLimits3D readLimits(lua_State* L, int index, Table::FieldNames extra);

    // The steps of `readAsync` after the file and the files beside it were read on the I/O pool: checking the data on the task pool, and running the readers of the extensions on the frame thread.
    static void finishAsync(haylen::core::Engine& engine, lua_State* main, const lua::Promise& promise, const haylen::core::Lifetime& lifetime, const SharedReader& reader, const haylen::gltf::GltfLimits3D& limits);
    static void resolveDocument(haylen::core::Engine& engine, lua_State* main, const lua::Promise& promise, std::shared_ptr<haylen::gltf::GltfDocument3D> document, const haylen::gltf::GltfLimits3D& limits);

    // Returns the run of the readers over the document at index 1, which throws for a document that no reader reads now.
    [[nodiscard]] static GltfExtensionReading3D& checkReading(lua_State* L);

    // Returns the document at index 1 for the work of another thread, a copy of it while the readers of its extensions still add bytes to it.
    [[nodiscard]] static std::shared_ptr<const haylen::gltf::GltfDocument3D> shareDocument(lua_State* L);

    // The bytes of a buffer view in a data view of their own with `document:readBufferView(bufferView)`, and what only a reader of an extension calls: `document:addBufferView(bytes[, {byteStride}])` adds the bytes that it unpacked and `document:setAccessorView(accessor, bufferView[, byteOffset])` gives them to an accessor.
    static int readBufferView(lua_State* L);
    static int addBufferView(lua_State* L);
    static int setAccessorView(lua_State* L);

    static int graphField(lua_State* L);
    static int readAccessor(lua_State* L);
    static int readDoubles(lua_State* L);
    static int readUnsigned(lua_State* L);
    static int decodeImage(lua_State* L);
    static int readLightProfile(lua_State* L);
    static int readVideo(lua_State* L);
    static int readAudioClip(lua_State* L);
    static int decodeImageAsync(lua_State* L);

    static void push(lua_State* L, std::shared_ptr<haylen::gltf::GltfDocument3D> document);

    // Pushes the graph of tables of the document at the index, building it the first time and keeping it in the user value of the document.
    static void pushGraph(lua_State* L, int index);
    static void buildGraph(lua_State* L, const haylen::gltf::GltfDocument3D& document);

    // Pushes the table of an object of a list of the graph, its name and its index, or nil for no object.
    static void pushReference(lua_State* L, int graph, const char* list, std::optional<std::size_t> index);
    // Pushes the new table of an object that a reader added to a list of the graph.
    static void addObject(lua_State* L, int graph, const char* list, std::size_t index);
    static void setReference(lua_State* L, int graph, const char* key, const char* list, std::optional<std::size_t> index);
    static void pushIndices(lua_State* L, int graph, const char* list, std::span<const std::size_t> indices);
    static void setIndices(lua_State* L, int graph, const char* key, const char* list, std::span<const std::size_t> indices);
    static void setAttributes(lua_State* L, int graph, const char* key, const std::vector<haylen::gltf::GltfMesh3D::Attribute>& attributes);
    static void setTextureInfo(lua_State* L, int graph, const char* key, const std::optional<haylen::gltf::GltfMaterial3D::TextureInfo>& texture);
    static void setJson(lua_State* L, const char* key, const haylen::core::Json& value);

    // Sets a field of the table on top of the stack, which nothing sets for an empty optional.
    template <typename T> static void set(lua_State* L, const char* key, const T& value) {
        lua::Stack::push(L, value);
        lua_setfield(L, -2, key);
    }

    // Pushes the table of an object for its fields, with its name, and pops it with its extras and extensions.
    static void beginObject(lua_State* L, int graph, const char* list, std::size_t index, const std::string& name);
    static void endObject(lua_State* L, const haylen::core::Json& extras, const haylen::core::Json& extensions);

    static void fillAccessor(lua_State* L, int graph, const haylen::gltf::GltfAccessor3D& accessor);
    static void fillAnimation(lua_State* L, int graph, const haylen::gltf::GltfDocument3D& document, std::size_t index);
    static void fillBuffer(lua_State* L, const haylen::gltf::GltfBuffer3D& buffer);
    static void fillBufferView(lua_State* L, int graph, const haylen::gltf::GltfBufferView3D& view);
    static void fillCamera(lua_State* L, const haylen::gltf::GltfCamera3D& camera);
    static void fillLight(lua_State* L, const haylen::gltf::GltfLight3D& light);
    static void fillImageLight(lua_State* L, int graph, const haylen::gltf::GltfImageLight3D& light);
    static void fillImage(lua_State* L, int graph, const haylen::gltf::GltfImage3D& image);
    static void fillLightProfile(lua_State* L, int graph, const haylen::gltf::GltfLightProfile3D& profile);
    static void fillAudioClip(lua_State* L, int graph, const haylen::gltf::GltfAudioClip3D& clip);
    static void fillAudioSource(lua_State* L, int graph, const haylen::gltf::GltfAudioSource3D& source);
    static void fillAudioEmitter(lua_State* L, int graph, const haylen::gltf::GltfAudioEmitter3D& emitter);
    static void fillAudioGraph(lua_State* L, int graph, const haylen::gltf::GltfAudioGraph3D& audio);

    // Pushes a node of an audio graph with the parameters that its kind takes, under their names in the file.
    static void pushAudioNode(lua_State* L, std::size_t index, const haylen::audio::SoundGraph::Node& node);

    // Sets a field to the table of a node of an audio graph, whose nodes are the table at the index `nodes`.
    static void setAudioNode(lua_State* L, int nodes, const char* key, std::size_t node);
    static void fillVideo(lua_State* L, int graph, const haylen::gltf::GltfVideo3D& video);
    static void fillMaterial(lua_State* L, int graph, const haylen::gltf::GltfMaterial3D& material);
    static void fillMaterialLayers(lua_State* L, int graph, const haylen::gltf::GltfMaterial3D& material);
    static void fillMesh(lua_State* L, int graph, const haylen::gltf::GltfDocument3D& document, const haylen::gltf::GltfMesh3D& mesh);
    static void pushPrimitive(lua_State* L, int graph, const haylen::gltf::GltfDocument3D& document, const haylen::gltf::GltfMesh3D::Primitive& primitive);
    static void fillDraco(lua_State* L, int graph, const haylen::gltf::GltfMesh3D::Primitive::Draco& draco);
    static void fillGaussianSplatting(lua_State* L, int graph, const haylen::gltf::GltfMesh3D::Primitive::GaussianSplatting& splatting);
    static void fillPointOctree(lua_State* L, int graph, const haylen::gltf::GltfMesh3D::Primitive::PointOctree& octree);
    static void fillVariantMaterials(lua_State* L, int graph, const haylen::gltf::GltfDocument3D& document, const std::vector<haylen::gltf::GltfMesh3D::Primitive::VariantMaterial>& mappings);
    static void fillNode(lua_State* L, int graph, const haylen::gltf::GltfNode3D& node);
    static void fillSampler(lua_State* L, const haylen::gltf::GltfSampler3D& sampler);
    static void fillSkin(lua_State* L, int graph, const haylen::gltf::GltfSkin3D& skin);
    static void fillTexture(lua_State* L, int graph, const haylen::gltf::GltfTexture3D& texture);
    static void fillDocument(lua_State* L, int graph, const haylen::gltf::GltfDocument3D& document);
};

} // namespace haylen::lua::gltf
