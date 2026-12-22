#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/opengl/Context.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::opengl {

// A linked OpenGL program made from the GLSL of a shader package, of a vertex and a fragment stage or of one compute stage. Each uniform block of the package is a uniform block of GLSL in the layout std140, which reads the range of a buffer bound to the binding point of its slot, and each storage buffer is a storage block in the layout std430 at the binding point that its code names, which only a compute stage writes. Each storage image of a compute stage is an image of GLSL at the image unit that its code names, and each texture and sampler pair of the package is a sampler of GLSL that reads the texture unit of the index of the pair.
class ShaderProgram final {
  public:
    // A uniform block of the program at its slot, with its size in bytes and, for the conversion block of a stream frame, the texture slot of the frame, whose image gives its bytes. A block that the linker removed reads nothing, so nothing is bound for it.
    struct Block {
        int slot = 0;
        std::uint32_t size = 0;
        bool active = false;
        std::optional<std::size_t> frame{};
    };

    // A texture unit of the program, with the slots of the bindings that fill it and the target its texture binds to. The unit of the chroma of a stream frame reads the image of the frame at its texture slot, whose one plane the OpenGL devices sample, since they import no frame of video.
    struct Unit {
        std::size_t texture = 0;
        std::size_t sampler = 0;
        Gl::Enum target = Gl::kTexture2d;
    };

    // Compiles and links the program. A program that `flipsRows` makes turns clip space upside down in its vertex stage while `setFlipped` says so, which a context without clip control draws render targets with, and its fragment stage sees the faces of the pipeline as they were before the turn.
    ShaderProgram(Context& owner, const Device::ProgramDesc& desc, bool flipsRows);
    ShaderProgram(const ShaderProgram&) = delete;
    ShaderProgram& operator=(const ShaderProgram&) = delete;
    ~ShaderProgram();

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

    [[nodiscard]] static std::string makeFlippingVertex(std::string_view source, std::string_view label, bool carriesFacing);
    [[nodiscard]] static std::string makeFacingFragment(std::string_view source, std::string_view label);
    [[nodiscard]] static bool readsFrontFacing(std::string_view source) noexcept;
    [[nodiscard]] static bool isIdentifierCharacter(std::string_view source, std::size_t index) noexcept;
    [[nodiscard]] static std::string_view getStageName(Gl::Enum stage) noexcept;
    [[nodiscard]] Gl::Uint compile(Gl::Enum stage, std::string_view source, std::string_view label);
    void linkRender(const Device::ProgramDesc& desc);
    void linkCompute(const Device::ProgramDesc& desc);
    void link(const Device::ProgramDesc& desc, std::span<const Gl::Uint> stages);
    void readBlocks(const Device::ProgramDesc& desc);
    void readUnits(const Device::ProgramDesc& desc);
    void readFlip();

    const Context& context;
    Gl& gl;
    StateCache& state;
    Gl::Uint name = 0;
    std::vector<Block> blocks;
    std::vector<Device::StorageBinding> storageBuffers;
    std::vector<Device::StorageImageBinding> storageImages;
    std::vector<Unit> units;
    bool flipsRows = false;
    bool flipped = false;
    Gl::Int flipLocation = -1;
};

} // namespace haylen::gpu::opengl
