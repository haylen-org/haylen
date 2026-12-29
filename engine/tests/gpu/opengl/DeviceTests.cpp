#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "gpu/MappedReadback.hpp"
#include "gpu/opengl/Context.hpp"
#include "gpu/opengl/Device.hpp"
#include "gpu/opengl/OpenGlTest.hpp"
#include "gpu/opengl/Staging.hpp"
#include "haylen/gpu/GlContext.hpp"
#include "support/AllocationTracker.hpp"
#include "support/ContractRule.hpp"

namespace haylen::gpu::opengl {

class OpenGlDeviceTest : public OpenGlTest {
  protected:
    // The readback of the pixels of four by four pixels of the framebuffer of the context, which reads them as the device reads a render target.
    [[nodiscard]] static MappedReadback readFramebuffer(const std::shared_ptr<Context>& opened) {
        constexpr int kSide = 4;
        constexpr std::size_t kRowBytes = 4 * kSide;
        Gl::Uint buffer = 0;
        opened->gl.genBuffers(1, &buffer);
        auto staging = std::make_unique<Staging>(opened, buffer, Staging::Description{.target = Gl::kPixelPackBuffer, .size = kRowBytes * kSide, .rowPitch = kRowBytes});
        opened->state.bindReadFramebuffer(0);
        opened->gl.readPixels(0, 0, kSide, kSide, Gl::kRgba, Gl::kUnsignedByte, nullptr);
        opened->state.bindBuffer(Gl::kPixelPackBuffer, 0);
        staging->fence(*opened);
        return {std::move(staging), MappedReadback::Pixels{.format = Device::PixelFormat::Rgba8, .layout = Device::ReadbackLayout::Rgba8, .width = kSide, .height = kSide}};
    }

    // A drawable of the context that writes into a log, which the drawables of a test share, when the device makes it current and swaps it.
    class RecordedDrawable final : public GlContext {
      public:
        RecordedDrawable(GlContext& drawable, std::string label, std::vector<std::string>& entries) : inner(drawable), name(std::move(label)), log(entries) {}

        void makeCurrent() override {
            inner.makeCurrent();
            log.push_back(name + " current");
        }

        void swapBuffers() override {
            inner.swapBuffers();
            log.push_back(name + " swap");
        }

        void setSwapInterval(int value) override {
            inner.setSwapInterval(value);
        }

        [[nodiscard]] void* getProcAddress(const char* symbol) override {
            return inner.getProcAddress(symbol);
        }

      private:
        GlContext& inner;
        std::string name;
        std::vector<std::string>& log;
    };

    // The context of the test with a record of the framebuffers that the device binds and of the viewports that it sets.
    class RecordedCalls final : public GlContext {
      public:
        explicit RecordedCalls(GlContext& drawable) : inner(drawable) {}

        void makeCurrent() override {
            inner.makeCurrent();
        }

        void swapBuffers() override {
            inner.swapBuffers();
        }

        void setSwapInterval(int value) override {
            inner.setSwapInterval(value);
        }

        [[nodiscard]] void* getProcAddress(const char* symbol) override {
            const std::string_view name(symbol);
            if (name == "glBindFramebuffer") {
                bindFramebuffer = reinterpret_cast<decltype(bindFramebuffer)>(inner.getProcAddress(symbol));
                return reinterpret_cast<void*>(&recordFramebuffer);
            }
            if (name == "glViewport") {
                viewport = reinterpret_cast<decltype(viewport)>(inner.getProcAddress(symbol));
                return reinterpret_cast<void*>(&recordViewport);
            }
            return inner.getProcAddress(symbol);
        }

        static inline std::vector<std::string> entries;

      private:
        static void recordFramebuffer(Gl::Enum target, Gl::Uint framebuffer) {
            entries.push_back("framebuffer " + std::to_string(framebuffer));
            bindFramebuffer(target, framebuffer);
        }

        static void recordViewport(Gl::Int x, Gl::Int y, Gl::Sizei width, Gl::Sizei height) {
            entries.push_back("viewport " + std::to_string(width) + "x" + std::to_string(height));
            viewport(x, y, width, height);
        }

        static inline void (*bindFramebuffer)(Gl::Enum, Gl::Uint) = nullptr;
        static inline void (*viewport)(Gl::Int, Gl::Int, Gl::Sizei, Gl::Sizei) = nullptr;
        GlContext& inner;
    };

    // The context of the test as a driver without clip control shows it, which finds no function of clip control.
    class ClipControlHidden final : public GlContext {
      public:
        explicit ClipControlHidden(GlContext& drawable) : inner(drawable) {}

        void makeCurrent() override {
            inner.makeCurrent();
        }

        void swapBuffers() override {
            inner.swapBuffers();
        }

        void setSwapInterval(int value) override {
            inner.setSwapInterval(value);
        }

        [[nodiscard]] void* getProcAddress(const char* symbol) override {
            return std::string_view(symbol).starts_with("glClipControl") ? nullptr : inner.getProcAddress(symbol);
        }

      private:
        GlContext& inner;
    };

    // The context of the test as a page sees it once the browser restored it after a loss, which keeps none of the objects made before the loss: it counts the losses that the test reports and the deletes that reach it.
    class RestoredContext final : public GlContext {
      public:
        explicit RestoredContext(GlContext& drawable) : inner(drawable) {
            deletes = 0;
        }

        void makeCurrent() override {
            inner.makeCurrent();
        }

        void swapBuffers() override {
            inner.swapBuffers();
        }

        void setSwapInterval(int value) override {
            inner.setSwapInterval(value);
        }

        [[nodiscard]] int getLossCount() const noexcept override {
            return losses;
        }

        [[nodiscard]] void* getProcAddress(const char* symbol) override {
            const std::string_view name(symbol);
            if (name == "glDeleteBuffers") {
                return hook<&Gl::deleteBuffers>(symbol);
            }
            if (name == "glDeleteTextures") {
                return hook<&Gl::deleteTextures>(symbol);
            }
            if (name == "glDeleteSamplers") {
                return hook<&Gl::deleteSamplers>(symbol);
            }
            if (name == "glDeleteRenderbuffers") {
                return hook<&Gl::deleteRenderbuffers>(symbol);
            }
            if (name == "glDeleteFramebuffers") {
                return hook<&Gl::deleteFramebuffers>(symbol);
            }
            if (name == "glDeleteShader") {
                return hook<&Gl::deleteShader>(symbol);
            }
            if (name == "glDeleteProgram") {
                return hook<&Gl::deleteProgram>(symbol);
            }
            if (name == "glDeleteVertexArrays") {
                return hook<&Gl::deleteVertexArrays>(symbol);
            }
            if (name == "glDeleteSync") {
                return hook<&Gl::deleteSync>(symbol);
            }
            if (name == "glDeleteQueries") {
                return hook<&Gl::deleteQueries>(symbol);
            }
            return inner.getProcAddress(symbol);
        }

        // Reports a loss and a restore of the context, from which on the test counts the deletes.
        void restore() noexcept {
            ++losses;
            deletes = 0;
        }

        [[nodiscard]] static int getDeletes() noexcept {
            return deletes;
        }

      private:
        template <auto Member, typename Function> struct Counted;

        template <auto Member, typename... Arguments> struct Counted<Member, void (*)(Arguments...)> {
            static inline void* original = nullptr;

            static void forward(Arguments... arguments) {
                ++deletes;
                const auto entry = reinterpret_cast<void (*)(Arguments...)>(original);
                entry(arguments...);
            }
        };

        template <auto Member> [[nodiscard]] void* hook(const char* symbol) {
            using Entry = Counted<Member, std::remove_reference_t<decltype(std::declval<Gl&>().*Member)>>;
            Entry::original = inner.getProcAddress(symbol);
            return reinterpret_cast<void*>(&Entry::forward);
        }

        static inline int deletes = 0;
        GlContext& inner;
        int losses = 0;
    };

    static constexpr Gl::Enum kResetNotificationStrategy = 0x8256;
    static constexpr Gl::Int kLoseContextOnReset = 0x8252;
    static constexpr Gl::Enum kTexture2D = 0x0DE1;

    // The results of a wait for a fence that signaled, and the longest that a test waits for the GPU to finish a copy, in nanoseconds, which a driver that compiles the shaders of its first copy into an empty cache stays far below.
    static constexpr Gl::Enum kAlreadySignaled = 0x911A;
    static constexpr Gl::Enum kConditionSatisfied = 0x911C;
    static constexpr Gl::Uint64 kCopyTimeout = 60'000'000'000;
    static constexpr Gl::Int kUnsignaled = 0x9118;

    // A driver that finishes a copy only once the CPU waits for the GPU, as a driver that compiles the shaders of its first copy into an empty cache finishes it later than any count of polls, so a test that only polls never sees the copy finish.
    static inline bool caughtUp = false;
    static inline Gl::Enum (*waitForSync)(Gl::Sync, Gl::Bitfield, Gl::Uint64) = nullptr;
    static inline void (*readSync)(Gl::Sync, Gl::Enum, Gl::Sizei, Gl::Sizei*, Gl::Int*) = nullptr;

    static Gl::Enum waitLate(Gl::Sync sync, Gl::Bitfield flags, Gl::Uint64 timeout) {
        const Gl::Enum result = waitForSync(sync, flags, timeout);
        caughtUp = caughtUp || result == kAlreadySignaled || result == kConditionSatisfied;
        return result;
    }

    static void readLate(Gl::Sync sync, Gl::Enum name, Gl::Sizei count, Gl::Sizei* length, Gl::Int* values) {
        readSync(sync, name, count, length, values);
        if (name == Gl::kSyncStatus && !caughtUp) {
            *values = kUnsignaled;
        }
    }

    static void finishCopiesLate(Gl& gl) {
        caughtUp = false;
        waitForSync = gl.clientWaitSync;
        readSync = gl.getSynciv;
        gl.clientWaitSync = &waitLate;
        gl.getSynciv = &readLate;
    }

    // A mapping of a buffer that the context refuses, as a context that runs out of memory does.
    static void* refuseMap(Gl::Enum, Gl::IntPtr, Gl::SizeiPtr, Gl::Bitfield) {
        return nullptr;
    }

    void SetUp() override {
        OpenGlTest::SetUp();

        if (IsSkipped()) {
            return;
        }

        device = Device::create(GetParam(), context->getSurface(), {.validation = true});
        const std::string header = GetParam() == Api::OpenGl ? "#version 430\n" : "#version 300 es\nprecision highp float;\n";
        vertex = header + "layout(std140) uniform shift { vec4 amount; };\nin vec2 position;\nin vec2 offset;\nvoid main() { gl_Position = vec4(position + offset + amount.xy, 0.0, 1.0); }\n";
        fragment = header + "uniform highp sampler2D picture;\nout vec4 color;\nvoid main() { color = texture(picture, vec2(0.5)); }\n";
    }

    void TearDown() override {
        device.reset();
        OpenGlTest::TearDown();
    }

    // The pixel of the first column of a row of a render target 16 pixels wide.
    static std::array<std::uint8_t, 4> getFirstPixel(const std::vector<std::uint8_t>& pixels, std::size_t row) {
        const std::size_t first = row * 16U * 4U;
        return {pixels[first], pixels[first + 1], pixels[first + 2], pixels[first + 3]};
    }

    // Draws one triangle that winds counter-clockwise over the whole viewport, with the back faces culled, into the top half of a render target, red where the fragment stage sees a front face and green where it sees a back one, and reads the render target back.
    std::vector<std::uint8_t> drawIntoTheTopHalf() {
        const std::string header = GetParam() == Api::OpenGl ? "#version 430\n" : "#version 300 es\nprecision highp float;\n";
        const std::string corner = header + "in vec2 position;\nvoid main() { gl_Position = vec4(position, 0.0, 1.0); }\n";
        const std::string red = header + "out vec4 color;\nvoid main() { color = gl_FrontFacing ? vec4(1.0, 0.0, 0.0, 1.0) : vec4(0.0, 1.0, 0.0, 1.0); }\n";
        const std::array<Device::Attribute, 1> attributes{{{.location = 0, .name = "position"}}};
        const Device::Program solid = device->makeProgram({.vertex = {.source = corner}, .fragment = {.source = red}, .attributes = attributes, .label = "solid"});
        const std::array<Device::VertexBufferLayout, 1> layouts{{{.stride = 8}}};
        const std::array<Device::VertexAttribute, 1> inputs{{{.location = 0, .buffer = 0, .format = Device::VertexFormat::Float2}}};
        const std::array<Device::ColorTarget, 1> colors{};
        const Device::Pipeline culled = device->makePipeline({.program = solid, .buffers = layouts, .attributes = inputs, .colors = colors, .cullMode = Device::CullMode::Back, .label = "solid"});
        const std::array<float, 6> corners{-1.0F, -1.0F, 3.0F, -1.0F, -1.0F, 3.0F};
        const Device::Buffer triangle = device->makeBuffer({.data = std::as_bytes(std::span(corners)), .usage = {.vertex = true}, .label = "triangle"});
        const Device::Image half = device->makeImage({.width = 16, .height = 16, .kind = Device::ImageKind::RenderTarget, .label = "half"});

        const std::array<Device::ColorAttachment, 1> attachments{{{.image = half}}};
        device->beginPass({.colors = attachments, .label = "half"});
        device->applyViewport({0.0F, 0.0F, 16.0F, 8.0F});
        device->applyPipeline(culled);
        Device::Bindings bindings;
        bindings.vertexBuffers[0] = triangle;
        device->applyBindings(bindings);
        device->draw(0, 3, 1);
        device->endPass();
        device->commit();

        const std::unique_ptr<Device::Readback> copy = device->readImage(half, 16, 16, Device::ReadbackLayout::Rgba8);
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::nanoseconds(kCopyTimeout);
        std::optional<std::vector<std::uint8_t>> pixels = copy->poll();
        while (!pixels && std::chrono::steady_clock::now() < deadline) {
            device->commit();
            pixels = copy->poll();
        }

        EXPECT_TRUE(pixels.has_value()) << "The GPU did not finish the copy of the render target within a minute.";
        device->destroy(half);
        device->destroy(triangle);
        device->destroy(culled);
        device->destroy(solid);
        return pixels.value_or(std::vector<std::uint8_t>{});
    }

    // Makes what a frame of sprites needs: a program with a block and a texture, a pipeline with an instanced buffer, a dynamic buffer and image, and a render target.
    void makeScene() {
        const std::array<Device::Attribute, 2> attributes{{{.location = 0, .name = "position"}, {.location = 1, .name = "offset"}}};
        const std::array<Device::BlockBinding, 1> blocks{{{.slot = 0, .stages = {.vertex = true}, .size = 16, .glslName = "shift"}}};
        const std::array<Device::TextureBinding, 1> textures{{{.slot = 0}}};
        const std::array<Device::SamplerBinding, 1> samplers{{{.slot = 0}}};
        const std::array<Device::TexturePair, 1> pairs{{{.texture = 0, .sampler = 0, .glslName = "picture"}}};
        program = device->makeProgram({.vertex = {.source = vertex}, .fragment = {.source = fragment}, .attributes = attributes, .blocks = blocks, .textures = textures, .samplers = samplers, .pairs = pairs, .label = "scene"});

        const std::array<Device::VertexBufferLayout, 2> layouts{{{.stride = 8}, {.stride = 8, .perInstance = true}}};
        const std::array<Device::VertexAttribute, 2> inputs{{{.location = 0, .buffer = 0, .format = Device::VertexFormat::Float2}, {.location = 1, .buffer = 1, .format = Device::VertexFormat::Float2}}};
        const std::array<Device::ColorTarget, 1> colors{};
        pipeline = device->makePipeline({.program = program, .buffers = layouts, .attributes = inputs, .colors = colors, .label = "scene"});

        const std::array<float, 6> corners{-1.0F, -1.0F, 1.0F, -1.0F, 0.0F, 1.0F};
        quad = device->makeBuffer({.data = std::as_bytes(std::span(corners)), .usage = {.vertex = true}, .label = "corners"});
        instances = device->makeBuffer({.size = 64, .usage = {.vertex = true}, .update = Device::BufferUpdate::Stream, .label = "instances"});
        image = device->makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::Dynamic, .label = "picture"});
        sampler = device->makeSampler({});
        target = device->makeImage({.width = 16, .height = 16, .kind = Device::ImageKind::RenderTarget, .label = "target"});
    }

    void drawFrame() {
        const std::array<float, 4> offsets{0.0F, 0.0F, 0.25F, 0.0F};
        const std::array<std::byte, 16> pixels{};
        const std::array<Device::ImageWrite, 1> writes{{{.image = image, .region = {0, 0, 2, 2}, .pixels = pixels}}};
        device->writeBuffer(instances, 0, std::as_bytes(std::span(offsets)));
        device->writeImages(writes);

        const std::array<Device::ColorAttachment, 1> attachments{{{.image = target}}};
        device->beginPass({.colors = attachments, .label = "scene"});
        device->applyPipeline(pipeline);
        Device::Bindings bindings;
        bindings.vertexBuffers[0] = quad;
        bindings.vertexBuffers[1] = instances;
        bindings.textures[0] = image;
        bindings.samplers[0] = sampler;
        for (int offset = 0; offset < 16; offset += 8) {
            bindings.vertexOffsets[1] = offset;
            device->applyBindings(bindings);
            device->applyUniforms(0, std::as_bytes(std::span(offsets)));
            device->draw(0, 3, 1);
        }

        device->endPass();
        device->beginPass({});
        device->endPass();
        device->commit();
    }

    std::unique_ptr<gpu::Device> device;
    std::string vertex;
    std::string fragment;
    Device::Program program;
    Device::Pipeline pipeline;
    Device::Buffer quad;
    Device::Buffer instances;
    Device::Image image;
    Device::Sampler sampler;
    Device::Image target;
};

TEST_P(OpenGlDeviceTest, StartsOnlyOnAnOpenGlSurface) {
    try {
        static_cast<void>(Device::create(GetParam(), std::nullopt, {}));
        FAIL() << "The device started without a context.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The OpenGL device draws through an OpenGL context, and the platform gave it no surface with one.");
    }
}

TEST_P(OpenGlDeviceTest, RefusesAContextOfTheOtherFlavour) {
    const Api other = GetParam() == Api::OpenGl ? Api::OpenGlEs : Api::OpenGl;
    EXPECT_THROW(static_cast<void>(Device::create(other, context->getSurface(), {})), std::runtime_error);
}

// An OpenGL context always reads storage buffers, and an OpenGL ES context runs the language of OpenGL ES 3.1 exactly when its stages read enough storage buffers, and that of OpenGL ES 3.0 with none otherwise.
TEST_P(OpenGlDeviceTest, ReportsItsFlavourAndItsLanguage) {
    const Device::Capabilities& capabilities = device->getCapabilities();
    EXPECT_EQ(device->getApi(), GetParam());
    if (GetParam() == Api::OpenGl) {
        EXPECT_EQ(device->getLanguage(), Language::Glsl430);
        EXPECT_TRUE(capabilities.hasStorageBuffers());
    } else {
        EXPECT_EQ(device->getLanguage(), capabilities.hasStorageBuffers() ? Language::Glsl310es : Language::Glsl300es);
    }

    EXPECT_EQ(Device::readsStorageBuffers(device->getLanguage()), capabilities.hasStorageBuffers());
    if (capabilities.hasStorageBuffers()) {
        EXPECT_GE(capabilities.maxVertexStorageBuffers, Device::kMinStorageBuffers);
        EXPECT_GE(capabilities.maxFragmentStorageBuffers, Device::kMinStorageBuffers);
        EXPECT_GT(capabilities.maxStorageBufferSize, 0U);
    }
}

// Render targets keep the top of clip space in their first rows, as the images that the device uploads do, through clip control or, on a context without it, through vertex stages that turn clip space upside down with the winding of the front faces. So a viewport at the top of a render target holds a triangle that winds counter-clockwise past the culling of back faces, whose fragments see a front face, and the rows of that viewport come back first.
TEST_P(OpenGlDeviceTest, DrawsTheTopOfClipSpaceIntoTheFirstRowsOfARenderTarget) {
    // The devices share the context of the test, so the device without clip control draws first, before the other one moves the origin of the context.
    ClipControlHidden hidden(*context);
    for (const bool clipControl : {false, true}) {
        Surface surface = context->getSurface();
        if (!clipControl) {
            surface.gl = &hidden;
        }

        device.reset();
        device = Device::create(GetParam(), surface, {.validation = true});
        const std::vector<std::uint8_t> pixels = drawIntoTheTopHalf();
        ASSERT_EQ(pixels.size(), 16U * 16U * 4U) << clipControl;

        const std::array<std::uint8_t, 4> red{255, 0, 0, 255};
        const std::array<std::uint8_t, 4> clear{};
        EXPECT_EQ(getFirstPixel(pixels, 0), red) << clipControl;
        EXPECT_EQ(getFirstPixel(pixels, 7), red) << clipControl;
        EXPECT_EQ(getFirstPixel(pixels, 8), clear) << clipControl;
        EXPECT_EQ(getFirstPixel(pixels, 15), clear) << clipControl;
    }
}

// The context of the tests and the benchmarks is lost when the GPU resets, as the contexts of apps are, so the device sees the reset instead of waiting for frames that the GPU never finishes.
TEST_P(OpenGlDeviceTest, DrawsThroughAContextThatIsLostWhenTheGpuResets) {
    Context opened;
    opened.gl.load(*context, GetParam());

    if (!opened.gl.getFeatures().robustness) {
        GTEST_SKIP() << "The context reports no reset of the GPU.";
    }

    Gl::Int strategy = 0;
    opened.gl.getIntegerv(kResetNotificationStrategy, &strategy);
    EXPECT_EQ(strategy, kLoseContextOnReset);
}

// A copy of a render target whose buffer the context cannot hand over fails with the reason, instead of handing over pixels that it never read. Fences signal in order, so once a fence that follows the copy signaled, the first poll finds the copy finished, however long the driver takes for its first copy, which the driver of the test stretches past any count of polls.
TEST_P(OpenGlDeviceTest, FailsAReadbackWhoseBufferTheContextCannotHandOver) {
    const auto opened = std::make_shared<Context>();
    opened->gl.load(*context, GetParam());
    MappedReadback readback = readFramebuffer(opened);
    opened->gl.getBufferSubData = nullptr;
    opened->gl.mapBufferRange = &refuseMap;
    finishCopiesLate(opened->gl);

    const Gl::Sync following = opened->gl.fenceSync(Gl::kSyncGpuCommandsComplete, 0);
    ASSERT_NE(following, nullptr);
    const Gl::Enum waited = opened->gl.clientWaitSync(following, Gl::kSyncFlushCommandsBit, kCopyTimeout);
    opened->gl.deleteSync(following);
    ASSERT_TRUE(waited == kAlreadySignaled || waited == kConditionSatisfied) << "The GPU did not finish the copy of the render target within a minute.";

    try {
        static_cast<void>(readback.poll());
        FAIL() << "The readback handed over pixels that the context never read.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The GPU could not hand over the pixels of a render target, as when its device is lost. Read again once the app has its new graphics device.");
    }
}

// A readback whose device found the context lost ends with the reason, since a lost context may never signal the fence of the copy.
TEST_P(OpenGlDeviceTest, EndsAReadbackOnceTheDeviceFindsTheContextLost) {
    const auto opened = std::make_shared<Context>();
    opened->gl.load(*context, GetParam());
    MappedReadback readback = readFramebuffer(opened);
    opened->lost = true;

    try {
        static_cast<void>(readback.poll());
        FAIL() << "The readback went on after the context was lost.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The GPU could not hand over the pixels of a render target, as when its device is lost. Read again once the app has its new graphics device.");
    }

    EXPECT_FALSE(readback.poll().has_value());
}

// The device reports the largest uniform block that the context reads, and refuses a program with a larger block, which the context would not link.
TEST_P(OpenGlDeviceTest, RefusesAUniformBlockLargerThanTheContextReads) {
    Context opened;
    opened.gl.load(*context, GetParam());
    Gl::Int largest = 0;
    opened.gl.getIntegerv(Gl::kMaxUniformBlockSize, &largest);
    EXPECT_EQ(device->getCapabilities().maxUniformBlockSize, static_cast<std::size_t>(largest));

    const std::array<Device::BlockBinding, 1> blocks{{{.slot = 0, .stages = {.vertex = true}, .size = static_cast<std::uint32_t>(largest) + 16, .glslName = "shift"}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device->makeProgram({.vertex = {.source = vertex}, .fragment = {.source = fragment}, .blocks = blocks, .label = "too-large"})); }), gpu::ContractError::Rule::Program);
}

// The context would refuse the storage of such an image with an error that only validation shows, and the image would read as empty.
TEST_P(OpenGlDeviceTest, RefusesImagesWhoseShapeTheContextCannotStore) {
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device->makeImage({.width = 16, .height = 16, .mipLevels = 6, .kind = Device::ImageKind::RenderTarget, .label = "too-many-levels"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device->makeImage({.width = 16, .height = 16, .layers = 2, .kind = Device::ImageKind::RenderTarget, .label = "flat-with-layers"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device->makeImage({.type = Device::TextureType::Volume, .width = 16, .height = 16, .layers = 1 << 20, .kind = Device::ImageKind::RenderTarget, .label = "deep-volume"})); }), gpu::ContractError::Rule::Image);
}

// A texture names its last level, so a driver that ignores the level count of immutable storage still samples a texture of one level as complete.
TEST_P(OpenGlDeviceTest, LimitsTheLevelsOfATextureToTheLevelsItHas) {
    const Device::Image oneLevel = device->makeImage({.width = 4, .height = 4, .kind = Device::ImageKind::Dynamic, .label = "level-count"});
    Context opened;
    opened.gl.load(*context, GetParam());
    Gl::Int lastLevel = -1;
    opened.gl.getTexParameteriv(kTexture2D, Gl::kTextureMaxLevel, &lastLevel);
    EXPECT_EQ(lastLevel, 0);
    device->destroy(oneLevel);
}

// The objects of the device live in its context, so a surface that brings another context cannot take the place of the one it lost.
TEST_P(OpenGlDeviceTest, TakesBackOnlyTheContextItWasMadeWith) {
    device->detachSurface();
    {
        test::OffscreenGlContext other(GetParam(), kSize, kSize);
        EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device->attachSurface(other.getSurface())); }), gpu::ContractError::Rule::Context);
    }
    device->attachSurface(context->getSurface());
}

// A context that its platform restored after a loss, such as the WebGL2 context of a page, keeps none of the objects of the device, so the device deletes none of them, since the names it holds may already belong to objects of the device that replaced it.
TEST_P(OpenGlDeviceTest, DeletesNothingOnceItsContextCountedALoss) {
    RestoredContext restored(*context);
    Surface surface = context->getSurface();
    surface.gl = &restored;
    device.reset();
    device = Device::create(GetParam(), surface, {.validation = true});
    makeScene();
    drawFrame();
    EXPECT_FALSE(device->isLost());

    restored.restore();
    EXPECT_TRUE(device->isLost());
    device->destroy(target);
    device->destroy(pipeline);
    device.reset();
    EXPECT_EQ(RestoredContext::getDeletes(), 0);
}

TEST_P(OpenGlDeviceTest, AllocatesNothingForAFrameThatRepeatsTheOneBeforeIt) {
    makeScene();

    for (std::size_t frame = 0; frame < Device::kFramesInFlight + 1; ++frame) {
        drawFrame();
    }

    const test::AllocationTracker tracker;
    drawFrame();
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A frame without a surface, such as an Android app in the background, draws its offscreen passes and records nothing into the swapchain.
TEST_P(OpenGlDeviceTest, DrawsOffscreenWhileTheSurfaceIsAway) {
    makeScene();
    device->detachSurface();
    drawFrame();
    device->attachSurface(context->getSurface());
    drawFrame();
}

// The default framebuffer of every drawable has the name 0, so a frame that starts on the framebuffer that the frame before it ended on may draw into another drawable.
TEST_P(OpenGlDeviceTest, BindsTheWindowAgainInEveryPassIntoIt) {
    device.reset();
    RecordedCalls recorded(*context);
    Surface surface = context->getSurface();
    surface.gl = &recorded;
    device = Device::create(GetParam(), surface, {.validation = true});

    for (int frame = 0; frame < 3; ++frame) {
        RecordedCalls::entries.clear();
        device->beginPass({.clear = math::Color::black(), .label = "haylen-test-window"});
        EXPECT_EQ(RecordedCalls::entries, (std::vector<std::string>{"framebuffer 0", "viewport 64x64"})) << "The frame " << frame << " starts without them.";
        device->endPass();
        device->commit();
    }

    device.reset();
}

// Some drivers, such as the software rasterizer of Mesa, keep the back buffer of a drawable only while it is current, so the device swaps the window before a pass into another drawable leaves it, and refuses a pass that comes back to a surface it presented.
TEST_P(OpenGlDeviceTest, PresentsADrawableBeforeAPassLeavesIt) {
    std::unique_ptr<GlContext> board;
    try {
        board = context->makeDrawable(16, 16);
    } catch (const std::runtime_error& error) {
        GTEST_SKIP() << error.what();
    }

    std::vector<std::string> log;
    RecordedDrawable window(*context, "window", log);
    RecordedDrawable side(*board, "board", log);
    Surface surface = context->getSurface();
    surface.gl = &window;
    device.reset();
    device = Device::create(GetParam(), surface, {.validation = true});
    Surface added = surface;
    added.gl = &side;
    added.size = {.width = 16, .height = 16, .windowWidth = 16, .windowHeight = 16};
    const int number = device->addSurface(added);

    log.clear();
    device->beginPass({});
    device->endPass();
    device->beginPass({.surface = number});
    device->endPass();
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device->beginPass({.load = Device::Load::Keep})); }), gpu::ContractError::Rule::Surface);
    device->commit();
    EXPECT_EQ(log, (std::vector<std::string>{"window swap", "board current", "board swap", "window current"}));
    device->removeSurface(number);
    device.reset();
}

INSTANTIATE_TEST_SUITE_P(Flavours, OpenGlDeviceTest, ::testing::Values(Api::OpenGl, Api::OpenGlEs), OpenGlTest::getFlavourName);

} // namespace haylen::gpu::opengl
