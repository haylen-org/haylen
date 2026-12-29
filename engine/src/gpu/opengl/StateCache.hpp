#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "gpu/opengl/Gl.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::gpu::opengl {

// The state of the OpenGL context as the device last set it, so a call that would set what the context already holds is never sent. Every call of the device that changes state goes through it.
class StateCache final {
  public:
    static constexpr std::size_t kMaxUnits = Device::kMaxTextures;
    static constexpr std::size_t kTargets = Device::kMaxColorTargets;
    static constexpr std::size_t kUniformPoints = Device::kMaxBlocks;
    static constexpr std::size_t kStoragePoints = Device::kMaxStorageBuffers;

    struct Blend {
        bool enabled = false;
        Gl::Enum sourceColor = Gl::kOne;
        Gl::Enum destinationColor = Gl::kZero;
        Gl::Enum colorOperation = Gl::kFunctionAdd;
        Gl::Enum sourceAlpha = Gl::kOne;
        Gl::Enum destinationAlpha = Gl::kZero;
        Gl::Enum alphaOperation = Gl::kFunctionAdd;

        friend bool operator==(const Blend&, const Blend&) = default;
    };

    struct StencilFace {
        Gl::Enum compare = Gl::kAlways;
        Gl::Enum fail = Gl::kKeep;
        Gl::Enum depthFail = Gl::kKeep;
        Gl::Enum pass = Gl::kKeep;

        friend bool operator==(const StencilFace&, const StencilFace&) = default;
    };

    // The fixed function state of a pipeline, which the device works out once when it makes the pipeline. The masks are bits of `Device::ColorMask`.
    struct Raster {
        std::array<Blend, kTargets> blends{};
        std::array<std::uint8_t, kTargets> masks{15, 15, 15, 15};
        bool independent = false;
        bool depthTest = false;
        Gl::Enum depthCompare = Gl::kAlways;
        bool depthWrite = false;
        bool stencilTest = false;
        StencilFace stencilFront;
        StencilFace stencilBack;
        Gl::Uint stencilReadMask = 0xFF;
        Gl::Uint stencilWriteMask = 0xFF;
        bool cull = false;
        Gl::Enum cullFace = Gl::kBack;
        Gl::Enum frontFace = Gl::kCounterClockwise;
        bool polygonOffset = false;
        Gl::Float polygonOffsetFactor = 0.0F;
        Gl::Float polygonOffsetUnits = 0.0F;
        bool alphaToCoverage = false;
    };

    struct Rectangle {
        Gl::Int x = 0;
        Gl::Int y = 0;
        Gl::Sizei width = 0;
        Gl::Sizei height = 0;

        friend bool operator==(const Rectangle&, const Rectangle&) = default;
    };

    // A range of a buffer at a binding point of uniform blocks, which the block bound to that point reads.
    struct UniformRange {
        Gl::Uint buffer = 0;
        Gl::IntPtr offset = 0;
        Gl::SizeiPtr size = 0;

        friend bool operator==(const UniformRange&, const UniformRange&) = default;
    };

    explicit StateCache(Gl& functions) noexcept : gl(functions) {}

    // Sends every state the cache tracks, so the context holds what the cache says whatever the platform left in it.
    void reset();

    void applyRaster(const Raster& raster);
    void applyStencilReference(std::uint8_t value);
    void applyBlendColor(const math::Color& value);

    // Opens every color channel and the depth and stencil writes and turns the scissor test off, since they limit what a clear touches. It also leaves no program bound, since some drivers check the program in use against the textures of its units at a clear, though no draw follows with them.
    void prepareClear();

    // Tells the driver that nothing reads the attachments of the draw framebuffer again. It leaves no program bound as `prepareClear` does, since the drivers that check the units of the program at a clear check them here too.
    void invalidate(std::span<const Gl::Enum> attachments);

    // Puts the top of clip space on the first rows of the framebuffer, as render targets keep their rows, or on its last rows, as the default framebuffer shows them. Clip control moves the origin on a context whose driver does it right, and elsewhere the vertex stages of the programs turn clip space upside down themselves, so the culled face and the stencil states of the two faces trade places, while the fragment stages read which face they draw through the sign of the turn.
    void setRowsFlipped(bool value);

    void setViewport(const Rectangle& value);
    void setScissor(const Rectangle& value);
    void setScissorTest(bool value);
    void setFramebufferSrgb(bool value);

    void useProgram(Gl::Uint program);
    void bindVertexArray(Gl::Uint array);
    void bindBuffer(Gl::Enum target, Gl::Uint buffer);

    // Binds the range to the binding point of uniform blocks, which binds its buffer to the target of uniform buffers too, as OpenGL does.
    void bindUniformRange(std::size_t point, const UniformRange& range);

    // Binds the whole buffer to the binding point of storage blocks, which binds it to the target of storage buffers too, as OpenGL does.
    void bindStorageBuffer(std::size_t point, Gl::Uint buffer);

    // Makes the cache track the binding points of storage blocks and the target of indirect dispatches, which only a context whose programs read storage buffers has, so `reset` clears them.
    void setStorageBuffers(bool value);

    // Makes every binding of the framebuffer to read reach the context, which the driver issues ask of a driver that loses that binding.
    void setReadFramebufferLost(bool value);
    // Binds the default framebuffer of the drawable that is current, to draw and to read, and lets the next viewport and scissor reach the context, all of them whatever the cache holds. That framebuffer belongs to the drawable, which the platform changes under the same name, so every pass into a window sends it.
    void bindWindowFramebuffer();
    // Deletes a framebuffer once the context leaves it for the default one, since OpenGL binds the default one in the place of a bound framebuffer that goes, and some drivers then draw nothing into the window.
    void deleteFramebuffer(Gl::Uint framebuffer) noexcept;
    void bindDrawFramebuffer(Gl::Uint framebuffer);
    void bindReadFramebuffer(Gl::Uint framebuffer);
    // Binds the texture that a draw reads through the unit, which may leave another unit active, so a call that changes a texture follows `editTexture` instead.
    void bindTexture(std::size_t unit, Gl::Enum target, Gl::Uint texture);
    // Binds a texture that the next calls make, fill or set up, which act on the active unit, whichever unit the last draw left active.
    void editTexture(Gl::Enum target, Gl::Uint texture);
    void bindSampler(std::size_t unit, Gl::Uint sampler);

    // Drops a deleted object from the bindings, since OpenGL may give its name to a new object.
    void forgetBuffer(Gl::Uint buffer) noexcept;
    // Lets the next binding of a uniform range of the buffer reach the context again.
    void forgetUniformRanges(Gl::Uint buffer) noexcept;
    void forgetTexture(Gl::Uint texture) noexcept;
    void forgetSampler(Gl::Uint sampler) noexcept;
    void forgetProgram(Gl::Uint program) noexcept;
    void forgetVertexArray(Gl::Uint array) noexcept;

    [[nodiscard]] Gl::Uint getProgram() const noexcept {
        return program;
    }

  private:
    struct Unit {
        Gl::Enum target = Gl::kTexture2d;
        Gl::Uint texture = 0;
        Gl::Uint sampler = 0;
    };

    struct BufferBindings {
        Gl::Uint array = 0;
        Gl::Uint copyRead = 0;
        Gl::Uint copyWrite = 0;
        Gl::Uint pixelPack = 0;
        Gl::Uint pixelUnpack = 0;
        Gl::Uint uniform = 0;
        Gl::Uint storage = 0;
        Gl::Uint dispatchIndirect = 0;
        Gl::Uint drawIndirect = 0;
        Gl::Uint parameter = 0;
    };

    void activateUnit(std::size_t unit);
    static void toggle(Gl& functions, Gl::Enum capability, bool value);
    [[nodiscard]] static bool hasSameOperations(const StencilFace& first, const StencilFace& second) noexcept;
    [[nodiscard]] Gl::Uint& getBufferBinding(Gl::Enum target) noexcept;
    void setCapability(bool& current, Gl::Enum capability, bool value);
    void applyBlends(const Raster& raster);
    void applyMasks(const Raster& raster);
    void applyDepth(const Raster& raster);
    void applyStencil(const Raster& raster);
    void applyFaces(const Raster& raster);
    void sendStencilFunctions();

    Gl& gl;
    std::array<Blend, kTargets> blends{};
    std::array<std::uint8_t, kTargets> masks{15, 15, 15, 15};
    bool depthTest = false;
    Gl::Enum depthCompare = Gl::kLess;
    bool depthWrite = true;
    bool stencilTest = false;
    StencilFace stencilFront;
    StencilFace stencilBack;
    Gl::Uint stencilReadMask = 0xFFFFFFFF;
    Gl::Uint stencilWriteMask = 0xFFFFFFFF;
    std::uint8_t stencilReference = 0;
    bool cull = false;
    Gl::Enum cullFace = Gl::kBack;
    Gl::Enum frontFace = Gl::kCounterClockwise;
    bool facesTurned = false;
    Gl::Enum clipOrigin = Gl::kLowerLeft;
    bool polygonOffset = false;
    Gl::Float polygonOffsetFactor = 0.0F;
    Gl::Float polygonOffsetUnits = 0.0F;
    bool alphaToCoverage = false;
    bool scissorTest = false;
    bool framebufferSrgb = false;
    math::Color blendColor = math::Color::transparent();
    std::optional<Rectangle> viewport;
    std::optional<Rectangle> scissor;
    Gl::Uint program = 0;
    Gl::Uint vertexArray = 0;
    BufferBindings buffers;
    std::array<UniformRange, kUniformPoints> uniformRanges{};
    std::array<Gl::Uint, kStoragePoints> storageBuffers{};
    bool storage = false;
    Gl::Uint drawFramebuffer = 0;
    Gl::Uint readFramebuffer = 0;
    bool readFramebufferLost = false;
    std::size_t activeUnit = 0;
    std::array<Unit, kMaxUnits> units{};
};

} // namespace haylen::gpu::opengl
