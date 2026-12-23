#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/PipelineKey.hpp"
#include "gpu/opengl/Context.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::opengl {

// An OpenGL program made from the GLSL of a shader package, of a vertex and a fragment stage or of one compute stage. Each uniform block of the package is a uniform block of GLSL in the layout std140, which reads the range of a buffer bound to the binding point of its slot, and each storage buffer is a storage block in the layout std430 at the binding point that its code names, which only a compute stage writes. Each storage image of a compute stage is an image of GLSL at the image unit that its code names, and each texture and sampler pair of the package is a sampler of GLSL that reads the texture unit of the index of the pair. A sampler of GLSL reads one kind of texture, so on a context with external textures a program with stream frames also makes the variants that read some of its frames from external textures, where the driver keeps the video of the buffers of Android.
class ShaderProgram final {
  public:
    // A uniform block of the program at its slot, with its size in bytes and, for the conversion block of a stream frame, the texture slot of the frame, whose image gives its bytes. A block that the linker removed reads nothing, so nothing is bound for it.
    struct Block {
        int slot = 0;
        std::uint32_t size = 0;
        bool active = false;
        std::optional<std::size_t> frame{};
    };

    // A texture unit of the program, with the slots of the bindings that fill it and the target its texture binds to. The unit of the chroma of a stream frame reads the image of the frame at its texture slot, whose one plane the OpenGL devices sample, since the driver converts the video of the frames that they import.
    struct Unit {
        std::size_t texture = 0;
        std::size_t sampler = 0;
        Gl::Enum target = Gl::kTexture2d;
    };

    // Takes the code that an earlier run of the app kept, or hands the stages to the driver, which compiles and links them while the frame goes on where it can, and `finish` takes the result. A program that `flipsRows` makes turns clip space upside down in its vertex stage while `setFlipped` says so, which a context without clip control draws render targets with, and its fragment stage sees the faces of the pipeline as they were before the turn.
    ShaderProgram(Context& owner, const Device::ProgramDesc& desc, bool flipsRows);
    ShaderProgram(const ShaderProgram&) = delete;
    ShaderProgram& operator=(const ShaderProgram&) = delete;
    ~ShaderProgram();

    // The texture slots of the stream frames of the program, in the order of the bits that `select` takes.
    [[nodiscard]] std::span<const std::size_t> getFrames() const noexcept {
        return frames;
    }

    // The program that reads the frames of the bits from external textures and the others from flat ones, which is this program for no bit.
    [[nodiscard]] ShaderProgram& select(std::uint32_t externalFrames) noexcept {
        return externalFrames == 0 ? *this : *externals[externalFrames - 1];
    }

    // Whether the driver ended the compilation, which asks without waiting on a context with `Gl::Features::completionStatus` alone.
    [[nodiscard]] bool isCompiled() const;

    // Waits for the driver and reads the blocks and the units of the program, once however many pipelines draw with it, outside a pass. Throws `std::runtime_error` with the log of the driver when a stage did not compile or the program did not link.
    void finish();

    // The block at the slot, or nothing when the program has no block there.
    [[nodiscard]] const Block* findBlock(int slot) const noexcept;

    [[nodiscard]] std::span<const Block> getBlocks() const noexcept {
        return blocks;
    }

    [[nodiscard]] std::span<const Device::StorageBinding> getStorageBuffers() const noexcept {
        return storageBuffers;
    }

    [[nodiscard]] std::span<const Device::StorageImageBinding> getStorageImages() const noexcept {
        return storageImages;
    }

    [[nodiscard]] Gl::Uint getName() const noexcept {
        return name;
    }

    [[nodiscard]] std::span<const Unit> getUnits() const noexcept {
        return units;
    }

    // Turns clip space of the vertex stage upside down, or back, on a program that flips rows while it is in use.
    void setFlipped(bool value);

  private:
    static constexpr std::string_view kFacing = "gl_FrontFacing";

    // The start of the function through which a stage reads a stream frame, which the shader compiler writes for each frame with the name of the frame after it.
    static constexpr std::string_view kFrameFunction = "vec4 haylen_frame_";

    // Makes the program whose frames of the bits read external textures, or the program of the package and its variants for no bit.
    ShaderProgram(Context& owner, const Device::ProgramDesc& desc, bool flips, std::uint32_t externalFrames);

    // The code of a stage whose frames of the bits read external textures.
    [[nodiscard]] static std::string makeExternalStage(const Device::ProgramDesc& desc, Device::Stage stage, std::uint32_t externalFrames);
    static void replaceFrame(std::string& text, std::string_view sampler, std::string_view label);

    [[nodiscard]] static std::string makeFlippingVertex(std::string_view source, std::string_view label, bool carriesFacing);
    [[nodiscard]] static std::string makeFacingFragment(std::string_view source, std::string_view label);
    [[nodiscard]] static bool readsFrontFacing(std::string_view source) noexcept;
    [[nodiscard]] static bool isIdentifierCharacter(std::string_view source, std::size_t index) noexcept;
    [[nodiscard]] static std::string_view getStageName(Gl::Enum stage) noexcept;
    // A stage that the driver compiles, which stays until the program finished so a failure reads its log.
    struct Stage {
        Gl::Uint shader = 0;
        Gl::Enum kind = Gl::kVertexShader;
    };

    // A block and a unit with their names in the code of the package, which the program looks up once it linked.
    struct NamedBlock {
        Block block{};
        std::string glslName;
    };
    struct NamedUnit {
        Unit unit{};
        std::string glslName;
    };

    // How far the program came: the driver compiles it, it draws, or it failed with the sentence that `failure` holds.
    enum class Progress : std::uint8_t {
        Compiling,
        Ready,
        Failed,
    };

    void describeBlocks(const Device::ProgramDesc& desc);
    void describeUnits(const Device::ProgramDesc& desc, std::uint32_t externalFrames);
    [[nodiscard]] static PipelineKey makeKey(const Device::ProgramDesc& desc, bool flipsRows, std::uint32_t externalFrames) noexcept;
    [[nodiscard]] bool restore();
    void keep();
    void compileStages(const Device::ProgramDesc& desc, std::uint32_t externalFrames);
    void compile(Gl::Enum kind, std::string_view source);
    void link(const Device::ProgramDesc& desc);
    void checkStages() const;
    void checkLink() const;
    void readBlocks();
    void readUnits();
    void readFlip();
    void releaseStages() noexcept;

    Context& context;
    Gl& gl;
    StateCache& state;
    Gl::Uint name = 0;
    std::string label;
    Progress progress = Progress::Compiling;
    // Whether the program came from the code of an earlier run, which the driver already took.
    bool restored = false;
    std::string failure;
    std::vector<Stage> stages;
    std::vector<NamedBlock> namedBlocks;
    std::vector<NamedUnit> namedUnits;
    std::vector<Block> blocks;
    std::vector<Device::StorageBinding> storageBuffers;
    std::vector<Device::StorageImageBinding> storageImages;
    std::vector<Unit> units;
    std::vector<std::size_t> frames;
    std::vector<std::unique_ptr<ShaderProgram>> externals;
    bool flipsRows = false;
    PipelineKey key{};
    bool flipped = false;
    Gl::Int flipLocation = -1;
};

} // namespace haylen::gpu::opengl
