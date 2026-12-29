#include "gpu/support/GpuFixture.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "core/EmbeddedFiles.hpp"
#include "gpu/support/SoftwareAdapter.hpp"
#include "graphics/DeviceObjects.hpp"
#include "haylen/gpu/Devices.hpp"
#include "support/Environment.hpp"
#include "support/EventLoop.hpp"

namespace haylen::test {

math::Color GpuFixture::Pixels::at(int x, int y) const {
    const std::size_t offset = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 4;
    return math::Color::fromRgba8(bytes[offset], bytes[offset + 1], bytes[offset + 2], bytes[offset + 3]);
}

// A name that is not a graphics API runs once as the API of none, which fails with the name.
std::vector<gpu::Api> GpuFixture::getTestedApis() {
    const std::string requested = Environment::get("HAYLEN_TEST_GRAPHICS_API");
    if (requested.empty()) {
        return gpu::Devices::getApis();
    }

    return {core::EnumNames<gpu::Api>::fromName(requested).value_or(gpu::Api::None)};
}

std::string GpuFixture::nameApi(const ::testing::TestParamInfo<gpu::Api>& info) {
    return std::string(core::EnumNames<gpu::Api>::name(info.param));
}

bool GpuFixture::isApiRequired() {
    return !Environment::get("HAYLEN_TEST_GRAPHICS_API").empty();
}

gpu::DeviceOptions GpuFixture::getDeviceOptions() {
    const bool software = isEnabled("HAYLEN_TEST_GPU_SOFTWARE");
    const bool lowPower = isEnabled("HAYLEN_TEST_GPU_LOW_POWER");
    if (software && lowPower) {
        throw std::invalid_argument("The GPU tests take one adapter. Set either \"HAYLEN_TEST_GPU_SOFTWARE\" or \"HAYLEN_TEST_GPU_LOW_POWER\" to 1, not both.");
    }

    if (software) {
        SoftwareAdapter::load();
        return {.validation = true, .adapter = gpu::DeviceOptions::Adapter::Software};
    }

    return {.validation = true, .adapter = lowPower ? gpu::DeviceOptions::Adapter::LowPower : gpu::DeviceOptions::Adapter::HighPerformance};
}

bool GpuFixture::isEnabled(const char* variable) {
    return Environment::get(variable) == "1";
}

::testing::AssertionResult GpuFixture::isNear(math::Color actual, math::Color expected, int tolerance) {
    const std::array<float, 4> got{actual.r, actual.g, actual.b, actual.a};
    const std::array<float, 4> wanted{expected.r, expected.g, expected.b, expected.a};
    for (std::size_t channel = 0; channel < got.size(); ++channel) {
        if (std::abs(got[channel] - wanted[channel]) * 255.0F > static_cast<float>(tolerance) + 0.5F) {
            return ::testing::AssertionFailure() << "The color " << actual.toHex() << " is not within " << tolerance << " of " << expected.toHex() << ".";
        }
    }

    return ::testing::AssertionSuccess();
}

// The tests wait for an API whose device arrives in a later turn of the event loop, such as WebGPU, before they make its device.
std::unique_ptr<gpu::Device> GpuFixture::makeDevice(gpu::Api api, std::unique_ptr<OffscreenSurface>& surface, const gpu::DeviceOptions& options) {
    const auto deadline = std::chrono::steady_clock::now() + kPrepareTimeout;
    while (!gpu::Devices::prepare(api, options)) {
        if (std::chrono::steady_clock::now() > deadline) {
            throw std::runtime_error(std::format("The device was not ready within {} seconds.", kPrepareTimeout.count()));
        }

        EventLoop::yield();
    }

    surface = std::make_unique<OffscreenSurface>(api);
    return gpu::Devices::create(api, surface->getSurface(), options);
}

std::unique_ptr<gpu::Device> GpuFixture::startDevice(std::unique_ptr<OffscreenSurface>& target) {
    return makeDevice(GetParam(), target);
}

void GpuFixture::SetUp() {
    if (GetParam() == gpu::Api::None) {
        FAIL() << "The variable \"HAYLEN_TEST_GRAPHICS_API\" names \"" << Environment::get("HAYLEN_TEST_GRAPHICS_API") << "\", which is not a graphics API. Name one that \"haylen engine test --graphics-api\" takes, such as \"vulkan\".";
    }

    errors = std::make_unique<LoggedErrors>();

    try {
        made = startDevice(surface);
    } catch (const std::runtime_error& error) {
        if (isApiRequired()) {
            FAIL() << "The device of \"" << core::EnumNames<gpu::Api>::name(GetParam()) << "\", which \"HAYLEN_TEST_GRAPHICS_API\" names, cannot start on this machine: " << error.what();
        }

        GTEST_SKIP() << "The device of \"" << core::EnumNames<gpu::Api>::name(GetParam()) << "\" cannot start on this machine: " << error.what();
    }

    shaders = graphics::Shader::parse(core::EmbeddedFiles::getConformanceShader());
    shaders.getResource()->graveyard = graveyard;
}

// The device goes before the surface it draws into, and the errors it logged until then belong to the test, unless the device never started.
void GpuFixture::TearDown() {
    if (made) {
        shaders = {};

        for (const gpu::Device::Pipeline pipeline : planes) {
            made->destroy(pipeline);
        }

        for (const gpu::Device::Image image : images) {
            made->destroy(image);
        }

        collect(*made, *graveyard);
        made->commit();
        made.reset();
    }

    surface.reset();

    if (errors && !IsSkipped()) {
        errors->reportAsFailures();
    }
}

gpu::Device::Program GpuFixture::program(std::string_view name) {
    return shaders.getResource()->getProgram(*made, preparations, name).program.get();
}

int GpuFixture::attribute(std::string_view programName, std::string_view input) const {
    const graphics::ShaderResource& resource = *shaders.getResource();
    const graphics::ShaderResource::Attribute* found = resource.getLayout(programName, *made).findAttribute(input);
    if (found == nullptr) {
        throw std::invalid_argument(std::format("The program \"{}\" has no input \"{}\".", programName, input));
    }

    return found->location;
}

void GpuFixture::collect(gpu::Device& owner, graphics::ResourceGraveyard& released) {
    graphics::DeviceObjects objects(jobs);
    released.collect(owner, objects);
}

gpu::Device::Image GpuFixture::makeImage(const gpu::Device::ImageDesc& desc) {
    const gpu::Device::Image image = made->makeImage(desc);
    images.push_back(image);
    return image;
}

gpu::Device::Image GpuFixture::makeTarget(int width, int height, gpu::Device::PixelFormat format, int sampleCount) {
    return makeImage({.width = width, .height = height, .sampleCount = sampleCount, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-test-target"});
}

gpu::Device::Pipeline GpuFixture::makePlanePipeline(std::span<const gpu::Device::ColorTarget> colors, const gpu::Device::DepthStencil& depthStencil, int sampleCount) {
    const gpu::Device::Pipeline pipeline = made->makePipeline({.program = program("plane"), .colors = colors, .depthStencil = depthStencil, .sampleCount = sampleCount, .label = "haylen-test-plane"});
    planes.push_back(pipeline);
    return pipeline;
}

void GpuFixture::drawPlane(math::Color color, float depth) {
    const std::array<float, 8> params{color.r, color.g, color.b, color.a, depth, 0.0F, 0.0F, 0.0F};
    made->applyBindings({});
    made->applyUniforms(0, std::as_bytes(std::span(params)));
    made->draw(0, 3, 1);
}

GpuFixture::Pixels GpuFixture::read(gpu::Device::Image image, int width, int height) {
    const std::unique_ptr<gpu::Device::Readback> copy = made->readImage(image, width, height, gpu::Device::ReadbackLayout::Rgba8);
    return {.width = width, .height = height, .bytes = finishCopy(*copy)};
}

bool GpuFixture::isProcessor(std::string_view adapter) {
    constexpr std::array<std::string_view, 3> kProcessors{"llvmpipe", "SwiftShader", "Microsoft Basic Render Driver"};
    return std::ranges::any_of(kProcessors, [adapter](std::string_view name) { return adapter.find(name) != std::string_view::npos; });
}

std::vector<std::uint8_t> GpuFixture::finishCopy(gpu::Device::Readback& copy) {
    const auto deadline = std::chrono::steady_clock::now() + kReadTimeout;
    while (std::chrono::steady_clock::now() < deadline) {
        std::optional<std::vector<std::uint8_t>> pixels = copy.poll();
        if (pixels) {
            return std::move(*pixels);
        }

        made->commit();
        EventLoop::yield();
    }

    throw std::runtime_error(std::format("The copy of a render target or a buffer did not finish within {} seconds.", kReadTimeout.count()));
}

GpuFixture::Pixels GpuFixture::clearAndRead(math::Color color, int width, int height) {
    const gpu::Device::Image target = makeTarget(width, height);
    const std::array<gpu::Device::ColorAttachment, 1> colors{{{.image = target, .clear = color}}};
    made->beginPass({.colors = colors, .label = "haylen-test-clear"});
    made->endPass();
    made->commit();
    return read(target, width, height);
}

} // namespace haylen::test
