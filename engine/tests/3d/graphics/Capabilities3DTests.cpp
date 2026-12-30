#include "haylen/3d/graphics/Capabilities3D.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "support/EngineFixture.hpp"
#include "support/FeatureViews3D.hpp"

namespace haylen::graphics3d {

class Capabilities3DTest : public ::testing::Test {
  protected:
    using Device = gpu::Device;
    using Format = Device::PixelFormat;
    using Kind = Degradation3D::Kind;
    using State = Capabilities3D::Support::State;

    // A device that lacks something, with the features that it draws with less, while it supports every other one, and the effects that it cannot run.
    struct Machine {
        std::string_view name;
        std::function<void(Device::Capabilities&)> limit;
        std::map<Kind, State> reduced;
        std::set<std::string_view> missingEffects{};
    };

    static std::vector<Machine> makeMachines() {
        const State fallback = State::Fallback;
        const State none = State::Unsupported;
        // clang-format off
        return {
            {.name = "everything", .limit = [](Device::Capabilities&) {}, .reduced = {}},
            {.name = "no storage buffers", .limit = [](Device::Capabilities& capabilities) {
                capabilities.maxVertexStorageBuffers = 0;
                capabilities.maxFragmentStorageBuffers = 0;
                capabilities.compute = false;
                capabilities.multisampledTextures = false;
            }, .reduced = {{Kind::SampleResolve, fallback}, {Kind::Caustics, none}, {Kind::VariableRateShading, none}, {Kind::VolumetricFog, fallback}, {Kind::FogVolumes, fallback}, {Kind::LightProbeGridRays, fallback}, {Kind::PathTracing, none}, {Kind::VolumetricClouds, fallback}}, .missingEffects = {"voxelGlobalIllumination"}},
            {.name = "no half floats", .limit = [](Device::Capabilities& capabilities) {
                capabilities.getFormat(Format::Rgba16Float).render = false;
                capabilities.getFormat(Format::Rgba16Float).blend = false;
                capabilities.getFormat(Format::Rgba16Float).mipmaps = false;
            }, .reduced = {{Kind::ColorFormat, fallback}, {Kind::Environment, none}, {Kind::ReflectionProbes, none}, {Kind::LightProbeGrids, none}, {Kind::LightProbeGridRays, none}, {Kind::Transparency, fallback}, {Kind::Splats, fallback}, {Kind::ShadowFilter, fallback}, {Kind::ShadowTransmittance, none}, {Kind::Caustics, none}, {Kind::VariableRateShading, none}, {Kind::VolumetricClouds, none}}, .missingEffects = {"screenReflections", "voxelGlobalIllumination"}},
            {.name = "no sampled depth", .limit = [](Device::Capabilities& capabilities) {
                limitDepths(capabilities, [](Device::FormatSupport& support) { support.sample = false; });
            }, .reduced = {{Kind::Transmission, none}, {Kind::TransmissionBlur, none}, {Kind::Outlines, none}, {Kind::Shadows, none}, {Kind::ShadowAtlas, none}, {Kind::ShadowEdges, none}, {Kind::ShadowFilter, none}, {Kind::ShadowTransmittance, none}, {Kind::ScreenShadows, none}, {Kind::Caustics, none}, {Kind::Anchors, fallback}, {Kind::SceneDepth, none}, {Kind::VariableRateShading, none}, {Kind::VolumetricClouds, fallback}}, .missingEffects = {"ambientOcclusion", "contactShadows", "screenReflections", "screenGlobalIllumination", "voxelGlobalIllumination"}},
            {.name = "broken comparisons", .limit = [](Device::Capabilities& capabilities) {
                capabilities.depthReadsBesideComparisons = false;
            }, .reduced = {{Kind::Transmission, none}, {Kind::TransmissionBlur, none}, {Kind::Shadows, none}, {Kind::ShadowAtlas, none}, {Kind::ShadowEdges, none}, {Kind::ShadowFilter, none}, {Kind::ShadowTransmittance, none}, {Kind::Caustics, none}}},
            {.name = "small programs", .limit = [](Device::Capabilities& capabilities) { capabilities.largeComputePrograms = false; }, .reduced = {{Kind::PathTracing, none}}},
            {.name = "no shading rates", .limit = [](Device::Capabilities& capabilities) { capabilities.shadingRateTile = 0; }, .reduced = {{Kind::VariableRateShading, none}}},
            {.name = "one sample", .limit = [](Device::Capabilities& capabilities) { limitSamples(capabilities, 1); }, .reduced = {{Kind::Samples, none}, {Kind::SampleResolve, none}}},
            {.name = "two samples", .limit = [](Device::Capabilities& capabilities) { limitSamples(capabilities, 3); }, .reduced = {{Kind::Samples, fallback}}},
            {.name = "small images", .limit = [](Device::Capabilities& capabilities) { capabilities.maxTextureSize = 2048; }, .reduced = {{Kind::ShadowAtlas, fallback}}},
            {.name = "hard comparisons", .limit = [](Device::Capabilities& capabilities) {
                limitDepths(capabilities, [](Device::FormatSupport& support) { support.compareFilter = false; });
            }, .reduced = {{Kind::ShadowEdges, fallback}}},
            {.name = "no stencil", .limit = [](Device::Capabilities& capabilities) {
                capabilities.getFormat(Format::Depth24Stencil8).render = false;
                capabilities.getFormat(Format::Depth32FloatStencil8).render = false;
            }, .reduced = {{Kind::Stencil, none}, {Kind::ScreenShadows, none}}},
            {.name = "no measured light", .limit = [](Device::Capabilities& capabilities) {
                capabilities.getFormat(Format::R16Float).render = false;
                capabilities.getFormat(Format::Rgba16Float).mipmaps = false;
            }, .reduced = {{Kind::Environment, none}, {Kind::ReflectionProbes, none}, {Kind::LightProbeGrids, none}, {Kind::LightProbeGridRays, none}, {Kind::TransmissionBlur, fallback}, {Kind::AutoExposure, none}, {Kind::VolumetricClouds, none}}},
        };
        // clang-format on
    }

    static std::unique_ptr<test::EngineFixture> start(const std::function<void(Device::Capabilities&)>& limit) {
        // clang-format off
        const auto makeDevice = [limit] {
            Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
            limit(capabilities);
            return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
        };
        // clang-format on
        return std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
    }

    static void limitDepths(Device::Capabilities& capabilities, const std::function<void(Device::FormatSupport&)>& limit) {
        for (const Format format : {Format::Depth16, Format::Depth32Float, Format::Depth24Stencil8, Format::Depth32FloatStencil8}) {
            limit(capabilities.getFormat(format));
        }
    }

    static void limitSamples(Device::Capabilities& capabilities, std::uint8_t counts) {
        for (Device::FormatSupport& support : capabilities.formats) {
            support.sampleCounts &= counts;
            support.sampledCounts &= counts;
        }
    }
};

// The capabilities name each feature that a device draws with less, and only those.
TEST_F(Capabilities3DTest, TellsWhatEachDeviceDrawsWithLess) {
    for (const Machine& machine : makeMachines()) {
        SCOPED_TRACE(machine.name);
        const std::unique_ptr<test::EngineFixture> fixture = start(machine.limit);
        const Capabilities3D capabilities = fixture->engine().getService<Renderer3D>().getCapabilities();
        for (const Capabilities3D::Feature& feature : capabilities.features) {
            const auto found = machine.reduced.find(feature.kind);
            const State expected = found == machine.reduced.end() ? State::Supported : found->second;
            EXPECT_EQ(feature.support.state, expected) << core::EnumNames<Kind>::name(feature.kind);
            EXPECT_EQ(feature.support.reason.empty(), expected == State::Supported) << core::EnumNames<Kind>::name(feature.kind);
        }

        ASSERT_FALSE(capabilities.effects.empty());
        for (const Capabilities3D::Entry& effect : capabilities.effects) {
            EXPECT_EQ(effect.support.state == State::Unsupported, machine.missingEffects.contains(effect.name)) << effect.name;
        }
    }
}

// The views of a scene that uses every feature draw with less exactly what the capabilities name. Each engine reads every shader of 3D, so one device lacks at once what reduces different features, and the device without storage buffers draws in the test of the lost device.
TEST_F(Capabilities3DTest, DrawsTheViewsAsTheCapabilitiesTell) {
    const std::vector<Machine> machines = makeMachines();
    const std::vector<std::vector<std::string_view>> devices{{"everything"}, {"no half floats", "one sample", "small images", "hard comparisons"}, {"no sampled depth", "two samples"}, {"broken comparisons", "no stencil"}, {"no measured light", "no shading rates"}};
    for (const std::vector<std::string_view>& names : devices) {
        SCOPED_TRACE(names.front());
        // clang-format off
        const std::unique_ptr<test::EngineFixture> fixture = start([&machines, &names](Device::Capabilities& capabilities) {
            for (const std::string_view name : names) {
                std::ranges::find(machines, name, &Machine::name)->limit(capabilities);
            }
        });
        // clang-format on
        ASSERT_TRUE(fixture->readShaders3D());
        test::FeatureViews3D views(*fixture);
        for (const std::string& disagreement : views.findDisagreements()) {
            ADD_FAILURE() << disagreement;
        }

        EXPECT_EQ(fixture->engine().getError(), nullptr);
    }
}

// The renderer chooses its tier, its shadow atlas and its programs by the capabilities of the device, so an app whose device comes back with other ones hears it, starts again and draws by the new ones.
TEST_F(Capabilities3DTest, DrawsByTheCapabilitiesOfTheDeviceThatReplacesALostOne) {
    bool weaker = false;
    // clang-format off
    const auto limit = [&weaker](Device::Capabilities& capabilities) {
        if (weaker) {
            capabilities.maxVertexStorageBuffers = 0;
            capabilities.maxFragmentStorageBuffers = 0;
            capabilities.compute = false;
            capabilities.multisampledTextures = false;
            capabilities.maxTextureSize = 2048;
        }
    };
    // clang-format on
    const std::unique_ptr<test::EngineFixture> fixture = start(limit);
    ASSERT_TRUE(fixture->readShaders3D());
    ASSERT_EQ(fixture->engine().getService<Renderer3D>().getCapabilities().tier, Tier3D::Modern);

    int told = 0;
    const core::LifetimeSource listener;
    fixture->engine().getEvents().on<graphics::Device::GraphicsChanged>([&told](const graphics::Device::GraphicsChanged&, core::EventBus::Event&) { ++told; }, {.owner = listener.getLifetime()});
    weaker = true;
    dynamic_cast<gpu::NullDevice&>(fixture->engine().getGraphics().getGpu()).lose();
    fixture->frames(2);
    ASSERT_TRUE(fixture->readShaders3D());
    EXPECT_EQ(fixture->engine().getService<Renderer3D>().getCapabilities().tier, Tier3D::Portable);
    EXPECT_EQ(told, 1);

    test::FeatureViews3D views(*fixture);
    for (const std::string& disagreement : views.findDisagreements()) {
        ADD_FAILURE() << disagreement;
    }

    EXPECT_EQ(fixture->engine().getError(), nullptr);
}

} // namespace haylen::graphics3d
