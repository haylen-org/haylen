#include <windows.h>

#include <dcomp.h>
#include <wrl/client.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#if defined(HAYLEN_GPU_DIRECT3D11)
#include "gpu/d3d11/Device.hpp"
#endif
#if defined(HAYLEN_GPU_DIRECT3D12)
#include "gpu/d3d12/Device.hpp"
#endif
#include "core/EmbeddedFiles.hpp"
#include "gpu/Desktop.hpp"
#include "gpu/DeviceRequestList.hpp"
#include "gpu/direct3d/Adapter.hpp"
#include "graphics/DeviceObjects.hpp"
#include "graphics/ResourceGraveyard.hpp"
#include "graphics/ShaderResource.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/gpu/ContractError.hpp"
#include "haylen/graphics/Shader.hpp"
#include "support/AllocationTracker.hpp"
#include "support/ContractRule.hpp"

namespace haylen::gpu::direct3d {

// Runs the devices of Direct3D 11 and 12 on WARP, which every Windows machine has and which draws the same pixels on every one, with validation on, into windows that never show. A device logs what its validation finds, and any error fails the test.
class Direct3DDeviceTest : public ::testing::TestWithParam<Api> {
  public:
    // The APIs of Direct3D that the build compiled.
    [[nodiscard]] static std::vector<Api> getCompiledApis() {
        std::vector<Api> apis;
#if defined(HAYLEN_GPU_DIRECT3D11)
        apis.push_back(Api::Direct3D11);
#endif
#if defined(HAYLEN_GPU_DIRECT3D12)
        apis.push_back(Api::Direct3D12);
#endif
        return apis;
    }

  protected:
    static constexpr int kSize = 8;

    void SetUp() override {
        // clang-format off
        listener = core::Log::addListener([this](core::Log::Level level, std::string_view line) {
            if (level == core::Log::Level::Error) {
                errors.emplace_back(line);
            } else if (level == core::Log::Level::Warning) {
                warnings.emplace_back(line);
            }
        });
        // clang-format on
        shaders = graphics::Shader::parse(core::EmbeddedFiles::getConformanceShader());
        shaders.getResource()->graveyard = graveyard;
    }

    void TearDown() override {
        for (const Pipeline pipeline : pipelines) {
            device->destroy(pipeline);
        }

        shaders = {};
        if (device != nullptr) {
            graphics::DeviceObjects objects(jobs);
            graveyard->collect(*device, objects);
        }

        for (const Program program : programs) {
            device->destroy(program);
        }

        for (const Buffer buffer : buffers) {
            device->destroy(buffer);
        }

        for (const Image image : images) {
            device->destroy(image);
        }

        device.reset();

        for (const HWND window : windows) {
            DestroyWindow(window);
        }

        core::Log::removeListener(listener);

        for (const std::string& error : errors) {
            ADD_FAILURE() << error;
        }
    }

    using Buffer = Device::Buffer;
    using Image = Device::Image;
    using Pipeline = Device::Pipeline;
    using Program = Device::Program;

    void start(const std::optional<Surface>& surface = std::nullopt, bool extendedRange = false) {
        const DeviceOptions options{.validation = true, .extendedRange = extendedRange};
        Microsoft::WRL::ComPtr<IDXGIFactory6> factory = Adapter::createFactory(true);
        Microsoft::WRL::ComPtr<IDXGIAdapter1> warp = Adapter::getSoftware(*factory.Get());
        DeviceRequestList requests;
#if defined(HAYLEN_GPU_DIRECT3D11)
        if (GetParam() == Api::Direct3D11) {
            device = std::make_unique<d3d11::Device>(factory, warp, surface, options, requests);
        }
#endif
#if defined(HAYLEN_GPU_DIRECT3D12)
        if (GetParam() == Api::Direct3D12) {
            device = std::make_unique<d3d12::Device>(factory, warp, surface, options, requests);
        }
#endif
    }

    // Starts the device on a window, or skips the test where Windows gives the process no desktop, as it does for a service.
    void startOnWindow(const Surface& surface, bool extendedRange = false) {
        try {
            start(surface, extendedRange);
        } catch (const std::runtime_error& error) {
            if (std::string(error.what()).find("no desktop") == std::string::npos) {
                throw;
            }

            GTEST_SKIP() << error.what();
        }
    }

    // A window that never shows, of the size, without a redirection bitmap when it is transparent, which the test closes once the device went.
    [[nodiscard]] Surface openWindow(int width, int height, bool transparent) {
        WNDCLASSW windowClass{};
        windowClass.lpfnWndProc = DefWindowProcW;
        windowClass.hInstance = GetModuleHandleW(nullptr);
        windowClass.lpszClassName = L"HaylenDirect3DTest";
        RegisterClassW(&windowClass);
        const DWORD style = transparent ? WS_POPUP : WS_OVERLAPPEDWINDOW;
        const HWND window = CreateWindowExW(transparent ? WS_EX_NOREDIRECTIONBITMAP : 0U, windowClass.lpszClassName, L"Haylen", style, 0, 0, width, height, nullptr, nullptr, windowClass.hInstance, nullptr);
        if (window == nullptr) {
            throw std::runtime_error("The test could not open a window.");
        }

        windows.push_back(window);
        return {.kind = SurfaceKind::Win32, .window = window, .display = windowClass.hInstance, .size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height}, .transparent = transparent};
    }

    [[nodiscard]] Pipeline makePipeline(bool swapchain) {
        const Program program = shaders.getResource()->getProgram(*device, preparations, "solid").program.get();
        const Device::VertexBufferLayout layout{.stride = 8};
        const Device::VertexAttribute vertexAttribute{.location = 0, .format = Device::VertexFormat::Float2};
        const Device::ColorTarget color;
        pipelines.push_back(device->makePipeline({.program = program, .buffers = std::span(&layout, 1), .attributes = std::span(&vertexAttribute, 1), .colors = std::span(&color, 1), .swapchain = swapchain, .label = "haylen-test-solid"}));
        return pipelines.back();
    }

    [[nodiscard]] Buffer makeTriangle(std::array<float, 6> corners) {
        buffers.push_back(device->makeBuffer({.data = std::as_bytes(std::span(corners)), .usage = {.vertex = true}, .label = "haylen-test-triangle"}));
        return buffers.back();
    }

    void drawTriangle(Pipeline pipeline, Buffer vertices, std::array<float, 4> color) {
        device->applyPipeline(pipeline);
        Device::Bindings bindings;
        bindings.vertexBuffers[0] = vertices;
        device->applyBindings(bindings);
        const std::array<float, 4> offset{};
        device->applyUniforms(0, std::as_bytes(std::span(offset)));
        device->applyUniforms(1, std::as_bytes(std::span(color)));
        device->draw(0, 3, 1);
    }

    [[nodiscard]] std::vector<std::uint8_t> read(Image image) {
        const std::unique_ptr<Device::Readback> readback = device->readImage(image, kSize, kSize, Device::ReadbackLayout::Rgba8);
        for (int frame = 0; frame < 600; ++frame) {
            if (std::optional<std::vector<std::uint8_t>> pixels = readback->poll()) {
                return *pixels;
            }

            device->commit();
            Sleep(1);
        }

        throw std::runtime_error("The copy of the render target never finished.");
    }

    // Draws into the swapchain of the surface a pass that clears it and a triangle.
    void drawPass(Pipeline pipeline, Buffer vertices, int surface) {
        device->beginPass({.load = Device::Load::Clear, .clear = math::Color::black(), .label = "haylen-test-swapchain", .surface = surface});
        drawTriangle(pipeline, vertices, {1.0F, 0.0F, 0.0F, 1.0F});
        device->endPass();
    }

    // Draws frames into the swapchain of the window.
    void drawFrames(Pipeline pipeline, Buffer vertices, int count) {
        for (int frame = 0; frame < count; ++frame) {
            drawPass(pipeline, vertices, 0);
            device->commit();
        }
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    core::SerialQueue preparations{jobs, core::JobSystem::Pool::Task};
    std::shared_ptr<graphics::ResourceGraveyard> graveyard = std::make_shared<graphics::ResourceGraveyard>();
    graphics::Shader shaders;
    std::unique_ptr<Device> device;
    std::vector<Pipeline> pipelines;
    std::vector<Program> programs;
    std::vector<Buffer> buffers;
    std::vector<Image> images;
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
    std::uint64_t listener = 0;
    std::vector<HWND> windows;
};

TEST_P(Direct3DDeviceTest, DrawsAndReadsBackOnWarp) {
    start();
    EXPECT_EQ(device->getApi(), GetParam());
    // Direct3D 12 runs DXIL on a driver of shader model 6.1, whose version of WARP depends on the Windows of the machine, and draws two views only with it, whose fragment stages read no face.
    const bool dxil = device->getLanguage() == Language::Dxil;
    EXPECT_TRUE(dxil ? GetParam() == Api::Direct3D12 : device->getLanguage() == Language::Hlsl5);
    EXPECT_TRUE(dxil || !device->getCapabilities().multiview);
    EXPECT_FALSE(device->getCapabilities().multiviewFaces);
    EXPECT_FALSE(device->getAdapterName().empty());
    images.push_back(device->makeImage({.width = kSize, .height = kSize, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-target"}));
    const Pipeline pipeline = makePipeline(false);
    const Buffer vertices = makeTriangle({-1.0F, -1.0F, -1.0F, 1.0F, 1.0F, -1.0F});

    const Device::ColorAttachment color{.image = images.back(), .clear = {0.0F, 0.0F, 1.0F, 1.0F}};
    device->beginPass({.colors = std::span(&color, 1)});
    drawTriangle(pipeline, vertices, {1.0F, 0.0F, 0.0F, 1.0F});
    device->endPass();
    device->commit();

    // The triangle covers the lower left half, and the readback starts with the top row.
    const std::vector<std::uint8_t> pixels = read(images.back());
    const std::size_t lowerLeft = (6 * kSize + 1) * 4;
    const std::size_t upperRight = (1 * kSize + 6) * 4;
    EXPECT_EQ((std::array{pixels[lowerLeft], pixels[lowerLeft + 1], pixels[lowerLeft + 2], pixels[lowerLeft + 3]}), (std::array<std::uint8_t, 4>{255, 0, 0, 255}));
    EXPECT_EQ((std::array{pixels[upperRight], pixels[upperRight + 1], pixels[upperRight + 2], pixels[upperRight + 3]}), (std::array<std::uint8_t, 4>{0, 0, 255, 255}));
}

TEST_P(Direct3DDeviceTest, PresentsThroughResizesMinimizingAndNewSurfaces) {
    Surface surface = openWindow(160, 90, false);
    surface.sampleCount = 4;
    startOnWindow(surface);

    if (IsSkipped()) {
        return;
    }

    const Pipeline pipeline = makePipeline(true);
    const Buffer vertices = makeTriangle({-0.5F, -0.5F, 0.0F, 0.5F, 0.5F, -0.5F});
    drawFrames(pipeline, vertices, 3);

    device->resizeSurface({.width = 200, .height = 120, .windowWidth = 200, .windowHeight = 120});
    drawFrames(pipeline, vertices, 3);
    device->resizeSurface({});
    drawFrames(pipeline, vertices, 3);
    device->resizeSurface({.width = 160, .height = 90, .windowWidth = 160, .windowHeight = 90});
    drawFrames(pipeline, vertices, 3);

    // A surface with another sample count makes the pipelines of the swapchain again.
    device->detachSurface();
    drawFrames(pipeline, vertices, 2);
    surface.sampleCount = 1;
    surface.vsync = false;
    device->attachSurface(surface);
    drawFrames(pipeline, vertices, 3);
    EXPECT_FALSE(device->isLost());
}

// The passes draw extended sRGB into an image of half floats, which the pass of extended range shows on the swapchain of linear light, with and without samples, in a transparent window and on a surface beyond the window, which the debug layer checks.
TEST_P(Direct3DDeviceTest, ShowsExtendedRangeThroughItsPassIntoSwapchainsOfLinearLight) {
    Surface surface = openWindow(160, 90, false);
    surface.sampleCount = 4;
    startOnWindow(surface, true);

    if (IsSkipped()) {
        return;
    }

    ASSERT_TRUE(device->getDynamicRange().extended);
    EXPECT_TRUE(device->getDynamicRange().missing.empty());

    const int output = device->addSurface(openWindow(64, 48, true));
    const Pipeline pipeline = makePipeline(true);
    const Buffer vertices = makeTriangle({-0.5F, -0.5F, 0.0F, 0.5F, 0.5F, -0.5F});
    for (const int samples : {4, 1}) {
        device->detachSurface();
        surface.sampleCount = samples;
        device->attachSurface(surface);

        for (int frame = 0; frame < 3; ++frame) {
            drawPass(pipeline, vertices, 0);
            drawPass(pipeline, vertices, output);
            device->commit();
        }
    }

    device->resizeSurface({.width = 200, .height = 120, .windowWidth = 200, .windowHeight = 120});
    drawFrames(pipeline, vertices, 3);
    device->removeSurface(output);
    device->commit();
    EXPECT_FALSE(device->isLost());
}

TEST_P(Direct3DDeviceTest, ComposesATransparentWindow) {
    startOnWindow(openWindow(160, 90, true));

    if (IsSkipped()) {
        return;
    }

    const Pipeline pipeline = makePipeline(true);
    const Buffer vertices = makeTriangle({-0.5F, -0.5F, 0.0F, 0.5F, 0.5F, -0.5F});
    drawFrames(pipeline, vertices, 3);
    device->resizeSurface({.width = 120, .height = 60, .windowWidth = 120, .windowHeight = 60});
    drawFrames(pipeline, vertices, 3);

    // A drawable of fewer pixels than its window, as when the app caps its pixel density, shows through a scaled visual.
    device->resizeSurface({.width = 60, .height = 30, .windowWidth = 120, .windowHeight = 60});
    drawFrames(pipeline, vertices, 3);
    EXPECT_FALSE(device->isLost());
}

// A platform that stacks the frames of the app with visuals of its own hands the device one of them, which the swapchain fills and scales to the window as the drawable resizes.
TEST_P(Direct3DDeviceTest, DrawsIntoAVisualThatThePlatformComposes) {
    if (Desktop::isMissing()) {
        GTEST_SKIP() << Desktop::kMissing;
    }

    Surface surface = openWindow(160, 90, true);
    Microsoft::WRL::ComPtr<IDCompositionDesktopDevice> composition;
    ASSERT_TRUE(SUCCEEDED(DCompositionCreateDevice2(nullptr, IID_PPV_ARGS(composition.GetAddressOf()))));
    Microsoft::WRL::ComPtr<IDCompositionTarget> target;
    ASSERT_TRUE(SUCCEEDED(composition->CreateTargetForHwnd(static_cast<HWND>(surface.window), TRUE, target.GetAddressOf())));
    Microsoft::WRL::ComPtr<IDCompositionVisual2> root;
    Microsoft::WRL::ComPtr<IDCompositionVisual2> app;
    ASSERT_TRUE(SUCCEEDED(composition->CreateVisual(root.GetAddressOf())));
    ASSERT_TRUE(SUCCEEDED(composition->CreateVisual(app.GetAddressOf())));
    ASSERT_TRUE(SUCCEEDED(root->AddVisual(app.Get(), FALSE, nullptr)));
    ASSERT_TRUE(SUCCEEDED(target->SetRoot(root.Get())));

    surface.kind = SurfaceKind::DirectComposition;
    surface.layer = static_cast<IDCompositionVisual*>(app.Get());
    surface.display = static_cast<IDCompositionDevice2*>(composition.Get());
    surface.transparent = false;
    startOnWindow(surface);
    if (IsSkipped()) {
        return;
    }

    const Pipeline pipeline = makePipeline(true);
    const Buffer vertices = makeTriangle({-0.5F, -0.5F, 0.0F, 0.5F, 0.5F, -0.5F});
    drawFrames(pipeline, vertices, 3);
    device->resizeSurface({.width = 60, .height = 30, .windowWidth = 120, .windowHeight = 60});
    drawFrames(pipeline, vertices, 3);
    EXPECT_FALSE(device->isLost());
}

// A warning of the debug layer reaches the log as an error, so the tests fail on it, as a draw whose scissor covers no pixel shows on Direct3D 12, whose debug layer warns about it.
TEST_P(Direct3DDeviceTest, ReportsTheWarningsOfTheDebugLayerAsErrors) {
    if (GetParam() != Api::Direct3D12) {
        GTEST_SKIP() << "Only the debug layer of Direct3D 12 warns about a scissor without pixels.";
    }

    start();

    if (std::ranges::any_of(warnings, [](const std::string& line) { return line.find("without its debug layer") != std::string::npos; })) {
        GTEST_SKIP() << "Windows lacks the Graphics Tools that bring the debug layer.";
    }

    images.push_back(device->makeImage({.width = kSize, .height = kSize, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-target"}));
    const Pipeline pipeline = makePipeline(false);
    const Buffer vertices = makeTriangle({-1.0F, -1.0F, -1.0F, 1.0F, 1.0F, -1.0F});

    const Device::ColorAttachment color{.image = images.back()};
    device->beginPass({.colors = std::span(&color, 1)});
    device->applyScissor({0.0F, 0.0F, 0.0F, 0.0F});
    drawTriangle(pipeline, vertices, {1.0F, 0.0F, 0.0F, 1.0F});
    device->endPass();
    device->commit();

    EXPECT_TRUE(std::ranges::any_of(errors, [](const std::string& line) { return line.find("The debug layer of Direct3D 12 warns") != std::string::npos; }));
    errors.clear();
}

TEST_P(Direct3DDeviceTest, RepeatsAFrameWithoutAllocatingAndMeasuresTheGpu) {
    start();
    images.push_back(device->makeImage({.width = kSize, .height = kSize, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-target"}));
    const Image target = images.back();
    images.push_back(device->makeImage({.width = 4, .height = 4, .kind = Device::ImageKind::Dynamic, .label = "haylen-test-dynamic"}));
    const Image dynamic = images.back();
    buffers.push_back(device->makeBuffer({.size = 64, .usage = {.vertex = true}, .update = Device::BufferUpdate::Stream, .label = "haylen-test-dynamic"}));
    const Buffer vertices = buffers.back();
    const Pipeline pipeline = makePipeline(false);
    const std::array<float, 6> corners{-1.0F, -1.0F, -1.0F, 3.0F, 3.0F, -1.0F};
    const std::array<std::uint8_t, 64> pixels{};

    // clang-format off
    const auto frame = [&] {
        device->writeBuffer(vertices, 0, std::as_bytes(std::span(corners)));
        const Device::ImageWrite write{.image = dynamic, .region = {0, 0, 4, 4}, .pixels = std::as_bytes(std::span(pixels))};
        device->writeImages(std::span(&write, 1));
        const Device::ColorAttachment color{.image = target};
        device->beginPass({.colors = std::span(&color, 1), .label = "haylen-test-frame"});
        device->pushDebugGroup("haylen-test-draws");

        for (int draw = 0; draw < 50; ++draw) {
            drawTriangle(pipeline, vertices, {1.0F, 1.0F, 1.0F, 1.0F});
        }

        device->popDebugGroup();
        device->endPass();
        device->commit();
    };
    // clang-format on
    for (int warm = 0; warm < 10; ++warm) {
        frame();
    }

    {
        const test::AllocationTracker tracker;

        for (int index = 0; index < 20; ++index) {
            frame();
        }

        EXPECT_EQ(tracker.getTotal(), 0U);
    }
    EXPECT_TRUE(device->getGpuFrameTime().has_value());
}

// Frames that start to outrun the GPU, after frames it kept up with, write their buffers into the upload memory of the frame that ended before the frames in flight, so they allocate nothing.
TEST_P(Direct3DDeviceTest, KeepsItsUploadMemoryWhenTheGpuFallsBehind) {
    start();
    images.push_back(device->makeImage({.width = kSize, .height = kSize, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-small"}));
    const Image quick = images.back();
    images.push_back(device->makeImage({.width = 2048, .height = 2048, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-large"}));
    const Image slow = images.back();
    buffers.push_back(device->makeBuffer({.size = 64, .usage = {.vertex = true}, .update = Device::BufferUpdate::Stream, .label = "haylen-test-dynamic"}));
    const Buffer vertices = buffers.back();
    const Pipeline pipeline = makePipeline(false);
    const std::array<float, 6> corners{-1.0F, -1.0F, -1.0F, 3.0F, 3.0F, -1.0F};

    // clang-format off
    const auto frame = [&](Image target, int draws) {
        device->writeBuffer(vertices, 0, std::as_bytes(std::span(corners)));
        const Device::ColorAttachment color{.image = target};
        device->beginPass({.colors = std::span(&color, 1), .label = "haylen-test-frame"});

        for (int draw = 0; draw < draws; ++draw) {
            drawTriangle(pipeline, vertices, {1.0F, 1.0F, 1.0F, 1.0F});
        }

        device->endPass();
        device->commit();
    };
    // clang-format on
    frame(slow, 1);

    // Each frame of the start waits for the GPU through a readback, so the GPU never falls behind before the frames of the large target.
    for (int warm = 0; warm < 4; ++warm) {
        frame(quick, 1);
        static_cast<void>(read(quick));
    }

    const test::AllocationTracker tracker;

    for (int index = 0; index < 10; ++index) {
        frame(slow, 16);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A surface beyond the window draws with the samples of the window through the pipelines of the swapchain, also after the window came back with another sample count, which the validation of Direct3D checks against every attachment.
TEST_P(Direct3DDeviceTest, DrawsIntoSurfacesWithTheSamplesOfTheWindow) {
    Surface surface = openWindow(160, 90, false);
    surface.sampleCount = 4;
    startOnWindow(surface);

    if (IsSkipped()) {
        return;
    }

    const int output = device->addSurface(openWindow(64, 48, false));
    const Pipeline pipeline = makePipeline(true);
    const Buffer vertices = makeTriangle({-0.5F, -0.5F, 0.0F, 0.5F, 0.5F, -0.5F});
    for (const int samples : {4, 1, 4}) {
        device->detachSurface();
        surface.sampleCount = samples;
        device->attachSurface(surface);

        for (int frame = 0; frame < 3; ++frame) {
            drawPass(pipeline, vertices, 0);
            drawPass(pipeline, vertices, output);
            device->commit();
        }
    }

    device->removeSurface(output);
    device->commit();
    EXPECT_FALSE(device->isLost());
}

// A surface that Direct3D cannot draw into fails to be added and gives back every view it took, so the pools of the device stay as they were.
TEST_P(Direct3DDeviceTest, GivesBackTheViewsOfASurfaceThatFailsToBeAdded) {
    start();
    std::vector<Device::Pool> before;
    device->readPools(before);

    const Surface unusable{.kind = SurfaceKind::Win32, .size = {.width = 16, .height = 16, .windowWidth = 16, .windowHeight = 16}};
    for (int attempt = 0; attempt < 3; ++attempt) {
        EXPECT_THROW(static_cast<void>(device->addSurface(unusable)), std::runtime_error);
    }

    std::vector<Device::Pool> after;
    device->readPools(after);
    ASSERT_EQ(after.size(), before.size());

    for (std::size_t index = 0; index < after.size(); ++index) {
        EXPECT_EQ(after[index].used, before[index].used) << after[index].name;
    }
}

// The code of a program binds each texture of a stage at a register of its own, so two textures of one stage at one register break the contract, while a texture that both stages sample takes a register in each.
TEST_P(Direct3DDeviceTest, RefusesTexturesOfOneStageAtOneRegister) {
    start();
    // The device reads DXIL only when it makes a pipeline, which the test never does, so any bytes stand for it.
    static constexpr std::array<std::byte, 4> kBytecode{};
    const bool dxil = device->getLanguage() == Language::Dxil;
    const Device::StageCode vertex = dxil ? Device::StageCode{.bytecode = kBytecode, .entry = "main"} : Device::StageCode{.source = "float4 main() : SV_Position { return 0; }", .entry = "main", .profile = "vs_5_0"};
    const Device::StageCode fragment = dxil ? Device::StageCode{.bytecode = kBytecode, .entry = "main"} : Device::StageCode{.source = "float4 main() : SV_Target0 { return 1; }", .entry = "main", .profile = "ps_5_0"};
    const Device::ProgramDesc base{.vertex = vertex, .fragment = fragment, .label = "haylen-test-registers"};

    const std::array<Device::TextureBinding, 2> colliding{{{.slot = 0, .binding = 0}, {.slot = 1, .binding = 0}}};
    Device::ProgramDesc refused = base;
    refused.textures = colliding;
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device->makeProgram(refused)); }), ContractError::Rule::Program);

    const std::array<Device::TextureBinding, 2> bothStages{{{.slot = 0, .stage = Device::Stage::Vertex, .binding = 0}, {.slot = 0, .stage = Device::Stage::Fragment, .binding = 0}}};
    Device::ProgramDesc taken = base;
    taken.textures = bothStages;
    programs.push_back(device->makeProgram(taken));
}

// The time of a frame on the GPU starts with the copies of its transfer list, which run before its passes, so a frame that uploads a large buffer and draws nothing measures the copy.
TEST_P(Direct3DDeviceTest, MeasuresTheCopiesOfAFrame) {
    if (GetParam() != Api::Direct3D12) {
        GTEST_SKIP() << "Direct3D 11 copies no data of a frame on the GPU, since the driver takes the data of its buffers.";
    }

    start();
    const std::vector<std::byte> bytes(std::size_t{64} << 20U);
    buffers.push_back(device->makeBuffer({.data = bytes, .usage = {.vertex = true}, .label = "haylen-test-large"}));
    device->commit();

    // The device reads the time of a frame once the frame that takes its place in flight opens.
    device->commit();
    device->commit();

    const std::optional<gpu::Device::GpuFrameTime> time = device->getGpuFrameTime();
    ASSERT_TRUE(time.has_value());
    EXPECT_GT(time->seconds, 0.001);
}

INSTANTIATE_TEST_SUITE_P(Direct3D, Direct3DDeviceTest, ::testing::ValuesIn(Direct3DDeviceTest::getCompiledApis()), [](const ::testing::TestParamInfo<Api>& parameter) { return parameter.param == Api::Direct3D11 ? std::string("Direct3D11") : std::string("Direct3D12"); });

} // namespace haylen::gpu::direct3d
