#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Language.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::graphics {

class Device;
struct ShaderResource;

// Shared handle to a custom shader: a `.shader` package that the Haylen shader compiler writes from a source in the Haylen shader language, with the code of every program for every shader language and the reflection of the uniforms and textures of its own. Reading a package reads its index alone, the code of a program decodes on the queue of preparations the first time it is asked for, the engine creates the GPU program for the language of the device the first time a draw needs it, and a reloaded file updates every handle.
class Shader final {
  public:
    enum class UniformType : std::uint8_t {
        Float,
        Vec2,
        Vec3,
        Vec4,
        Int,
        IVec2,
        IVec3,
        IVec4,
        Mat4,
    };

    // A member of a uniform block, with its byte offset inside the block and its number of elements.
    struct Uniform {
        std::string name;
        UniformType type = UniformType::Float;
        int count = 1;
        std::uint32_t offset = 0;
        std::size_t block = 0;
    };

    // A uniform block of the shader's own at its bind slot, of either stage, which materials fill.
    struct Block {
        std::string name;
        int slot = 0;
        std::uint32_t size = 0;
    };

    // A texture that the materials of the shader set by its name, of the type that its declaration in the shader gives it. A multisampled texture reads the samples of a multisampled image that a renderer binds, which no material does.
    struct TextureSlot {
        std::string name;
        int slot = 0;
        gpu::Device::TextureType type = gpu::Device::TextureType::Flat;
        gpu::Device::SampleType sampleType = gpu::Device::SampleType::Float;
        bool multisampled = false;
    };

    // What the source says about one of its uniforms or textures for the inspectors and editors of materials through its `@property` tag: whether a vector is a color, the smallest and largest value of its numbers, the names of the values of an integer, the unit of its numbers and the group it shows in, each empty where the tag leaves it out.
    struct Property {
        struct Range {
            float min = 0.0F;
            float max = 0.0F;
        };

        std::string name;
        bool color = false;
        std::optional<Range> range;
        std::vector<std::string> options;
        std::string unit;
        std::string group;
    };

    // The numbers that a uniform has in every material until the material sets it, as many as the whole uniform holds.
    struct Default {
        std::string_view name;
        std::span<const float> numbers;
    };

    // A program of the shader made on the GPU device, with the size of the uniform block at every bind slot, zero where it has none, and the bind slots it declares, which draws and dispatches fill and leave the others empty: its uniform blocks, its storage buffers, the storage images of a compute program, its textures, and every sampler it declares with the texture whose sampler it takes. A compute program runs in workgroups of the size of its code, and a render program draws in the passes of its views, two where its vertex stage requires `multiview` and one otherwise.
    struct Program {
        GpuObject<gpu::Device::Program> program;
        std::array<std::uint32_t, gpu::Device::kMaxBlocks> blockSizes{};
        std::vector<int> blocks;
        std::vector<int> storageBuffers;
        std::vector<int> storageImages;
        std::vector<int> textures;
        std::vector<std::pair<int, int>> samplers;
        bool compute = false;
        std::array<int, 3> workgroupSize{};
        int views = 1;
    };

    Shader() = default;
    explicit Shader(std::shared_ptr<ShaderResource> value) noexcept : resource(std::move(value)) {}

    // Reads the header and the index of a `.shader` package by range through the reader of its file and checks its programs against themselves and the binding limits of every GPU device, while the code of each program stays in the file until it is asked for, so a package of any size opens in the memory of its index. The values in `defaults` take the place of the zeros that a uniform has until a material sets it. Throws `ShaderPackageError` with the name of the file when it is not a valid shader package.
    [[nodiscard]] static Shader open(std::unique_ptr<io::PackageReader> reader, std::string_view file = {}, std::span<const Default> defaults = {});
    // Reads a package with the code of one shader language, or of every language with `None`, into memory and lets go of its file. It never reads the code of another language, which a device that runs one may lack, as the content of a protected release brings it. Throws what `open` throws, and `io::PackageReader::Waiting` while some of what it reads is still on its way, after it asked for all of it.
    [[nodiscard]] static Shader load(io::PackageReader& reader, std::string_view file, gpu::Language language);
    // Reads a package from bytes in memory, which the shader keeps, so a package that the caller read reaches it without a copy.
    [[nodiscard]] static Shader parse(std::vector<std::uint8_t> bytes, std::string_view file = {});
    // Reads a package whose bytes the caller keeps, such as a file that the engine embeds, from a copy of them.
    [[nodiscard]] static Shader parse(std::span<const std::uint8_t> bytes, std::string_view file = {});

    // Whether the code of the programs is still on its way, such as that of a package of the network whose index came first, and starts bringing it, while the uniforms, the textures and the programs of the shader already answer.
    [[nodiscard]] bool isWaiting() const;

    // The same of the code that the device runs alone, which is all that a device needs of a shader whose languages arrive apart.
    [[nodiscard]] bool isWaiting(Device& device) const;

    // Throws `std::runtime_error` with the reason when the code of the programs could not come.
    void checkCode() const;
    void checkCode(Device& device) const;

    // Returns how many numbers one element of the type holds, and the bytes from one element of an array of the type to the next, which the std140 layout rounds up to whole vectors of four numbers.
    [[nodiscard]] static int getComponentCount(UniformType type) noexcept;
    [[nodiscard]] static std::uint32_t getArrayStride(UniformType type) noexcept;

    [[nodiscard]] bool isValid() const noexcept {
        return resource != nullptr;
    }
    [[nodiscard]] const std::string& getName() const;
    [[nodiscard]] const std::vector<Block>& getBlocks() const;
    [[nodiscard]] const std::vector<Uniform>& getUniforms() const;
    [[nodiscard]] const std::vector<TextureSlot>& getTextures() const;

    // The storage buffers that the programs read besides those of the shader library, by their names, which the renderer that draws the shader binds and no material does.
    [[nodiscard]] const std::vector<std::string>& getStorageBuffers() const;
    [[nodiscard]] const Uniform* findUniform(std::string_view name) const;

    // The uniforms that a program of the shader reads, those of its own blocks and those of the shader library such as `haylen_view_time`, in the order of their names, which leave out every uniform whose value changes no output of a program once the compiler left out the code that does nothing, so a renderer knows which values a shader depends on.
    [[nodiscard]] const std::vector<std::string>& getReadUniforms() const;
    [[nodiscard]] bool readsUniform(std::string_view name) const;

    // The properties that the source describes its uniforms and textures with, in the order it gives them.
    [[nodiscard]] const std::vector<Property>& getProperties() const;
    [[nodiscard]] const Property* findProperty(std::string_view name) const;
    [[nodiscard]] const TextureSlot* findTexture(std::string_view name) const;
    [[nodiscard]] bool hasProgram(std::string_view name) const;

    // The programs of the source that the variants of the package compile, such as `ripple` for a material whose package holds `ripple` and `ripple_lit`, in the order of their names.
    [[nodiscard]] std::vector<std::string> getSourcePrograms() const;

    // The name of the variant of a program of the source that takes exactly the features in any order, such as `ripple_batch_lit` for `ripple` with `batch` and `lit` or with `lit` and `batch`, or nothing when the package holds no such variant.
    [[nodiscard]] std::optional<std::string> findVariant(std::string_view program, std::span<const std::string_view> features) const;

    // The number of a program of the package, by its own name or by the features of its variant as `findVariant` takes them, which no other program of the shader has until the shader takes new contents. The key of a pipeline takes it without an allocation. `getProgramNumber` throws `std::invalid_argument` for a program that the shader lacks, and `findVariantNumber` returns nothing for a variant that it lacks.
    [[nodiscard]] std::uint32_t getProgramNumber(std::string_view program) const;
    [[nodiscard]] std::optional<std::uint32_t> findVariantNumber(std::string_view program, std::span<const std::string_view> features) const;

    // The features that the variants of the package take, in the order the source declares them, as views that live as long as the contents of the shader, which `replace` changes.
    [[nodiscard]] std::vector<std::string_view> getFeatures() const;

    // The features that the variants of the source take by its own `@variants` lines, also those whose variants the build left out, with the attributes that the library marks with `@attributes` and that the code of the source reads while no variant takes them, as views that live as long as the contents of the shader.
    [[nodiscard]] std::vector<std::string_view> getTakenFeatures() const;

    // The features of 3D that the material graph of the package names in its `features`, or nothing for a graph without the list and for any other source, as views that live as long as the contents of the shader.
    [[nodiscard]] std::optional<std::vector<std::string_view>> getGraphFeatures() const;

    // The features of each variant of a program of the source, in the order the source declares them, as views that live as long as the contents of the shader.
    [[nodiscard]] std::vector<std::vector<std::string_view>> getVariants(std::string_view program) const;

    // The features of a program of the package, in the order the source declares them, as views that live as long as the contents of the shader.
    [[nodiscard]] std::vector<std::string_view> getProgramFeatures(std::string_view program) const;

    // Whether every binding of the shader library that the code of the program for the device declares, each uniform block, storage buffer, texture and sampler whose name the library owns, is one that a program of one of the other shaders declares with the same slot, size and type, so a renderer tells a program compiled with another version of the library from one compiled with the library of its own shaders. Only the code that the device runs counts, since the library declares other bindings for a device without storage buffers, and the shaders of the engine carry only the languages of the devices of their build. Throws `std::invalid_argument` when the shader has no such program or no code of it for the device.
    [[nodiscard]] bool sharesLibraryWith(Device& device, std::string_view program, std::span<const Shader> others) const;

    // Grows every time the shader takes new contents.
    [[nodiscard]] std::uint32_t getVersion() const;

    // Returns the program of the name made on the GPU device of the graphics device, making it the first time a draw needs it, after the decode of its code that `request` starts, which it waits for when it has not finished. Throws `std::invalid_argument` when the shader has no such program or no code of it for the language of the device, `ShaderPackageError` when its code does not decode, and `std::runtime_error` when the device rejects it or the program draws in passes of other views than the pass of the caller.
    [[nodiscard]] const Program& getProgram(Device& device, std::string_view program, int views = 1) const;

    // Whether `getProgram` makes the program without waiting for its code or for the stages that the device compiles ahead, both of which this starts when nothing did, so a renderer that can go on without the program asks for it in every frame until it is ready. Throws what `getProgram` throws for a program that the device never runs.
    [[nodiscard]] bool isProgramReady(Device& device, std::string_view program) const;

    // Returns the location of the vertex input of the name in the program as the device reads it, or nothing when the program reads no such input there. Throws `std::invalid_argument` when the shader has no such program or no code of it for the language of the device.
    [[nodiscard]] std::optional<int> findAttribute(Device& device, std::string_view program, std::string_view input) const;

    // Starts decoding the code of a program for the language of the device on its queue of preparations, once, and hands the program to the device to prepare once it decoded, where the device compiles stages when a program is made, so its first draw waits less. It runs on the frame thread, which owns the preparations of the device. Throws `std::invalid_argument` when the shader has no such program.
    void request(Device& device, std::string_view program) const;

    // Requests every program of the shader.
    void prepare(Device& device) const;

    // Requests every program of the shader besides the variants that take a feature, which a renderer leaves to the first draw that needs one.
    void prepareWithout(Device& device, std::string_view feature) const;

    // The pipelines that renderers made from the programs of the shader, by a key of their own, which go with the programs when the contents of the shader change. A key holds the program it was made from, so no two renderers share a key.
    [[nodiscard]] gpu::Device::Pipeline findPipeline(std::uint64_t key) const;
    gpu::Device::Pipeline keepPipeline(std::uint64_t key, GpuObject<gpu::Device::Pipeline> pipeline) const;

    // Takes the programs and reflection of another shader, as when its file changes, so every handle to this one draws with them.
    void replace(const Shader& fresh);

    [[nodiscard]] const std::shared_ptr<ShaderResource>& getResource() const noexcept {
        return resource;
    }
    [[nodiscard]] bool operator==(const Shader& other) const noexcept {
        return resource == other.resource;
    }

  private:
    [[nodiscard]] const ShaderResource& getChecked() const;
    [[nodiscard]] ShaderResource& getWritable() const;

    std::shared_ptr<ShaderResource> resource;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::Shader::UniformType> : EnumTable<haylen::graphics::Shader::UniformType> {
    static constexpr std::array<Entry, 9> kNames{{{"float", Value::Float}, {"vec2", Value::Vec2}, {"vec3", Value::Vec3}, {"vec4", Value::Vec4}, {"int", Value::Int}, {"iVec2", Value::IVec2}, {"iVec3", Value::IVec3}, {"iVec4", Value::IVec4}, {"mat4", Value::Mat4}}};
};

} // namespace haylen::core
